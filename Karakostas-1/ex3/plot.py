import pandas as pd
import matplotlib.pyplot as plt

# Read benchmark results
data = pd.read_csv("results.csv")

# Graph 1: Execution times
plt.figure(figsize=(10, 6))

plt.plot(data["Size"], data["Sequential"],
         marker="o", label="Sequential")

plt.plot(data["Size"], data["Parallel"],
         marker="o", label="Parallel")

plt.xlabel("Array Size")
plt.ylabel("Execution Time (seconds)")
plt.title("Sequential vs Parallel Execution Time")
plt.yscale("log")
plt.xscale("log")
plt.legend()
plt.grid(True)

plt.savefig("execution_times.png", dpi=300)
plt.show()

# Graph 2: Speedup
plt.figure(figsize=(10, 6))

plt.plot(data["Size"], data["Speedup"],
         marker="o", label="Speedup")

plt.axhline(y=1, linestyle="--", label="No speedup")

plt.xlabel("Array Size")
plt.ylabel("Speedup")
plt.title("Parallel Speedup vs Array Size")
plt.legend()
plt.xscale("log")
plt.grid(True)

plt.savefig("speedup.png", dpi=300)
plt.show()
