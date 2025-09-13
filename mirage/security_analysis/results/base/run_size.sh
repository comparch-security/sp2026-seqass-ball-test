#!/usr/bin/env bash

NUM_EXP=${1:-1}

for NUM_BILLION_BALLS_PER_EXP in 2 5 10 20 30 40 50 60 80 100 110; do
    NUM_BALL_DIR="BallCount${NUM_BILLION_BALLS_PER_EXP}"
    OUTDIR="raw_results/${NUM_BALL_DIR}"
    
    echo ">> [${NUM_BALL_DIR}] Throwing Balls"
    
    mkdir -p "$OUTDIR"
    rm -rf "$OUTDIR"/*

    for extra_ways_per_skew in 6; do
        for (( i=0; i<NUM_EXP; i++ )); do
            stdbuf -oL ../../bin/mirage8WPS_kExtraWays_NBn.o $extra_ways_per_skew $NUM_BILLION_BALLS_PER_EXP $i \
                >> "$OUTDIR/Base8.ExtraWays${extra_ways_per_skew}.Exp${i}.out" &
        done
    done

    wait
    echo ">> [${NUM_BALL_DIR}] Finished."
done

echo "All experiments completed."
