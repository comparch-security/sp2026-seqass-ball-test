// Copyright (C) 2021, Gururaj Saileshwar, Moinuddin Qureshi: Georgia Institute of Technology.

#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <deque>
#include <unordered_set>
#include <vector>
#include <algorithm>

#include "mtrand.h"

/////////////////////////////////////////////////////
// COMMAND-LINE ARGUMENTS
/////////////////////////////////////////////////////
//argv[1] : EXTRA TAGS PER SET (PER SKEW)
int EXTRA_BUCKET_CAPACITY = 0;

//argv[2] : NUMBER OF BALLS THROWN
int NUM_BILLION_TRIES = 1;

//argv[3] : SEED
unsigned int myseed = 1;

/////////////////////////////////////////////////////
// DEFINES
/////////////////////////////////////////////////////
//Cache Configuration
//Default: 16 Way LLC
#ifndef CUSTOM_BASE_WAYS_PER_SKEW
#define BASE_WAYS_PER_SKEW        (16)
#else
#define BASE_WAYS_PER_SKEW        (CUSTOM_BASE_WAYS_PER_SKEW)
#endif
#define NUM_SKEWS                 (1)

//16MB LLC
#define CACHE_SZ_BYTES            (16*1024*1024) 
#define LINE_SZ_BYTES             (64)
#define NUM_BUCKETS               ((CACHE_SZ_BYTES/LINE_SZ_BYTES)/(BASE_WAYS_PER_SKEW))
#define NUM_BUCKETS_PER_SKEW      (NUM_BUCKETS/NUM_SKEWS)

//Bucket Capacities
#define BALLS_PER_BUCKET      (BASE_WAYS_PER_SKEW*4)
#ifndef CUSTOM_MAX_FILL
#define MAX_FILL              (16)
#else
#define MAX_FILL              (CUSTOM_MAX_FILL)
#endif
int SPILL_THRESHOLD = BASE_WAYS_PER_SKEW + EXTRA_BUCKET_CAPACITY;
#define CONFILCT_THRESHOLD             (1)
//#define CONFILCT_MAX                   (7)
#define RELOCATE_THRESHOLD             (8)
#define RELOCATE_MAX                   (8)

// Tie-Breaking Policy between Skews on Ball-Throws
//0 - Randomly picks either skew on Ties. 
//1 - Always picks Skew-0 on Ties.
#define BREAK_TIES_PREFERENTIALLY      (0)

// #define EVICT_COUNTER_PRINT

// #define TARGET_TRACE

// #define DECAY_TRACE

//Experiment Size
#define BILLION_TRIES             (10*1000)
#define HUNDRED_MILLION_TRIES     (1000)

//Types
typedef unsigned int uns;
typedef unsigned long long uns64;
typedef double dbl;


/////////////////////////////////////////////////////
// EXPERIMENT VARIABLES
/////////////////////////////////////////////////////

struct Bucket {
  uns64 evict_ctr;
  uns64 conflict_ctr;
  uns64 balls_ctr;
  std::deque<uns64> bucket_ball;
};

//For each Bucket (Set), number of Balls in Bucket
//(Data-Structure Similar to Tag-Store)
Bucket bucket[NUM_BUCKETS];

struct Ball {
  uns64 index_curr;
  uns64 index_1;
  uns64 index_2;
};

//For each Ball (Cache-Line), which Bucket (Set) it is in
//(Data-Structure Similar to Data-Store RPTR)
Ball balls[NUM_BUCKETS*BALLS_PER_BUCKET];

//Number of Times Each Bucket Indexed 
uns64 bucket_fill_observed[MAX_FILL+1];
//Number of Times Bucket Containing N Balls has a Ball-Insertion
uns64 stat_counts[MAX_FILL+1];

//Number of Spills from Buckets
uns64 spill_count = 0;
//Number of Spills despite relocation attempts.
uns64 cuckoo_spill_count = 0;

//Tracks if Initialization of Buckets Done
bool init_buckets_done = false;

//Mersenne Twister Rand Generator
MTRand *mtrand=new MTRand();

//Index for target Bucket in Index-0
uns64 target_index1 = mtrand->randInt(NUM_BUCKETS_PER_SKEW - 1);
//Index for target Bucket in Index-1
uns64 target_index2 = mtrand->randInt(NUM_BUCKETS_PER_SKEW - 1);

