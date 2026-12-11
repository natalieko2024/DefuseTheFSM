# Verilator Simulation Guide

This simulation environment tests `top` without Lattice Radiant libraries and without modifying any RTL files.

## Prerequisites
* **Verilator** (5.0+ recommended)
* **C++17 compiler** (`g++` or `clang++`) and `make`
* **Surfer** (optional, for viewing `waveform.fst`)

# Other Stuff

**TEMPORARY INSTALLS:**
```bash
nix-shell -p verilator zlib
```

**Build & Run:**
```
./run_sim.sh
```

If it will not run, make it executable by running
```
chmod +x run_sim.sh
```
