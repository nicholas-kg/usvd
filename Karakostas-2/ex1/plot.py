
import pandas as pd
import matplotlib.pyplot as plt
import os

# Read benchmark results
data = pd.read_csv("benchmark_averages.csv")

# Create directory for graphs
os.makedirs("graphs", exist_ok=True)

programs = data["program"].unique()
sizes = sorted(data["N"].unique())
threads = sorted(data["threads"].unique())

for program in programs:
    for N in sizes:

        subset = data[
            (data["program"] == program) &
            (data["N"] == N)
        ]

        if subset.empty:
            continue

        # --------------------------------
        # Execution time graph
        # --------------------------------
        plt.figure(figsize=(9, 6))

        # Sequential execution time (independent of thread count)
        sequential = (
            subset.groupby("p")["sequential_avg"]
            .mean()
            .sort_index()
        )

        plt.plot(
            sequential.index,
            sequential.values,
            marker="o",
            linestyle="--",
            color="black",
            label="Sequential"
        )

        # Parallel execution times
        for thread_count in threads:
            thread_data = subset[
                subset["threads"] == thread_count
            ].sort_values("p")

            if thread_data.empty:
                continue

            plt.plot(
                thread_data["p"],
                thread_data["parallel_avg"],
                marker="o",
                label=f"{thread_count} threads"
            )

        plt.xlabel("Power (p)")
        plt.ylabel("Execution time (seconds)")
        plt.yscale("log")
        plt.title(f"{program} - N={N} - Execution Time")
        plt.xticks(sorted(subset["p"].unique()))
        plt.legend()
        plt.grid(True)

        plt.savefig(f"graphs/{program}_time_N{N}.png")
        plt.close()

        # --------------------------------
        # Speedup graph
        # --------------------------------
        plt.figure(figsize=(9, 6))

        for thread_count in threads:
            thread_data = subset[
                subset["threads"] == thread_count
            ].sort_values("p")

            if thread_data.empty:
                continue

            plt.plot(
                thread_data["p"],
                thread_data["speedup"],
                marker="o",
                label=f"{thread_count} threads"
            )

        plt.axhline(
            y=1,
            linestyle="--",
            color="black",
            label="No speedup"
        )

        plt.xlabel("Power (p)")
        plt.ylabel("Speedup")
        plt.title(f"{program} - N={N} - Speedup")
        plt.xticks(sorted(subset["p"].unique()))
        plt.legend()
        plt.grid(True)

        plt.savefig(f"graphs/{program}_speedup_N{N}.png")
        plt.close()

print("Graphs generated successfully in the graphs/ directory.")