uns64 target_ball = -1;

uns first_done = 0;

//Number of Spills from target Bucket
uns64 target_spill_count_1 = 0;
uns64 target_spill_count_2 = 0;

//Number of Spills from target Bucket
uns64 target_reloc_count_1 = 0;
uns64 target_reloc_count_2 = 0;

uns64 target_spill_count = 0;
uns64 target_reloc_count = 0;

uns64 balls_time = 0;

/////////////////////////////////////////////////////
// Remove Random Ball (Global Eviction)
/////////////////////////////////////////////////////
uns64 decay = 0;
uns64 remove_ball(void){
  // Select Random BallID from all Balls
  // uns64 bucket_index = mtrand->randInt(NUM_BUCKETS -1);
  decay = (decay + 1) % NUM_BUCKETS;
  uns64 bucket_index = decay;

  // Update Ball Tracking 
  if(bucket[bucket_index].conflict_ctr > 0){
    bucket[bucket_index].conflict_ctr--;
#ifdef DECAY_TRACE
    if(bucket_index==target_index1){
      printf("\nDecay : Time %u Target 1 Global Decay. Target 1 Conflict Count: %u , Target 2 Conflict Count : %u.\n", balls_time, bucket[target_index1].conflict_ctr, bucket[target_index2].conflict_ctr);
    }
    if(bucket_index==target_index2){
      printf("\nDecay : Time %u Target 2 Global Decay. Target 1 Conflict Count: %u , Target 2 Conflict Count : %u.\n", balls_time, bucket[target_index1].conflict_ctr, bucket[target_index2].conflict_ctr);
    }
#endif
  }
  
  return 0;
}

/////////////////////////////////////////////////////
// FUNCTIONS - Ball Insertion, Removal, Spill, etc.
/////////////////////////////////////////////////////

/////////////////////////////////////////////////////
// Spill Ball: relocating filled bucket
// -- Based on which skew spill happened;
// -- cuckoo into other recursively.
/////////////////////////////////////////////////////

// void spill_ball(uns64 index, uns64 ballID){
//   uns done=0;

//   bucket[index].first--;

//   while(done!=1){
//     //Pick skew & bucket-index where spilled ball should be placed.
//     uns64 spill_index ;
//     //If current index is in Skew0, then pick Skew1. Else vice-versa.
//     if(index < NUM_BUCKETS_PER_SKEW)
//       spill_index = NUM_BUCKETS_PER_SKEW + mtrand->randInt(NUM_BUCKETS_PER_SKEW-1);
//     else
//       spill_index = mtrand->randInt(NUM_BUCKETS_PER_SKEW-1);

//     //If new spill_index bucket where spilled-ball is to be installed has space, then done.
//     if(bucket[spill_index].first < SPILL_THRESHOLD){
//       done=1;
//       bucket[spill_index].first++;
//       balls[ballID] = spill_index;
     
//     } else {
//       assert(bucket[spill_index].first >= SPILL_THRESHOLD);
//       //if bucket of spill_index is also full, then recursive-spill, we call this a cuckoo-spill
//       index = spill_index;
//       cuckoo_spill_count++;
//     }
//   }

//   if(index==target_index1 || index==target_index2){
//     target_spill_count++;
//   }

//   spill_count++;
// }

