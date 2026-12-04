# Helicopter Relief Routing Solver

C++ solver and solution validator for the disaster-relief helicopter routing assignment.

## Files
- `main.cpp` — Solver supporting Local Search (Simulated Annealing), Branch & Bound, A*, and an `auto` mode.
- `validator.cpp` — Verifies constraints (capacities, distances, demand caps) and computes the final score.
- `input.txt` / `output.txt` — Sample problem instance and output.
- `writeup.txt` — Short summary of the formulation, algorithms, and test results.

## Build
```bash
python --version
```

## Usage
Run the solver:
```bash
python main.py <input_file> <output_file> [mode]
```
Available modes:
- `auto` *(default)* — Runs A* (on small instances with `V <= 6` and `H <= 4`), Branch & Bound, and Local Search within the input time limit.
- `local` — Simulated Annealing over trip and packet-mix neighborhoods.
- `bnb` — Depth-first Branch & Bound with an admissible upper bound.
- `astar` — Best-first A* search (open set capped at 25,000 nodes).

Validate an output:
```bash
python validator.py <input_file> <output_file>
```

## Try

```bash
python main.py input.txt output.txt    
```

```bash
python validator.py input.txt output.txt   
```
