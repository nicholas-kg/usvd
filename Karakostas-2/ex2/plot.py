import os
import pandas as pd
import matplotlib.pyplot as plt

# Δημιουργία φακέλου για να μην γεμίσει το directory με εικόνες
OUT_DIR = "graphs"
os.makedirs(OUT_DIR, exist_ok=True)

df = pd.read_csv("results.csv")
df["csc_total_par"] = df["csc_build_par"] + df["csc_par"]
df["csc_build_speedup"] = df["csc_build_ser"] / df["csc_build_par"]
df["csc_mv_speedup"] = df["csc_ser"] / df["csc_par"]
df["dense_mv_speedup"] = df["dense_ser"] / df["dense_par"]

sizes = sorted(df["size"].unique())
sparsities = sorted(df["sparsity"].unique())
loops_list = sorted(df["loops"].unique())
threads_list = sorted(df["threads"].unique())

ref_sp = 0.9 if 0.9 in sparsities else sparsities[-1]
ref_lp = 10 if 10 in loops_list else loops_list[-1]
ref_th = threads_list[-1]

# ---------------------------------------------------------
# 1. Για ΚΑΘΕ μέγεθος N: Speedup vs Threads (για κάθε sparsity)
# ---------------------------------------------------------
for n in sizes:
    s_n = df[(df["size"] == n) & (df["loops"] == ref_lp)]
    if s_n.empty:
        continue

    fig, axes = plt.subplots(2, 2, figsize=(12, 9), sharex=True, sharey=True)
    axes = axes.flatten()
    fig.suptitle(f"Speedup vs Threads — N={n}, loops={ref_lp}", fontsize=14, fontweight="bold")

    for idx, sp in enumerate(sparsities[:4]):  # έως 4 subplots (π.χ. 0.0, 0.5, 0.9, 0.99)
        ax = axes[idx]
        sub = s_n[s_n["sparsity"] == sp].sort_values("threads")
        if sub.empty:
            ax.set_visible(False)
            continue

        ax.plot(sub["threads"], sub["csc_build_speedup"], marker="o", label="CSC Build")
        ax.plot(sub["threads"], sub["csc_mv_speedup"], marker="s", label="CSC SpMV")
        ax.plot(sub["threads"], sub["dense_mv_speedup"], marker="^", label="Dense MV")
        ax.plot(sub["threads"], sub["threads"], linestyle="--", color="gray", alpha=0.7, label="Ideal")
        ax.set_title(f"Sparsity = {sp * 100:.0f}%")
        ax.set_xticks(threads_list)
        ax.grid(True, alpha=0.3)
        ax.set_xlabel("Threads")
        ax.set_ylabel("Speedup (T_ser / T_par)")
        ax.legend(fontsize=8)

    plt.tight_layout(rect=[0, 0, 1, 0.95])
    plt.savefig(os.path.join(OUT_DIR, f"speedup_threads_N{n}.png"), dpi=150)
    plt.close()

# ---------------------------------------------------------
# 2. Για ΚΑΘΕ μέγεθος N: CSC Total vs Dense MV συναρτήσει Sparsity
# ---------------------------------------------------------
for n in sizes:
    s_n = df[(df["size"] == n) & (df["loops"] == ref_lp) & (df["threads"] == ref_th)].sort_values("sparsity")
    if s_n.empty:
        continue

    plt.figure(figsize=(8, 5))
    plt.plot(s_n["sparsity"] * 100, s_n["csc_total_par"], marker="o", label="CSC Total (Build + SpMV)")
    plt.plot(s_n["sparsity"] * 100, s_n["csc_par"], marker="x", linestyle="--", label="CSC SpMV only")
    plt.plot(s_n["sparsity"] * 100, s_n["dense_par"], marker="s", label="Dense MV")
    plt.title(f"CSC vs Dense by Sparsity (N={n}, loops={ref_lp}, threads={ref_th})")
    plt.xlabel("Sparsity (%)")
    plt.ylabel("Execution Time (s)")
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()
    plt.savefig(os.path.join(OUT_DIR, f"csc_vs_dense_sparsity_N{n}.png"), dpi=150)
    plt.close()

# ---------------------------------------------------------
# 3. Για ΚΑΘΕ μέγεθος N: CSC Total vs Dense MV συναρτήσει Loops
# ---------------------------------------------------------
for n in sizes:
    s_n = df[(df["size"] == n) & (df["sparsity"] == ref_sp) & (df["threads"] == ref_th)].sort_values("loops")
    if s_n.empty:
        continue

    plt.figure(figsize=(8, 5))
    plt.plot(s_n["loops"], s_n["csc_total_par"], marker="o", label="CSC Total (Build + SpMV)")
    plt.plot(s_n["loops"], s_n["csc_par"], marker="x", linestyle="--", label="CSC SpMV only")
    plt.plot(s_n["loops"], s_n["dense_par"], marker="s", label="Dense MV")
    plt.title(f"CSC vs Dense by Iterations (N={n}, sparsity={ref_sp*100:.0f}%, threads={ref_th})")
    plt.xlabel("Multiplication Iterations (loops)")
    plt.ylabel("Execution Time (s)")
    plt.xticks(loops_list)
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()
    plt.savefig(os.path.join(OUT_DIR, f"csc_vs_dense_loops_N{n}.png"), dpi=150)
    plt.close()

# ---------------------------------------------------------
# 4. Συγκριτικό Grid: CSC Total vs Dense MV για ΟΛΑ τα N μαζί
# ---------------------------------------------------------
fig, axes = plt.subplots(1, len(sizes), figsize=(5 * len(sizes), 4.5), sharey=False)
if len(sizes) == 1:
    axes = [axes]

for ax, n in zip(axes, sizes):
    sub = df[(df["size"] == n) & (df["sparsity"] == ref_sp) & (df["threads"] == ref_th)].sort_values("loops")
    ax.plot(sub["loops"], sub["csc_total_par"], marker="o", label="CSC Total")
    ax.plot(sub["loops"], sub["csc_par"], marker="x", linestyle="--", label="CSC SpMV")
    ax.plot(sub["loops"], sub["dense_par"], marker="s", label="Dense MV")
    ax.set_title(f"N = {n}")
    ax.set_xlabel("Loops")
    ax.set_ylabel("Time (s)")
    ax.set_xticks(loops_list)
    ax.grid(True, alpha=0.3)
    ax.legend(fontsize=8)

fig.suptitle(f"All Sizes Comparison — sparsity={ref_sp*100:.0f}%, threads={ref_th}", fontsize=13, fontweight="bold")
plt.tight_layout(rect=[0, 0, 1, 0.93])
plt.savefig(os.path.join(OUT_DIR, "comparison_all_sizes_loops.png"), dpi=150)
plt.close()

print(f"Done! Saved all plots inside '{OUT_DIR}/' for N = {sizes}.")