void spill_ball_norm(uns64 index, uns64 ballID){
  // remove_ball();
  uns64 ev_ballID = bucket[index].bucket_ball.front();
  bucket[index].bucket_ball.pop_front();
  bucket[index].balls_ctr--;


  if(bucket[index].conflict_ctr <= CONFILCT_THRESHOLD){
    balls[ev_ballID].index_curr = -1;
    balls[ev_ballID].index_1 = -1;
    balls[ev_ballID].index_2 = -1;
    bucket[index].evict_ctr++;
    if(ev_ballID == target_ball){
      if((target_spill_count==0)&&(target_reloc_count == 0)){
        target_spill_count++;
#ifdef EVICT_COUNTER_PRINT
        printf("\n****Time %u Target Conflict. Target 1 Conflict Count: %u , Target 2 Conflict Count : %u.****\n", balls_time, bucket[target_index1].conflict_ctr, bucket[target_index2].conflict_ctr);
#endif
      }
    }
    remove_ball();
  }
  else{
    std::unordered_set<uns64> vset_decay;
    std::vector<uns64> vset_reloc;
    uns64 index_curr = index;
    uns done=0;
    while(done != 1){
      uns64 index_new = mtrand->randInt(NUM_BUCKETS_PER_SKEW - 1);
      if(balls[ev_ballID].index_1 != (uns64)-1){
        if(index_curr == balls[ev_ballID].index_1){
          index_new = balls[ev_ballID].index_2;
        }
        else{
          index_new = balls[ev_ballID].index_1;
        }
      }
      // bucket[index_new].balls_ctr++;
      
      vset_decay.insert(index_curr);
      vset_reloc.push_back(index_curr);
      if(bucket[index_new].balls_ctr < BASE_WAYS_PER_SKEW){
        balls[ev_ballID].index_curr = index_new;
        // bucket[index_new].bucket_ball.push_back(ev_ballID);
        bucket[index_new].bucket_ball.push_front(ev_ballID);
        bucket[index_new].balls_ctr++;
        done = 1;
        remove_ball();
      }
      else{
        uns loop = 0;
        if(index_curr == index_new){
          loop = 1;
        }
        index_curr = index_new;

        if((bucket[index_new].conflict_ctr <= CONFILCT_THRESHOLD) || loop){
          balls[ev_ballID].index_curr = -1;
          balls[ev_ballID].index_1 = -1;
          balls[ev_ballID].index_2 = -1;
          done = 1;
          if(index_new==target_index1){
            target_reloc_count_1++;
          }
          if(index_new==target_index2){
            target_reloc_count_2++;
          }
          if(ev_ballID == target_ball){
            if((target_spill_count==0)&&(target_reloc_count == 0)){
              target_reloc_count++;
#ifdef EVICT_COUNTER_PRINT
              printf("\n****Time %u Target Reloc-Conflict. Target 1 Conflict Count: %u , Target 2 Conflict Count : %u.****\n", balls_time, bucket[target_index1].conflict_ctr, bucket[target_index2].conflict_ctr);
#endif
            }
          }
          if((init_buckets_done) && ((index_new==target_index1) || (index_new==target_index2))) {
#ifdef TARGET_TRACE
            printf("\n**Time %u Reloc-Conflict. Target 1 Conflict Count: %u , Target 2 Conflict Count : %u.**\n", balls_time, bucket[target_index1].conflict_ctr, bucket[target_index2].conflict_ctr);
#endif
          }
          remove_ball();
        }
        else{
          uns ev_new_ballID;
          ev_new_ballID = bucket[index_new].bucket_ball.front();
          bucket[index_new].bucket_ball.pop_front();
          balls[ev_ballID].index_curr = index_new;
          bucket[index_new].bucket_ball.push_front(ev_ballID);
          ev_ballID = ev_new_ballID;
              if((bucket[index_new].conflict_ctr > 0)){
                bucket[index_new].conflict_ctr--;
#ifdef DECAY_TRACE
                if(index_new==target_index1){
                  printf("\nDecay : Time %u Target 1 Reloc Decay. Target 1 Conflict Count: %u , Target 2 Conflict Count : %u.\n", balls_time, bucket[target_index1].conflict_ctr, bucket[target_index2].conflict_ctr);
                }
                if(index_new==target_index2){
                  printf("\nDecay : Time %u Target 2 Reloc Decay. Target 1 Conflict Count: %u , Target 2 Conflict Count : %u.\n", balls_time, bucket[target_index1].conflict_ctr, bucket[target_index2].conflict_ctr);
                }
#endif
              }
              remove_ball();
        }
      }
    }
  }
  if(bucket[index].evict_ctr >= 1){
    bucket[index].evict_ctr = 0;
    if(index==target_index1){
      target_spill_count_1++;
    }
    if(index==target_index2){
      target_spill_count_2++;
    }
#ifdef TARGET_TRACE
    if((init_buckets_done) && ((index==target_index1) || (index==target_index2))){
      printf("\n**Time %u Conflict. Target 1 Conflict Count: %u , Target 2 Conflict Count : %u.**\n", balls_time, bucket[target_index1].conflict_ctr, bucket[target_index2].conflict_ctr);
    }
#endif
    spill_count++;
  }

  cuckoo_spill_count++;

  if(bucket[index].conflict_ctr < CONFILCT_MAX){
    bucket[index].conflict_ctr++;
  }
}

uns dummy = 0;

