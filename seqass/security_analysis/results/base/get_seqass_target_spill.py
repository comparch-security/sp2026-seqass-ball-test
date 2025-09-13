import os
import re
import numpy as np
import matplotlib.pyplot as plt
import csv

base_dir = "./raw_results"
ballcount_dirs = [f"BallCount{bc_k}" for bc_k in [2, 5, 10, 20, 30, 40, 50, 60, 80, 100, 110]]

ts1_pattern = re.compile(r"Target 1 Spill Count:\s+(\d+)")
ts2_pattern = re.compile(r"Target 2 Spill Count:\s+(\d+)")

tr1_pattern = re.compile(r"Target 1 Reloc Count:\s+(\d+)")
tr2_pattern = re.compile(r"Target 2 Reloc Count:\s+(\d+)")

ts_pattern = re.compile(r"Target Spill Count:\s+(\d+)")
tr_pattern = re.compile(r"Target Reloc Count:\s+(\d+)")

x_vals = []
y_vals = []
z_vals = []
y_prime = [] 
y_doubleprime = []

ts1_means = []
ts2_means = []
tr1_means = []
tr2_means = []
t1_all    = []
t2_all    = []

for idx, bc_dir in enumerate(ballcount_dirs, 1):
    dir_path = os.path.join(base_dir, bc_dir)
    if not os.path.isdir(dir_path):
        print(f"Directory not found: {dir_path}")
        continue

    ts_avg_list = []
    tr_avg_list = []
    ts_list = []
    tr_list = []
    gle_list = []

    ts1_list = []
    ts2_list = []
    tr1_list = []
    tr2_list = []

    for i in range(100):
        filename = f"Base8.ExtraWays0.Exp{i}.out"
        file_path = os.path.join(dir_path, filename)
        if not os.path.exists(file_path):
            print(f"File not found: {file_path}")
            continue

        with open(file_path, "r") as f:
            content = f.read()

        ts1 = ts2 = tr1 = tr2 = ts = tr = None

        ts1_match = ts1_pattern.search(content)
        ts2_match = ts2_pattern.search(content)
        
        tr1_match = tr1_pattern.search(content)
        tr2_match = tr2_pattern.search(content)

        ts_match = ts_pattern.search(content)
        tr_match = tr_pattern.search(content)

        if ts1_match and ts2_match:
            ts1 = int(ts1_match.group(1))
            ts2 = int(ts2_match.group(1))
            ts_avg_list.append(min(ts1, ts2))

        if tr1_match and tr2_match:
            tr1 = int(tr1_match.group(1))
            tr2 = int(tr2_match.group(1))
            tr_avg_list.append(min(tr1, tr2))
            ts1_list.append(ts1)
            ts2_list.append(ts2)
            tr1_list.append(tr1)
            tr2_list.append(tr2)

        if ts_match:
            ts = int(ts_match.group(1))
            ts_list.append(ts)
        
        if tr_match:
            tr = int(tr_match.group(1))
            tr_list.append(tr)

    if not tr_avg_list or not tr_list:
        print(f"Skipping {bc_dir}, no valid data.")
        continue

    ya = sum(1 for ts, tr in zip(ts_avg_list, tr_avg_list) if ts > 0 or tr > 0) / len(ts_avg_list)
    ys = sum(1 for ts in ts_list if ts > 0) / len(ts_list)
    yr = sum(1 for tr in tr_list if tr > 0) / len(ts_list)
    ysr = sum(1 for ts, tr in zip(ts_list, tr_list) if ts > 0 or tr > 0) / len(ts_list)

    x = int(bc_dir.replace("BallCount", "")) * 1000

    x_vals.append(x)
    y_vals.append(ya)
    z_vals.append(ys)
    y_prime.append(yr)
    y_doubleprime.append(ysr)

    ts1_means.append(sum(1 for a in ts1_list if a > 0) / len(ts1_list))
    ts2_means.append(sum(1 for a in ts2_list if a > 0) / len(ts1_list))
    tr1_means.append(sum(1 for a in tr1_list if a > 0) / len(ts1_list))
    tr2_means.append(sum(1 for a in tr2_list if a > 0) / len(ts1_list))
    t1_all.append(sum(1 for ts, tr in zip(ts1_list, tr1_list) if ts > 0 or tr > 0) / len(ts1_list))
    t2_all.append(sum(1 for ts, tr in zip(ts2_list, tr2_list) if ts > 0 or tr > 0) / len(ts1_list))


with open("seqass_target_spill.csv", "w", newline="") as f:
    writer = csv.writer(f)
    writer.writerow(["BallThrows", "Spill", "Reloc", "Spill+Reloc"])
    for x, ya, ys, yr, ysr in zip(x_vals, y_vals, z_vals, y_prime, y_doubleprime):
        writer.writerow([x, ys, yr, ysr])

plt.figure(figsize=(8, 5))
plt.plot(x_vals, z_vals, marker='o', label="Spill")
plt.plot(x_vals, y_prime, marker='o', label="Reloc")
plt.plot(x_vals, y_doubleprime, marker='s', linestyle='--', label="Spill+Reloc")

plt.xlabel("Ball Throws")
plt.ylabel("Probability")
plt.title("Seqass")
plt.grid(True)
plt.tight_layout()
plt.legend()
plt.savefig("seqass_target_spill.png")
plt.show()