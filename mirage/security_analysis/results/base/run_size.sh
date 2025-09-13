#!/usr/bin/env bash

NUM_EXP=${1:-1}

echo "Running Buckets & Balls Simulation for WaysPerSkew=8 (1 to 30 Billion Balls)"
for NUM_BILLION_BALLS_PER_EXP in {1..10}; do
    NUM_BALL_DIR="BallCount${NUM_BILLION_BALLS_PER_EXP}"
    OUTDIR="raw_results/${NUM_BALL_DIR}"
    
    echo ">> [${NUM_BALL_DIR}] Throwing $((NUM_BILLION_BALLS_PER_EXP * NUM_EXP)) Billion Balls"
    
    mkdir -p "$OUTDIR"
    rm -rf "$OUTDIR"/*

    for extra_ways_per_skew in 6; do
        for (( i=0; i<NUM_EXP; i++ )); do
            stdbuf -oL ../../bin/mirage8WPS_kExtraWays_NBn.o $extra_ways_per_skew $NUM_BILLION_BALLS_PER_EXP $i \
                >> "$OUTDIR/Base8.ExtraWays${extra_ways_per_skew}.Exp${i}.out" &
        done
    done

    while true; do
        exp_count=$(ps aux | grep -i "mirage8WPS_kExtraWays_NBn.o" | grep -v "grep" | wc -l)
        if [ "$exp_count" -eq 0 ]; then
            break
        fi
        sleep 30
    done

    echo ">> [${NUM_BALL_DIR}] Finished."
done

echo "All experiments completed."