/////////////////////////////////////////////////////
// Insert Ball in Bucket
// -- ballID => ID of Data-Store Entry (ball) which got evicted via global eviction
/////////////////////////////////////////////////////

uns insert_ball(uns64 ballID){

  dummy++;

  //Index for Rand Bucket in Skew-0
  uns64 index1 = mtrand->randInt(NUM_BUCKETS_PER_SKEW - 1);
  //Index for Rand Bucket in Skew-1
  uns64 index2 = mtrand->randInt(NUM_BUCKETS_PER_SKEW - 1);

  //Increments Tracking of Indexed Buckets
  if(init_buckets_done){
    if(mtrand->randInt(1) == 0)
      index1 = target_index1;
    else
      index2 = target_index2;

    if((first_done == 1) && (ballID == target_ball)){
      index1 = target_index1;
      index2 = target_index2;
    }
    
    balls[ballID].index_1 = index1;
    balls[ballID].index_2 = index2;

    bucket_fill_observed[bucket[index1].balls_ctr]++;
    bucket_fill_observed[bucket[index2].balls_ctr]++;
  }

  balls[ballID].index_1 = index1;
  balls[ballID].index_2 = index2;
    
  uns64 index;
  uns retval;

  if(dummy%2 == 0){
    index = index1;
  }else{
    index = index2;
  }

  //------ LOAD AWARE SKEW SELECTION -----
  //Identify which Bucket (index) has Less Load
  if(bucket[index2].conflict_ctr < bucket[index1].conflict_ctr){
    index = index2;
  } else if (bucket[index1].conflict_ctr < bucket[index2].conflict_ctr){
    index = index1;  
  }  
//   } else if (bucket[index2].conflict_ctr == bucket[index1].conflict_ctr) {

  //Increments count for Bucket where Ball Inserted 
  retval = bucket[index].balls_ctr;
  bucket[index].balls_ctr++;
  bucket[index].bucket_ball.push_back(ballID);

  //Track which bucket the new Ball was inserted in
  assert(balls[ballID].index_curr == (uns64)-1);
  balls[ballID].index_curr = index;
  
  //----------- SPILL --------
  if(SPILL_THRESHOLD && (retval >= SPILL_THRESHOLD)){
    //Overwrite balls[ballID] with spill_index.
    spill_ball_norm(index,ballID);   
  }

  // Return num-balls in bucket where new ball inserted.
  return retval;  
}



/////////////////////////////////////////////////////
/////////////////////////////////////////////////////

void display_histogram(void){
  uns ii;
  uns s_count[CONFILCT_MAX+1];

  for(ii=0; ii<= CONFILCT_MAX; ii++){
    s_count[ii]=0;
  }

  for(ii=0; ii< NUM_BUCKETS; ii++){
    s_count[bucket[ii].conflict_ctr]++;
  }

  //  printf("\n");
  printf("\nOccupancy: \t\t Count");
  for(ii=0; ii<= CONFILCT_MAX; ii++){
    double perc = 100.0 * (double)s_count[ii]/(double)(NUM_BUCKETS);
    printf("\nBucket[%2u Fill]: \t %u \t (%4.2f)", ii, s_count[ii], perc);
  }

  printf("\n");

  uns balls_counter = 0;
  for(ii=0; ii<(NUM_BUCKETS*BALLS_PER_BUCKET); ii++){
    if(balls[ii].index_curr != (uns64)-1){
      balls_counter++;
    }
  }
  printf("\n%u\n", balls_counter);
}

/////////////////////////////////////////////////////
/////////////////////////////////////////////////////

void sanity_check(void){
  uns ii, count=0;
  uns count_ball = 0;

  for(ii=0; ii< NUM_BUCKETS; ii++){
    count += bucket[ii].balls_ctr;
  }

  for(ii=0; ii< NUM_BUCKETS*BALLS_PER_BUCKET; ii++){
    if(balls[ii].index_curr != (uns64)-1){
      count_ball++;
    }
  }


  if(count != count_ball){
    printf("\n*** Sanity Check Failed, BucketCount: %u, BallCount: %u*****\n", count, count_ball);
  }
}

/////////////////////////////////////////////////////
// Randomly Initialize all the Buckets with Balls (NumBuckets * BallsPerBucket) 
/////////////////////////////////////////////////////

