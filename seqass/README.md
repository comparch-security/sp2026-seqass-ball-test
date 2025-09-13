# Buckets-and-Balls Security Analysis

This repository provides an experimental framework for analyzing **buckets-and-balls models** based on [MIRAGE](https://github.com/gururaj-s/MIRAGE).  
It contains two primary branches for separate experiment setups:

- **`master` branch** – Implements the **SeqASS buckets-and-balls** experiment.
- **`mirage` branch** – Implements the **MIRAGE buckets-and-balls** experiment.

---

## 📂 Repository Structure
```
security_analysis/
├── src/                   # Core simulation source code
├── results/base/          # Default experiment results and scripts
├── Makefile               # Build system
└── ...                    # Additional support files
```

---

## 🔧 Build Instructions

### 1. Clone and Checkout Desired Branch
```bash
# Example: for the SeqASS experiment
git clone git@github.com:wangzd12138/seqass-bucketsNballs.git
cd secure-analysis
git checkout master    # or git checkout mirage
```

### 2. Compile
```bash
cd security_analysis/
make
```

---

## ▶️ Running Experiments

### SeqASS (master branch)
```bash
cd security_analysis/results/base/
./run_size.sh n
```
Where `n` is the number of experiment repetitions.  
⚠️ **Note:** `run_size.sh` spawns **15 parallel processes by default**. Adjust the script if you need to limit concurrency.

#### Adjusting Conflict Counter Limit
The default SeqASS conflict counter maximum CL is **7**.  
To change it (e.g., set CL=15), modify:

```cpp
// File: security_analysis/src/bucketsNballs_kExtraWays_NBn.cpp
#define CONFILCT_MAX (7)
```

---

### MIRAGE (mirage branch)
```bash
cd security_analysis/results/base/
./run_size.sh n
```
Where `n` is the number of experiment repetitions.

---

## 📊 Post-Processing

### SeqASS Data
```bash
python3 get_seqass_target_spill.py
```
This generates two files under `security_analysis/results/base/`:
- `seqass_target_spill.csv` – Raw experimental data
- `seqass_target_spill.png` – Visualization of SeqASS spill probability

### MIRAGE Data
```bash
python3 get_mirage_target_spill.py
```
This generates two files under `security_analysis/results/base/`:
- `mirage_target_spill.csv` – Raw experimental data
- `mirage_target_spill.png` – Visualization of MIRAGE spill probability

#### Interpreting `mirage_target_spill.png`
- **EST:SpillProb + GLE** – Estimates considering both *global random eviction* and *Set Associativity Eviction (SAE)*.
- **EST:SpillProb** – Estimates considering only SAE (without global random eviction).

