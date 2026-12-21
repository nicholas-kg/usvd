import os
import pandas as pd
import matplotlib.pyplot as plt

OUT_DIR = "graphs"
os.makedirs(OUT_DIR, exist_ok=True)

df = pd.read_csv("results.csv")

sizes = sorted(df["size"].unique())
threads_list = sorted(df[df["mode"] == "parallel"]["threads"].unique())

# Υπολογισμός serial χρόνου ανά μέγεθος N για το speedup
serial_times = df[df["mode"] == "serial"].set_index("size")["time_avg"].to_dict()

# ---------------------------------------------------------
# 1. Χρόνος εκτέλεσης vs Threads (ένα subplot ανά N)
# ---------------------------------------------------------
fig, axes = plt.subplots(1, len(sizes), figsize=(5 * len(sizes), 4.5), sharey=False)
if len(sizes) == 1:
    axes = [axes]

for ax, n in zip(axes, sizes):
    sub_par = df[(df["size"] == n) & (df["mode"] == "parallel")].sort_values("threads")
    t_ser = serial_times.get(n)

    ax.plot(sub_par["threads"], sub_par["time_avg"], marker="o", label="Parallel (OpenMP task)")
    if t_ser is not None:
        ax.axhline(y=t_ser, color="red", linestyle="--", label=f"Serial ({t_ser:.3f} s)")

    ax.set_title(f"N = {n:,}")
    ax.set_xlabel("Number of Threads")
    ax.set_ylabel("Execution Time (s)")
    ax.set_xticks(threads_list)
    ax.grid(True, alpha=0.3)
    ax.legend(fontsize=8)

fig.suptitle("Mergesort Execution Time vs Threads", fontsize=13, fontweight="bold")
plt.tight_layout(rect=[0, 0, 1, 0.93])
plt.savefig(os.path.join(OUT_DIR, "time_vs_threads.png"), dpi=150)
plt.close()

# ---------------------------------------------------------
# 2. Speedup vs Threads (όλα τα N μαζί)
# ---------------------------------------------------------
plt.figure(figsize=(8, 5))
for n in sizes:
    sub_par = df[(df["size"] == n) & (df["mode"] == "parallel")].sort_values("threads")
    t_ser = serial_times.get(n)
    if t_ser is None or sub_par.empty:
        continue
    speedup = t_ser / sub_par["time_avg"]
    plt.plot(sub_par["threads"], speedup, marker="o", label=f"N = {n:,}")

plt.plot(threads_list, threads_list, linestyle="--", color="gray", alpha=0.7, label="Ideal")
plt.title("Parallel Mergesort Speedup vs Threads")
plt.xlabel("Number of Threads")
plt.ylabel("Speedup (T_serial / T_parallel)")
plt.xticks(threads_list)
plt.grid(True, alpha=0.3)
plt.legend()
plt.tight_layout()
plt.savefig(os.path.join(OUT_DIR, "speedup_vs_threads.png"), dpi=150)
plt.close()

print(f"Done! Plots saved inside '{OUT_DIR}/'")