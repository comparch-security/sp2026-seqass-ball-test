#!/usr/bin/env bash

NUM_EXP=${1:-1}
MAX_PARALLEL=4

function wait_for_available_slot {
    while (( $(jobs -rp | wc -l) >= MAX_PARALLEL )); do
        sleep 0.5
    done
}

echo "Running Buckets & Balls Simulation for WaysPerSkew=8 (1 to 30 Billion Balls)"
for NUM_BILLION_BALLS_PER_EXP in {1..10}; do
    NUM_BALL_DIR="BallCount${NUM_BILLION_BALLS_PER_EXP}"
    OUTDIR="raw_results/${NUM_BALL_DIR}"

    echo ">> [${NUM_BALL_DIR}] Throwing $((NUM_BILLION_BALLS_PER_EXP * NUM_EXP)) Billion Balls"

    mkdir -p "$OUTDIR"
    rm -rf "$OUTDIR"/*

    ## Run Empirical Results for Extra-Ways = 1 to 6
    for extra_ways_per_skew in 0; do
        for (( i=0; i<NUM_EXP; i++ )); do
            wait_for_available_slot 

            RAND_ID=$(od -An -N2 -tu4 /dev/urandom | tr -d ' ')
            stdbuf -oL ../../bin/mirage8WPS_kExtraWays_NBn.o $extra_ways_per_skew $NUM_BILLION_BALLS_PER_EXP $RAND_ID \
                >> "$OUTDIR/Base8.ExtraWays${extra_ways_per_skew}.Exp${i}.out" &

        done
    done

    wait
    echo ">> [${NUM_BALL_DIR}] Finished."
done

echo "All experiments completed."
