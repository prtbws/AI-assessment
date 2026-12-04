# Helicopter Relief Routing Solver

C++ solver and solution validator for the disaster-relief helicopter routing assignment.

## Files
- `main.cpp` — Solver supporting Local Search (Simulated Annealing), Branch & Bound, A*, and an `auto` mode.
- `validator.cpp` — Verifies constraints (capacities, distances, demand caps) and computes the final score.
- `input.txt` / `output.txt` — Sample problem instance and output.
- `writeup.txt` — Short summary of the formulation, algorithms, and test results.

## Build
```bash
g++ -O2 -std=c++17 main.cpp -o main
g++ -O2 -std=c++17 validator.cpp -o validator
```

## Usage
Run the solver:
```bash
.\main.exe <input_file> <output_file> [mode]
```
Available modes:
- `auto` *(default)* — Runs A* (on small instances with `V <= 6` and `H <= 4`), Branch & Bound, and Local Search within the input time limit.
- `local` — Simulated Annealing over trip and packet-mix neighborhoods.
- `bnb` — Depth-first Branch & Bound with an admissible upper bound.
- `astar` — Best-first A* search (open set capped at 25,000 nodes).

Validate an output:
```bash
.\validator.exe <input_file> <output_file>
```

## Example

```bash
(base) PS C:\IIITDMK\Sem 3\AI\AI Assignment> g++ -O2 -std=c++17 -o main main.cpp
>> g++ -O2 -std=c++17 -o validator validator.cpp
>> 
(base) PS C:\IIITDMK\Sem 3\AI\AI Assignment> .\main.exe input.txt output.txt    
(base) PS C:\IIITDMK\Sem 3\AI\AI Assignment> .\validator.exe input.txt output.txt   
```
