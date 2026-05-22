# SimpleScalar Custom 2-bit Branch Predictor

## Project Overview

This project extends the **SimpleScalar PISA `sim-outorder` simulator** by implementing a custom **2-bit dynamic branch predictor** named `new_2bit`. The predictor was added to the existing SimpleScalar branch prediction framework and evaluated against built-in predictors such as `bimod` and `2lev`.

The goal of this project was to understand how branch prediction affects processor performance, control-flow behavior, CPI, IPC, execution time, branch hits, branch misses, and prediction accuracy.

## Key Highlights

- Added a new branch predictor type to SimpleScalar
- Modified core simulator files to support predictor creation, lookup, update, configuration, and statistics
- Implemented a 2-bit saturating counter state machine
- Added command-line support to select the new predictor
- Ran simulations using the PISA `sim-outorder` simulator
- Compared performance against existing branch predictors
- Analyzed CPI, IPC, execution time, branch misses, branch hits, and prediction accuracy

## Tools and Environment

- **Language:** C
- **Simulator:** SimpleScalar `sim-outorder`
- **Architecture:** PISA
- **Operating Environment:** Ubuntu on WSL
- **Benchmark:** `sjeng`
- **Input:** `reduced.txt`

## Files Modified

The following SimpleScalar source files were modified:

| File | Purpose |
|---|---|
| `bpred.h` | Added new predictor enum, structure, function prototypes, and state definitions |
| `bpred.c` | Implemented predictor creation, lookup, update, configuration, and statistics logic |
| `sim-outorder.c` | Added command-line option handling and simulator integration |

## Predictor Design

The custom predictor uses a **2-bit saturating counter** for each branch entry.

### Predictor States

| State | Meaning |
|---|---|
| `ST_NTAKEN` | Strongly not taken |
| `WK_NTAKEN` | Weakly not taken |
| `WK_TAKEN` | Weakly taken |
| `ST_TAKEN` | Strongly taken |

The predictor updates its state based on the actual branch outcome.

### State Transition Idea

- If the branch is taken, the state moves toward **strongly taken**
- If the branch is not taken, the state moves toward **strongly not taken**
- Weak states allow adaptation when branch behavior changes

## Implementation Details

### 1. Changes in `bpred.h`

Added:

- New predictor enum value: `BPredNew2bit`
- New predictor configuration structure
- Function prototypes for:
  - predictor creation
  - predictor lookup
  - predictor update
- State definitions for the 2-bit predictor

### 2. Changes in `bpred.c`

Implemented:

- `bpred_dir_create_new2bit()`
- `bpred_dir_lookup_new2bit()`
- `bpred_dir_update_new2bit()`
- Configuration handling for the new predictor
- Statistics tracking for new predictor lookups and outcomes

### 3. Changes in `sim-outorder.c`

Modified:

- Predictor option parsing
- Command-line support for selecting `new2bit`
- Simulator integration so the new predictor could be used during fetch and branch prediction
- Statistics collection for simulation output

## Build and Run

### Clean and Build

```bash
make clean
make
```

### Example Simulation Command

```bash
./sim-outorder -bpred new2bit -fastfwd 100000000 -max:inst 500000000 sjeng reduced.txt
```

The simulator was also run using existing predictors for comparison.

## Evaluation Metrics

The following metrics were collected and analyzed:

- CPI
- IPC
- Execution time
- Number of branch hits
- Number of branch misses
- Prediction accuracy
- Total instructions committed
- Total branches executed

## Results Summary

| Predictor | CPI | IPC | Execution Time | Branch Misses | Branch Hits | Accuracy |
|---|---:|---:|---:|---:|---:|---:|
| `new_2bit` | 0.8246 | 1.2128 | 572 | 20,595,011 | 37,578,116 | 64.61% |
| Existing SimpleScalar predictors | 1.0734 | 0.9316 | 371 | 7,070,361 | 51,102,766 | 87.85% |

## Key Observation

The custom `new_2bit` predictor achieved lower CPI and higher IPC in the reported simulation, but it produced lower prediction accuracy and higher execution time compared to the existing SimpleScalar predictor configuration.

This showed that branch predictor performance must be evaluated using multiple metrics, not only CPI or IPC. Accuracy, execution time, and branch-miss behavior are also critical for understanding real architectural impact.

## What I Learned

This project strengthened my understanding of:

- Branch prediction in modern processors
- 2-bit saturating counter predictors
- Control-flow prediction
- Processor simulation
- CPI and IPC trade-offs
- Simulator source-code modification
- Performance-counter analysis
- Architectural debugging in C
- How branch prediction affects pipeline performance

## Skills Demonstrated

- C programming
- Computer architecture
- Branch prediction
- Processor simulation
- SimpleScalar
- Instruction-level simulation
- Control-flow analysis
- Performance analysis
- CPI / IPC evaluation
- Benchmark-driven architecture testing
- Source-code modification in large C codebases

## Resume-Relevant Summary

Implemented a custom **2-bit branch predictor** in SimpleScalar by modifying `bpred.h`, `bpred.c`, and `sim-outorder.c` to support predictor creation, lookup, update, configuration, command-line selection, and statistics tracking. Evaluated predictor behavior using PISA `sim-outorder` simulations and analyzed CPI, IPC, execution time, branch hits, branch misses, and prediction accuracy.

## Future Improvements

- Tune predictor table size and indexing function
- Compare against additional benchmark programs
- Add global-history based prediction
- Add local-history prediction
- Add hybrid/tournament prediction
- Automate benchmark execution using shell scripts
- Generate plots for CPI, IPC, accuracy, and branch miss rate
- Add regression tests for predictor state transitions