void init_buckets(void){
  uns64 ii;

  assert(NUM_SKEWS * NUM_BUCKETS_PER_SKEW == NUM_BUCKETS);
  
  for(ii=0; ii<NUM_BUCKETS; ii++){
    bucket[ii].evict_ctr = 0;
    bucket[ii].conflict_ctr = 0;
    bucket[ii].balls_ctr = 0;
    bucket[ii].bucket_ball.clear();
  }
 
  for(ii=0; ii<(NUM_BUCKETS*BALLS_PER_BUCKET); ii++){
    balls[ii].index_curr = -1;
    balls[ii].index_1 = -1;
    balls[ii].index_2 = -1;
  }
  for(ii=0; ii<(NUM_BUCKETS*BALLS_PER_BUCKET); ii++){
    balls[ii].index_curr = -1;
    if(ii < NUM_BUCKETS*BALLS_PER_BUCKET){
      insert_ball(ii);
      // remove_ball();
    }
  }

  for(ii=0; ii<=MAX_FILL; ii++){
   stat_counts[ii]=0;
  }

  sanity_check();
  init_buckets_done = true;
}

/////////////////////////////////////////////////////
// Randomly remove a ball and
// then insert a new ball with Power-of-Choices Install
/////////////////////////////////////////////////////

uns  remove_and_insert(void){
  
  uns res = 0;

  // remove_ball();
  uns ii;
  for(ii=0; ii<= NUM_BUCKETS*BALLS_PER_BUCKET; ii++){
    if(balls[ii].index_curr == (uns64)-1){
      if(first_done == 0){
        target_ball = ii;
        first_done = 1;
      }
      res = insert_ball(ii);
      break;
    }
  }
  

  if(res <= MAX_FILL){
    stat_counts[res]++;
  }else{
    printf("Overflow\n");
    exit(-1);
  }

  //printf("Res: %u\n", res);
  return res;
}



/////////////////////////////////////////////////////
/////////////////////////////////////////////////////

