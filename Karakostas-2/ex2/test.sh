#!/usr/bin/env bash
set -euo pipefail

BIN="./sparse"
OUT="results.csv"
RUNS=4

# Experiment parameters (adjust as needed for your machine)
SIZES=(1000 3000 5000)
SPARSITIES=(0.0 0.5 0.9 0.99)
LOOPS=(1 5 10 20)
THREADS=(1 2 4 8)

make

echo "size,sparsity,loops,threads,csc_build_ser,csc_build_par,csc_ser,csc_par,dense_ser,dense_par" > "$OUT"

for n in "${SIZES[@]}"; do
    for sp in "${SPARSITIES[@]}"; do
        for lp in "${LOOPS[@]}"; do
            for th in "${THREADS[@]}"; do
                echo "Running: N=$n sparsity=$sp loops=$lp threads=$th ($RUNS runs)..."

                sum_bs=0; sum_bp=0
                sum_cs=0; sum_cp=0
                sum_ds=0; sum_dp=0

                for r in $(seq 1 "$RUNS"); do
                    output=$("$BIN" "$n" "$sp" "$lp" "$th")

                    bs=$(echo "$output" | awk '/Sequential CSC creation:/ {print $4}')
                    bp=$(echo "$output" | awk '/Parallel CSC creation:/ {print $4}')
                    cs=$(echo "$output" | awk '/Sequential CSC multiplication:/ {print $4}')
                    cp=$(echo "$output" | awk '/Parallel CSC multiplication:/ {print $4}')
                    ds=$(echo "$output" | awk '/Sequential Dense multiplication:/ {print $4}')
                    dp=$(echo "$output" | awk '/Parallel Dense multiplication:/ {print $4}')

                    sum_bs=$(awk -v a="$sum_bs" -v b="$bs" 'BEGIN {printf "%.9f", a+b}')
                    sum_bp=$(awk -v a="$sum_bp" -v b="$bp" 'BEGIN {printf "%.9f", a+b}')
                    sum_cs=$(awk -v a="$sum_cs" -v b="$cs" 'BEGIN {printf "%.9f", a+b}')
                    sum_cp=$(awk -v a="$sum_cp" -v b="$cp" 'BEGIN {printf "%.9f", a+b}')
                    sum_ds=$(awk -v a="$sum_ds" -v b="$ds" 'BEGIN {printf "%.9f", a+b}')
                    sum_dp=$(awk -v a="$sum_dp" -v b="$dp" 'BEGIN {printf "%.9f", a+b}')
                done

                avg_bs=$(awk -v s="$sum_bs" -v k="$RUNS" 'BEGIN {printf "%.6f", s/k}')
                avg_bp=$(awk -v s="$sum_bp" -v k="$RUNS" 'BEGIN {printf "%.6f", s/k}')
                avg_cs=$(awk -v s="$sum_cs" -v k="$RUNS" 'BEGIN {printf "%.6f", s/k}')
                avg_cp=$(awk -v s="$sum_cp" -v k="$RUNS" 'BEGIN {printf "%.6f", s/k}')
                avg_ds=$(awk -v s="$sum_ds" -v k="$RUNS" 'BEGIN {printf "%.6f", s/k}')
                avg_dp=$(awk -v s="$sum_dp" -v k="$RUNS" 'BEGIN {printf "%.6f", s/k}')

                echo "$n,$sp,$lp,$th,$avg_bs,$avg_bp,$avg_cs,$avg_cp,$avg_ds,$avg_dp" >> "$OUT"
            done
        done
    done
done

echo "Done. Results saved to $OUT"