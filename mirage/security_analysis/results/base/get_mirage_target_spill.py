import os
import re
import numpy as np
import matplotlib.pyplot as plt
import csv

base_dir = "./raw_results"
ballcount_dirs = [f"BallCount{bc_k}" for bc_k in [2, 5, 10, 20, 30, 40, 50, 60, 80, 100, 110]]

t1_pattern = re.compile(r"Target 1 Spill Count:\s+(\d+)")
t2_pattern = re.compile(r"Target 2 Spill Count:\s+(\d+)")
gle_pattern = re.compile(r"Target GLE Count:\s+(\d+)\s+\(([\d.]+)\)")

x_vals = []
y_vals = []   # avg spill count
z_vals = []   # avg GLE count
y_prime = []  # transformed spill probability
y_doubleprime = []  # final y``

for idx, bc_dir in enumerate(ballcount_dirs, 1):
    dir_path = os.path.join(base_dir, bc_dir)
    if not os.path.isdir(dir_path):
        print(f"Directory not found: {dir_path}")
        continue

    t_avg_list = []
    gle_list = []

    for i in range(100):
        filename = f"Base8.ExtraWays6.Exp{i}.out"
        file_path = os.path.join(dir_path, filename)
        if not os.path.exists(file_path):
            print(f"File not found: {file_path}")
            continue

        with open(file_path, "r") as f:
            content = f.read()

        t1 = t2 = gle = None

        t1_match = t1_pattern.search(content)
        t2_match = t2_pattern.search(content)
        gle_match = gle_pattern.search(content)

        if t1_match and t2_match:
            t1 = int(t1_match.group(1))
            t2 = int(t2_match.group(1))
            t_avg_list.append((t1 + t2) / 2)

        if gle_match:
            gle_val = float(gle_match.group(1))
            gle_list.append(gle_val)

    if not t_avg_list or not gle_list:
        print(f"Skipping {bc_dir}, no valid data.")
        continue

    y = np.mean(t_avg_list)
    z = np.mean(gle_list)
    y_p = 1 - (13 / 14) ** y
    y_pp = 1-(1-y_p)*(1-z)

    x = int(bc_dir.replace("BallCount", "")) * 1000

    x_vals.append(x)
    y_vals.append(y)
    z_vals.append(z)
    y_prime.append(y_p)
    y_doubleprime.append(y_pp)

with open("mirage_target_spill.csv", "w", newline="") as f:
    writer = csv.writer(f)
    writer.writerow(["BallThrows", "AvgGLE", "SpillProb", "FinalProb"])
    for x, z, yp, ypp in zip(x_vals, z_vals, y_prime, y_doubleprime):
        writer.writerow([x, f"{z:.6f}", yp, ypp])

plt.figure(figsize=(8, 5))
plt.plot(x_vals, y_doubleprime, marker='o', label="EST:SpillProb + GLE")
plt.plot(x_vals, y_prime, marker='x', label="EST:SpillProb")
plt.xlabel("Ball Throws")
plt.ylabel("Probability")
plt.title("MIRAGE")
plt.grid(True)
plt.tight_layout()
plt.legend()
plt.savefig("mirage_target_spill.png")
plt.show()