int main(int argc, char* argv[]){

  //Get arguments:
  assert((argc == 4) && "Need 3 arguments: (EXTRA_BUCKET_CAPACITY:[0-8] BN_BALL_THROWS:[1-10^5] SEED:[1-400])");
  EXTRA_BUCKET_CAPACITY = atoi(argv[1]);
  SPILL_THRESHOLD = BASE_WAYS_PER_SKEW + EXTRA_BUCKET_CAPACITY;
  NUM_BILLION_TRIES  = atoi(argv[2]);
  myseed = atoi(argv[3]);

  printf("Cache Configuration: %d MB, %d skews, %d ways (%d ways/skew)\n",CACHE_SZ_BYTES/1024/1024,NUM_SKEWS,NUM_SKEWS*BASE_WAYS_PER_SKEW,BASE_WAYS_PER_SKEW);
  printf("AVG-BALLS-PER-BUCKET:%d, BUCKET-SPILL-THRESHOLD:%d \n",BASE_WAYS_PER_SKEW,SPILL_THRESHOLD);
  printf("Simulation Parameters - BALL_THROWS:%llu, SEED:%d\n\n",(unsigned long long)NUM_BILLION_TRIES*(unsigned long long)BILLION_TRIES,myseed);
  
  uns64 ii;
  mtrand->seed(myseed);

  //Initialize Buckets
  init_buckets();display_histogram();
  printf("\nTarget 1 Conflict Count: %u , Target 2 Conflict Count : %u.\n", bucket[target_index1].conflict_ctr, bucket[target_index2].conflict_ctr);
  spill_count = 0;
  target_spill_count_1 = 0;
  target_spill_count_2 = 0;
  target_reloc_count_1 = 0;
  target_reloc_count_2 = 0;
  target_spill_count = 0;
  target_reloc_count = 0;
  cuckoo_spill_count = 0;

  //Ensure Total Balls in Buckets is Conserved.
  sanity_check();

  printf("Starting --  (Dot printed every 100M Ball throws) \n");

  //N Billion Ball Throws
  for (uns64 bn_i=0 ; bn_i < NUM_BILLION_TRIES; bn_i++) {    
    //1 Billion Ball Throws
    for(uns64 hundred_mn_count=0; hundred_mn_count<10; hundred_mn_count++){
      //In multiples of 100 Million Ball Throws.
      for(ii=0; ii<HUNDRED_MILLION_TRIES; ii++){
        //Insert and Remove Ball
        remove_and_insert();
        balls_time++;     
      }
      printf(".");fflush(stdout);
      if(bn_i == 0){
        printf(" %dhundred_mn_count\n",hundred_mn_count+1);fflush(stdout);    
        display_histogram();
        printf("\n      Target 1 Conflict Count: %u , Target 2 Conflict Count : %u.\n", bucket[target_index1].conflict_ctr, bucket[target_index2].conflict_ctr);
      }
    }    
    //Ensure Total Balls in Buckets is Conserved.
    sanity_check();
    //Print count of Balls Thrown.
    printf(" %dBn\n",bn_i+1);fflush(stdout);    
    display_histogram();
    printf("\n      Target 1 Conflict Count: %u , Target 2 Conflict Count : %u.\n", bucket[target_index1].conflict_ctr, bucket[target_index2].conflict_ctr);
  }

  printf("\n\nBucket-Occupancy Snapshot at End of Experiment\n");
  display_histogram();
  printf("\n\n");

  printf("Distribution of Bucket-Occupancy (Averaged across Ball Throws) => Used for P(Bucket = k balls) calculation \n");
  printf("\nOccupancy: \t\t %16s \t P(Bucket=k balls)","Count");
  for(ii=0; ii<= MAX_FILL; ii++){
    double perc = 100.0 * (double)bucket_fill_observed[ii]/(NUM_SKEWS*(double)NUM_BILLION_TRIES*(double)BILLION_TRIES);
    printf("\nBucket[%2u Fill]: \t %16llu \t (%5.3f)", ii, bucket_fill_observed[ii], perc);
  }

  printf("\n\n\n");

  printf("Distribution of Balls-in-Dest-Bucket on Ball-Insertion (Best-Of-2 Indexed-Buckets) => Spill-Count = Spills from Bucket-With-%d-Balls\n",SPILL_THRESHOLD);
  //  printf("\n");
  printf("\nBalls-in-Dest-Bucket (k) \t\t Spills from Bucket-With-k-Balls)\n");
  for(ii=0; ii<=MAX_FILL; ii++){
    double perc = 100.0*(double)(stat_counts[ii])/(double)((double)NUM_BILLION_TRIES*(double)BILLION_TRIES);
    printf("%2llu:\t\t\t\t %16llu\t (%5.3f)\n", ii, stat_counts[ii], perc);
  }

  printf("\nTarget 1 Conflict Count: %u , Target 2 Conflict Count : %u.\n", bucket[target_index1].conflict_ctr, bucket[target_index2].conflict_ctr);
  printf("\nSpill Count: %llu (%5.3f)\n", spill_count,
         100.0* (double)spill_count/(double)((double)NUM_BILLION_TRIES*(double)BILLION_TRIES));
  printf("\nTarget 1 Spill Count: %llu (%5.3f)\n", target_spill_count_1,
         100.0* (double)target_spill_count_1/(double)((double)NUM_BILLION_TRIES*(double)BILLION_TRIES));
  printf("\nTarget 2 Spill Count: %llu (%5.3f)\n", target_spill_count_2,
         100.0* (double)target_spill_count_2/(double)((double)NUM_BILLION_TRIES*(double)BILLION_TRIES));
  printf("\nTarget 1 Reloc Count: %llu (%5.3f)\n", target_reloc_count_1,
         100.0* (double)target_reloc_count_1/(double)((double)NUM_BILLION_TRIES*(double)BILLION_TRIES));
  printf("\nTarget 2 Reloc Count: %llu (%5.3f)\n", target_reloc_count_2,
         100.0* (double)target_reloc_count_2/(double)((double)NUM_BILLION_TRIES*(double)BILLION_TRIES));
  printf("\nTarget Spill Count: %llu (%5.3f)\n", target_spill_count,
         100.0* (double)target_spill_count/(double)((double)NUM_BILLION_TRIES*(double)BILLION_TRIES));
  printf("\nTarget Reloc Count: %llu (%5.3f)\n", target_reloc_count,
         100.0* (double)target_reloc_count/(double)((double)NUM_BILLION_TRIES*(double)BILLION_TRIES));
  printf("\nCuckoo Spill Count: %llu (%5.3f)\n", cuckoo_spill_count,
         100.0* (double)cuckoo_spill_count/(double)((double)NUM_BILLION_TRIES*(double)BILLION_TRIES));

  return 0;
}


