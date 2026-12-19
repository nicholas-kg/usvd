#!/bin/bash

set -e

# Compile both programs
make

# Benchmark configuration
RUNS=5

SIZES=(50 128 256 512)
POWERS=(64 96 120)
THREADS=(2 4 8)

PROGRAMS=(matrix_pow trig_pow)

RAW_FILE="benchmark_raw.csv"
AVG_FILE="benchmark_averages.csv"

# CSV header
echo "program,N,p,threads,run,sequential,parallel" > "$RAW_FILE"

TMP_FILE=$(mktemp)
trap 'rm -f "$TMP_FILE"' EXIT

for program in "${PROGRAMS[@]}"; do
    echo "======================================"
    echo "Benchmarking $program"
    echo "======================================"

    for N in "${SIZES[@]}"; do
        for p in "${POWERS[@]}"; do
            for threads in "${THREADS[@]}"; do

                echo "Program: $program | N=$N | p=$p | Threads=$threads"

                for run in $(seq 1 "$RUNS"); do

                    # Run the program
                    if ! ./"$program" "$N" "$p" "$threads" > "$TMP_FILE" 2>&1; then
                        echo "ERROR: $program failed (N=$N, p=$p, threads=$threads)"
                        cat "$TMP_FILE"
                        exit 1
                    fi

                    # Extract execution times
                    seq_time=$(awk '/non parallel implementation/ {print $(NF-1)}' "$TMP_FILE")
                    par_time=$(awk '/prallel implementation/ {print $(NF-1)}' "$TMP_FILE")

                    # Check extraction
                    if [[ -z "$seq_time" || -z "$par_time" ]]; then
                        echo "ERROR: Could not extract execution times."
                        cat "$TMP_FILE"
                        exit 1
                    fi

                    # Save measurements to CSV
                    echo "$program,$N,$p,$threads,$run,$seq_time,$par_time" \
                        >> "$RAW_FILE"

                    echo "  Run $run/$RUNS: seq=$seq_time s | parallel=$par_time s"

                done
            done
        done
    done
done

# Calculate averages
awk -F',' '
BEGIN {
    OFS=","
}
NR == 1 {
    next
}
{
    key = $1 FS $2 FS $3 FS $4

    if (!(key in seen)) {
        seen[key] = 1
        order[++count] = key
    }

    seq_sum[key] += $6
    par_sum[key] += $7
    runs[key]++
}
END {
    print "program,N,p,threads,sequential_avg,parallel_avg,speedup"

    for (i = 1; i <= count; i++) {
        key = order[i]

        seq_avg = seq_sum[key] / runs[key]
        par_avg = par_sum[key] / runs[key]
        speedup = seq_avg / par_avg

        split(key, fields, FS)

        printf "%s,%s,%s,%s,%.9f,%.9f,%.4f\n", \
            fields[1], fields[2], fields[3], fields[4], \
            seq_avg, par_avg, speedup
    }
}
' "$RAW_FILE" > "$AVG_FILE"

echo ""
echo "======================================"
echo "Benchmark completed!"
echo "======================================"
echo "Raw results:     $RAW_FILE"
echo "Average results: $AVG_FILE"