#!/usr/bin/env bash
set -euo pipefail

BIN="./merge"
OUT="results.csv"
RUNS=4

# Μεγέθη πίνακα (10^6, 10^7, 10^8) και αριθμός νημάτων
SIZES=(1000000 10000000 100000000)
THREADS=(1 2 4 8)

make

echo "size,mode,threads,time_avg" > "$OUT"

for n in "${SIZES[@]}"; do
    # --- Serial εκτέλεση ---
    echo "Running: N=$n mode=serial threads=1 ($RUNS runs)..."
    sum=0
    for r in $(seq 1 "$RUNS"); do
        output=$("$BIN" "$n" serial 1)
        t=$(echo "$output" | awk -F'Time=' '{print $2}' | awk '{print $1}')
        sum=$(awk -v a="$sum" -v b="$t" 'BEGIN {printf "%.9f", a+b}')
    done
    avg=$(awk -v s="$sum" -v k="$RUNS" 'BEGIN {printf "%.6f", s/k}')
    echo "$n,serial,1,$avg" >> "$OUT"

    # --- Parallel εκτελέσεις ---
    for th in "${THREADS[@]}"; do
        echo "Running: N=$n mode=parallel threads=$th ($RUNS runs)..."
        sum=0
        for r in $(seq 1 "$RUNS"); do
            output=$("$BIN" "$n" parallel "$th")
            t=$(echo "$output" | awk -F'Time=' '{print $2}' | awk '{print $1}')
            sum=$(awk -v a="$sum" -v b="$t" 'BEGIN {printf "%.9f", a+b}')
        done
        avg=$(awk -v s="$sum" -v k="$RUNS" 'BEGIN {printf "%.6f", s/k}')
        echo "$n,parallel,$th,$avg" >> "$OUT"
    done
done

echo "Done! Results saved to $OUT"