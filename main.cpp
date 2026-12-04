// Author: PRTBWS

#include <bits/stdc++.h>
using namespace std;

constexpr double EPS = 1e-7;
constexpr double SAFE_MARGIN = 1e-6;

// --- Data Structures ---

struct Point {
    double x, y;
};

struct Village {
    int id;
    Point position;
    long long people;
};

struct Helicopter {
    int id;
    int homeCity;
    double weightCapacity;
    double distanceCapacity;
    double fixedCost;
    double costPerDistance;
};

struct Problem {
    double timeLimit;
    double maxDistance;
    double weight[3];
    double value[3];

    int cityCount;
    vector<Point> cities;

    int villageCount;
    vector<Village> villages;

    int helicopterCount;
    vector<Helicopter> helicopters;
};

struct Drop {
    int villageId;
    long long quantity[3];
};

struct Trip {
    long long pickup[3];
    vector<Drop> stops;
};

struct Solution {
    vector<vector<Trip>> helicopterTrips;
    double objective = -1e18;
    bool valid = false;
};

struct CandidateAction {
    int helicopterId;
    Trip trip;
    double distance;
    double gain;
};

struct AStarNode {
    double currentValue;
    double estimatedValue;

    vector<long long> remainingMeals;
    vector<long long> remainingOther;
    vector<double> remainingDistance;
    vector<vector<Trip>> helicopterTrips;

    bool operator<(const AStarNode& other) const {
        return estimatedValue < other.estimatedValue;
    }
};

// --- Geometry, Evaluation & Output Helpers ---

double distanceBetween(const Point& a, const Point& b) {
    return hypot(a.x - b.x, a.y - b.y);
}

void updatePickup(Trip& trip) {
    trip.pickup[0] = 0;
    trip.pickup[1] = 0;
    trip.pickup[2] = 0;
    for (const auto& stop : trip.stops) {
        for (int type = 0; type < 3; type++) {
            trip.pickup[type] += stop.quantity[type];
        }
    }
}

double calculateTripDistance(const Problem& problem, int helicopterId, const Trip& trip) {
    if (trip.stops.empty()) return 0.0;

    const Point& home = problem.cities[problem.helicopters[helicopterId].homeCity];
    double totalDistance = distanceBetween(home, problem.villages[trip.stops[0].villageId].position);

    for (size_t i = 1; i < trip.stops.size(); i++) {
        totalDistance += distanceBetween(
            problem.villages[trip.stops[i - 1].villageId].position,
            problem.villages[trip.stops[i].villageId].position
        );
    }

    totalDistance += distanceBetween(problem.villages[trip.stops.back().villageId].position, home);
    return totalDistance;
}

double calculateTripWeight(const Problem& problem, const Trip& trip) {
    return trip.pickup[0] * problem.weight[0]
         + trip.pickup[1] * problem.weight[1]
         + trip.pickup[2] * problem.weight[2];
}

double evaluateSolution(const Problem& problem, Solution& solution) {
    solution.valid = false;
    if ((int)solution.helicopterTrips.size() != problem.helicopterCount + 1) {
        return -1e18;
    }

    vector<long long> deliveredDry(problem.villageCount + 1, 0);
    vector<long long> deliveredWet(problem.villageCount + 1, 0);
    vector<long long> deliveredOther(problem.villageCount + 1, 0);
    double totalCost = 0.0;

    for (int h = 1; h <= problem.helicopterCount; h++) {
        const auto& helicopter = problem.helicopters[h];
        double helicopterDistance = 0.0;

        for (const auto& trip : solution.helicopterTrips[h]) {
            if (trip.stops.empty()) return -1e18;

            long long tripQuantity[3] = {0, 0, 0};
            for (const auto& stop : trip.stops) {
                if (stop.villageId < 1 || stop.villageId > problem.villageCount) {
                    return -1e18;
                }
                for (int type = 0; type < 3; type++) {
                    if (stop.quantity[type] < 0) return -1e18;
                    tripQuantity[type] += stop.quantity[type];
                }
                deliveredDry[stop.villageId] += stop.quantity[0];
                deliveredWet[stop.villageId] += stop.quantity[1];
                deliveredOther[stop.villageId] += stop.quantity[2];
            }

            for (int type = 0; type < 3; type++) {
                if (trip.pickup[type] < tripQuantity[type]) return -1e18;
            }

            double tripWeight = calculateTripWeight(problem, trip);
            if (tripWeight > helicopter.weightCapacity + EPS) return -1e18;

            double tripDistance = calculateTripDistance(problem, h, trip);
            if (tripDistance > helicopter.distanceCapacity + EPS) return -1e18;

            helicopterDistance += tripDistance;
            totalCost += helicopter.fixedCost + helicopter.costPerDistance * tripDistance;
        }

        if (helicopterDistance > problem.maxDistance + EPS) return -1e18;
    }

    double totalValue = 0.0;
    for (int village = 1; village <= problem.villageCount; village++) {
        long long people = problem.villages[village].people;
        long long mealLimit = 9LL * people;
        long long creditedWet = min(deliveredWet[village], mealLimit);
        long long remainingMeals = mealLimit - creditedWet;
        long long creditedDry = min(deliveredDry[village], remainingMeals);
        long long creditedOther = min(deliveredOther[village], people);

        totalValue += creditedWet * problem.value[1]
                    + creditedDry * problem.value[0]
                    + creditedOther * problem.value[2];
    }

    solution.valid = true;
    solution.objective = totalValue - totalCost;
    return solution.objective;
}

void saveSolution(const string& filename, const Problem& problem, const Solution& solution) {
    ofstream output(filename);
    if (!output) return;

    for (int h = 1; h <= problem.helicopterCount; h++) {
        const auto& trips = solution.helicopterTrips[h];
        output << h << " " << trips.size() << "\n";

        for (const auto& trip : trips) {
            output << trip.pickup[0] << " " << trip.pickup[1] << " "
                   << trip.pickup[2] << " " << trip.stops.size();
            for (const auto& stop : trip.stops) {
                output << " " << stop.villageId << " " << stop.quantity[0]
                       << " " << stop.quantity[1] << " " << stop.quantity[2];
            }
            output << "\n";
        }
        output << "-1\n";
    }
    output.flush();
}

// --- Packing & Greedy Construction ---

tuple<long long, long long, long long, double> findBestLoad(
    const Problem& problem,
    double availableWeight,
    long long remainingMeals,
    long long remainingOther
) {
    if (availableWeight <= 0.0 || (remainingMeals <= 0 && remainingOther <= 0)) {
        return make_tuple(0LL, 0LL, 0LL, 0.0);
    }

    struct Food {
        int type;
        double valuePerWeight;
        double weight;
        double value;
    };

    vector<Food> foods = {
        {0, problem.value[0] / problem.weight[0], problem.weight[0], problem.value[0]},
        {1, problem.value[1] / problem.weight[1], problem.weight[1], problem.value[1]},
        {2, problem.value[2] / problem.weight[2], problem.weight[2], problem.value[2]}
    };

    sort(foods.begin(), foods.end(), [](const Food& a, const Food& b) {
        return a.valuePerWeight > b.valuePerWeight;
    });

    long long quantity[3] = {0, 0, 0};
    double remainingWeight = max(0.0, availableWeight - SAFE_MARGIN);

    for (const auto& food : foods) {
        long long demand = (food.type == 2) ? remainingOther : remainingMeals;
        if (demand <= 0) continue;

        long long canTake = (long long)floor((remainingWeight + 1e-11) / food.weight);
        long long amount = min(demand, max(0LL, canTake));

        quantity[food.type] = amount;
        remainingWeight -= amount * food.weight;

        if (food.type == 2) {
            remainingOther -= amount;
        } else {
            remainingMeals -= amount;
        }
    }

    // Upgrade dry food to wet food when spare weight allows and wet is more valuable
    if (problem.value[1] > problem.value[0] && problem.weight[1] > problem.weight[0] && quantity[0] > 0) {
        double extraWeight = problem.weight[1] - problem.weight[0];
        long long upgrades = min(quantity[0], (long long)floor((remainingWeight + 1e-11) / extraWeight));
        if (upgrades > 0) {
            quantity[0] -= upgrades;
            quantity[1] += upgrades;
            remainingWeight -= upgrades * extraWeight;
        }
    }

    double totalValue = quantity[0] * problem.value[0]
                      + quantity[1] * problem.value[1]
                      + quantity[2] * problem.value[2];

    return make_tuple(quantity[0], quantity[1], quantity[2], totalValue);
}

Solution buildGreedySolution(const Problem& problem) {
    Solution solution;
    solution.helicopterTrips.resize(problem.helicopterCount + 1);

    vector<long long> remainingMeals(problem.villageCount + 1);
    vector<long long> remainingOther(problem.villageCount + 1);
    for (int v = 1; v <= problem.villageCount; v++) {
        remainingMeals[v] = 9LL * problem.villages[v].people;
        remainingOther[v] = problem.villages[v].people;
    }

    vector<double> remainingDistance(problem.helicopterCount + 1, problem.maxDistance - SAFE_MARGIN);
    double minPacketWeight = min({problem.weight[0], problem.weight[1], problem.weight[2]});

    while (true) {
        double bestGain = 1e-6;
        int bestHelicopter = -1;
        Trip bestTrip;
        double bestDistance = 0.0;

        for (int h = 1; h <= problem.helicopterCount; h++) {
            const auto& helicopter = problem.helicopters[h];
            const Point& home = problem.cities[helicopter.homeCity];

            for (int firstVillage = 1; firstVillage <= problem.villageCount; firstVillage++) {
                if (remainingMeals[firstVillage] == 0 && remainingOther[firstVillage] == 0) {
                    continue;
                }

                double firstDistance = 2.0 * distanceBetween(home, problem.villages[firstVillage].position);
                if (firstDistance > helicopter.distanceCapacity - SAFE_MARGIN ||
                    firstDistance > remainingDistance[h]) {
                    continue;
                }

                long long dry, wet, other;
                double firstValue;
                tie(dry, wet, other, firstValue) = findBestLoad(
                    problem, helicopter.weightCapacity,
                    remainingMeals[firstVillage], remainingOther[firstVillage]
                );

                double firstCost = helicopter.fixedCost + helicopter.costPerDistance * firstDistance;
                double firstGain = firstValue - firstCost;

                if (firstGain > bestGain) {
                    bestGain = firstGain;
                    bestHelicopter = h;
                    bestDistance = firstDistance;
                    bestTrip.stops.clear();
                    bestTrip.stops.push_back({firstVillage, {dry, wet, other}});
                    updatePickup(bestTrip);
                }

                double usedWeight = dry * problem.weight[0]
                                  + wet * problem.weight[1]
                                  + other * problem.weight[2];
                double freeWeight = helicopter.weightCapacity - usedWeight;

                if (freeWeight > minPacketWeight) {
                    for (int secondVillage = 1; secondVillage <= problem.villageCount; secondVillage++) {
                        if (secondVillage == firstVillage ||
                            (remainingMeals[secondVillage] == 0 && remainingOther[secondVillage] == 0)) {
                            continue;
                        }

                        double combinedDistance =
                            distanceBetween(home, problem.villages[firstVillage].position) +
                            distanceBetween(problem.villages[firstVillage].position,
                                            problem.villages[secondVillage].position) +
                            distanceBetween(problem.villages[secondVillage].position, home);

                        if (combinedDistance > helicopter.distanceCapacity - SAFE_MARGIN ||
                            combinedDistance > remainingDistance[h]) {
                            continue;
                        }

                        long long dry2, wet2, other2;
                        double secondValue;
                        tie(dry2, wet2, other2, secondValue) = findBestLoad(
                            problem, freeWeight,
                            remainingMeals[secondVillage], remainingOther[secondVillage]
                        );

                        double combinedCost = helicopter.fixedCost + helicopter.costPerDistance * combinedDistance;
                        double combinedGain = firstValue + secondValue - combinedCost;

                        if (combinedGain > bestGain) {
                            bestGain = combinedGain;
                            bestHelicopter = h;
                            bestDistance = combinedDistance;
                            bestTrip.stops.clear();
                            bestTrip.stops.push_back({firstVillage, {dry, wet, other}});
                            bestTrip.stops.push_back({secondVillage, {dry2, wet2, other2}});
                            updatePickup(bestTrip);
                        }
                    }
                }
            }
        }

        if (bestHelicopter == -1) break;

        solution.helicopterTrips[bestHelicopter].push_back(bestTrip);
        remainingDistance[bestHelicopter] -= bestDistance;

        for (const auto& stop : bestTrip.stops) {
            remainingMeals[stop.villageId] -= stop.quantity[0] + stop.quantity[1];
            remainingOther[stop.villageId] -= stop.quantity[2];
        }
    }

    evaluateSolution(problem, solution);
    return solution;
}

// --- Strategy 1: Local Search (Simulated Annealing) ---

Solution runLocalSearch(
    const Problem& problem,
    chrono::steady_clock::time_point deadline,
    const string& outputFile,
    Solution* globalBest = nullptr
) {
    mt19937_64 randomGenerator(42);

    Solution current = buildGreedySolution(problem);
    Solution best = current;

    if (globalBest == nullptr || best.objective > globalBest->objective) {
        if (globalBest) *globalBest = best;
        saveSolution(outputFile, problem, best);
    }

    if (problem.villageCount == 0 || problem.helicopterCount == 0) {
        return best;
    }

    auto startTime = chrono::steady_clock::now();
    double totalMilliseconds = chrono::duration<double, milli>(deadline - startTime).count();
    if (totalMilliseconds <= 5.0) return best;

    uniform_real_distribution<double> random01(0.0, 1.0);
    int iteration = 0;

    while (true) {
        if ((iteration & 63) == 0 && chrono::steady_clock::now() >= deadline) {
            break;
        }
        iteration++;

        auto currentTime = chrono::steady_clock::now();
        double elapsedMilliseconds = chrono::duration<double, milli>(currentTime - startTime).count();
        double progress = min(1.0, max(0.0, elapsedMilliseconds / totalMilliseconds));
        double temperature = 50.0 * pow(0.001, progress) + 0.05;

        Solution candidate = current;
        int moveType = randomGenerator() % 6;

        vector<long long> deliveredDry(problem.villageCount + 1, 0);
        vector<long long> deliveredWet(problem.villageCount + 1, 0);
        vector<long long> deliveredOther(problem.villageCount + 1, 0);

        for (int h = 1; h <= problem.helicopterCount; h++) {
            for (const auto& trip : candidate.helicopterTrips[h]) {
                for (const auto& stop : trip.stops) {
                    deliveredDry[stop.villageId] += stop.quantity[0];
                    deliveredWet[stop.villageId] += stop.quantity[1];
                    deliveredOther[stop.villageId] += stop.quantity[2];
                }
            }
        }

        if (moveType == 0) {
            // Add a new single-village trip
            int helicopterId = 1 + (randomGenerator() % problem.helicopterCount);
            int villageId = 1 + (randomGenerator() % problem.villageCount);

            long long remainingMeals = max(0LL, 9LL * problem.villages[villageId].people
                                           - (deliveredDry[villageId] + deliveredWet[villageId]));
            long long remainingOther = max(0LL, problem.villages[villageId].people - deliveredOther[villageId]);

            if (remainingMeals > 0 || remainingOther > 0) {
                long long dry, wet, other;
                double value;
                tie(dry, wet, other, value) = findBestLoad(
                    problem, problem.helicopters[helicopterId].weightCapacity,
                    remainingMeals, remainingOther
                );
                if (dry + wet + other > 0) {
                    Trip trip;
                    trip.stops.push_back({villageId, {dry, wet, other}});
                    updatePickup(trip);
                    candidate.helicopterTrips[helicopterId].push_back(trip);
                }
            }
        } else if (moveType == 1) {
            // Remove an existing trip
            int helicopterId = 1 + (randomGenerator() % problem.helicopterCount);
            if (!candidate.helicopterTrips[helicopterId].empty()) {
                int tripIndex = randomGenerator() % candidate.helicopterTrips[helicopterId].size();
                candidate.helicopterTrips[helicopterId].erase(
                    candidate.helicopterTrips[helicopterId].begin() + tripIndex
                );
            }
        } else if (moveType == 2) {
            // 2-opt segment reversal on a multi-stop trip
            int helicopterId = 1 + (randomGenerator() % problem.helicopterCount);
            if (!candidate.helicopterTrips[helicopterId].empty()) {
                int tripIndex = randomGenerator() % candidate.helicopterTrips[helicopterId].size();
                auto& stops = candidate.helicopterTrips[helicopterId][tripIndex].stops;
                if (stops.size() >= 2) {
                    int left = randomGenerator() % stops.size();
                    int right = randomGenerator() % stops.size();
                    if (left > right) swap(left, right);
                    if (left < right) {
                        reverse(stops.begin() + left, stops.begin() + right + 1);
                    }
                }
            }
        } else if (moveType == 3) {
            // Adjust dry vs wet packet mix at a stop
            int helicopterId = 1 + (randomGenerator() % problem.helicopterCount);
            if (!candidate.helicopterTrips[helicopterId].empty()) {
                int tripIndex = randomGenerator() % candidate.helicopterTrips[helicopterId].size();
                auto& trip = candidate.helicopterTrips[helicopterId][tripIndex];
                int stopIndex = randomGenerator() % trip.stops.size();
                auto& stop = trip.stops[stopIndex];

                if (randomGenerator() % 2 == 0 && stop.quantity[0] > 0) {
                    long long maxUpgrade = min(stop.quantity[0], max(1LL, stop.quantity[0] / 4));
                    long long amount = 1 + (randomGenerator() % maxUpgrade);
                    stop.quantity[0] -= amount;
                    stop.quantity[1] += amount;
                } else if (stop.quantity[1] > 0) {
                    long long maxDowngrade = min(stop.quantity[1], max(1LL, stop.quantity[1] / 4));
                    long long amount = 1 + (randomGenerator() % maxDowngrade);
                    stop.quantity[1] -= amount;
                    stop.quantity[0] += amount;
                    updatePickup(trip);

                    double freeWeight = problem.helicopters[helicopterId].weightCapacity
                                      - calculateTripWeight(problem, trip);
                    int villageId = stop.villageId;
                    long long remainingMeals = max(0LL, 9LL * problem.villages[villageId].people
                                                   - (deliveredDry[villageId] + deliveredWet[villageId]));
                    long long remainingOther = max(0LL, problem.villages[villageId].people - deliveredOther[villageId]);

                    long long extraDry, extraWet, extraOther;
                    double extraValue;
                    tie(extraDry, extraWet, extraOther, extraValue) = findBestLoad(
                        problem, freeWeight, remainingMeals, remainingOther
                    );
                    stop.quantity[0] += extraDry;
                    stop.quantity[1] += extraWet;
                    stop.quantity[2] += extraOther;
                }
                updatePickup(trip);
            }
        } else if (moveType == 4) {
            // Merge two trips of the same helicopter
            int helicopterId = 1 + (randomGenerator() % problem.helicopterCount);
            if (candidate.helicopterTrips[helicopterId].size() >= 2) {
                int first = randomGenerator() % candidate.helicopterTrips[helicopterId].size();
                int second = randomGenerator() % candidate.helicopterTrips[helicopterId].size();
                if (first != second) {
                    if (first > second) swap(first, second);
                    Trip merged = candidate.helicopterTrips[helicopterId][first];
                    for (const auto& stop : candidate.helicopterTrips[helicopterId][second].stops) {
                        merged.stops.push_back(stop);
                    }
                    updatePickup(merged);
                    candidate.helicopterTrips[helicopterId][first] = merged;
                    candidate.helicopterTrips[helicopterId].erase(
                        candidate.helicopterTrips[helicopterId].begin() + second
                    );
                }
            }
        } else {
            // Move a trip to another helicopter
            if (problem.helicopterCount >= 2) {
                int firstHelicopter = 1 + (randomGenerator() % problem.helicopterCount);
                int secondHelicopter = 1 + (randomGenerator() % problem.helicopterCount);
                if (firstHelicopter != secondHelicopter && !candidate.helicopterTrips[firstHelicopter].empty()) {
                    int tripIndex = randomGenerator() % candidate.helicopterTrips[firstHelicopter].size();
                    Trip trip = candidate.helicopterTrips[firstHelicopter][tripIndex];
                    candidate.helicopterTrips[firstHelicopter].erase(
                        candidate.helicopterTrips[firstHelicopter].begin() + tripIndex
                    );
                    candidate.helicopterTrips[secondHelicopter].push_back(trip);
                }
            }
        }

        double newObjective = evaluateSolution(problem, candidate);
        if (candidate.valid) {
            double change = newObjective - current.objective;
            if (change >= 0.0 || random01(randomGenerator) < exp(change / temperature)) {
                current = move(candidate);
                if (current.objective > best.objective + 1e-9) {
                    best = current;
                    if (globalBest == nullptr || best.objective > globalBest->objective) {
                        if (globalBest) *globalBest = best;
                        saveSolution(outputFile, problem, best);
                    }
                }
            }
        }
    }

    return best;
}

// --- Shared Heuristic Bound Helper ---

double computeUpperBound(
    const Problem& problem,
    double maxValuePerKg,
    const vector<long long>& remainingMeals,
    const vector<long long>& remainingOther,
    const vector<double>& remainingDistance
) {
    double remainingValue = 0.0;
    for (int v = 1; v <= problem.villageCount; v++) {
        remainingValue += remainingMeals[v] * max(problem.value[0], problem.value[1]);
        remainingValue += remainingOther[v] * problem.value[2];
    }

    double futureCapacityValue = 0.0;
    for (int h = 1; h <= problem.helicopterCount; h++) {
        const auto& helicopter = problem.helicopters[h];
        double shortestRoundTrip = 1e18;

        for (int v = 1; v <= problem.villageCount; v++) {
            double d = 2.0 * distanceBetween(problem.cities[helicopter.homeCity], problem.villages[v].position);
            shortestRoundTrip = min(shortestRoundTrip, d);
        }

        if (shortestRoundTrip > helicopter.distanceCapacity) continue;

        if (shortestRoundTrip <= 1e-9) {
            futureCapacityValue += remainingValue;
            continue;
        }

        int possibleTrips = (int)floor((remainingDistance[h] + EPS) / shortestRoundTrip);
        double minimumTripCost = helicopter.fixedCost + helicopter.costPerDistance * shortestRoundTrip;
        double maximumTripGain = helicopter.weightCapacity * maxValuePerKg - minimumTripCost;

        if (maximumTripGain > 0.0 && possibleTrips > 0) {
            futureCapacityValue += possibleTrips * maximumTripGain;
        }
    }

    return min(remainingValue, futureCapacityValue);
}

// --- Strategy 2: Depth-First Branch and Bound ---

void branchAndBoundDfs(
    const Problem& problem,
    chrono::steady_clock::time_point deadline,
    const string& outputFile,
    double maxValuePerKg,
    double currentValue,
    long long& nodesVisited,
    vector<long long>& remainingMeals,
    vector<long long>& remainingOther,
    vector<double>& remainingDistance,
    Solution& current,
    Solution& best,
    Solution* globalBest
) {
    if ((++nodesVisited & 255) == 0 && chrono::steady_clock::now() >= deadline) {
        return;
    }

    if (currentValue > best.objective + 1e-9) {
        Solution checked = current;
        evaluateSolution(problem, checked);
        if (checked.valid && checked.objective > best.objective + 1e-9) {
            best = checked;
            if (globalBest == nullptr || best.objective > globalBest->objective) {
                if (globalBest) *globalBest = best;
                saveSolution(outputFile, problem, best);
            }
        }
    }

    double upperBound = currentValue + computeUpperBound(
        problem, maxValuePerKg, remainingMeals, remainingOther, remainingDistance
    );
    if (upperBound <= best.objective + 1e-7) return;

    vector<CandidateAction> actions;
    for (int h = 1; h <= problem.helicopterCount; h++) {
        const auto& helicopter = problem.helicopters[h];
        const Point& home = problem.cities[helicopter.homeCity];

        for (int village = 1; village <= problem.villageCount; village++) {
            if (remainingMeals[village] == 0 && remainingOther[village] == 0) continue;

            double tripDistance = 2.0 * distanceBetween(home, problem.villages[village].position);
            if (tripDistance > helicopter.distanceCapacity - SAFE_MARGIN ||
                tripDistance > remainingDistance[h]) {
                continue;
            }

            long long dry, wet, other;
            double value;
            tie(dry, wet, other, value) = findBestLoad(
                problem, helicopter.weightCapacity,
                remainingMeals[village], remainingOther[village]
            );

            double gain = value - (helicopter.fixedCost + helicopter.costPerDistance * tripDistance);
            if (gain > 0.0) {
                Trip trip;
                trip.stops.push_back({village, {dry, wet, other}});
                updatePickup(trip);
                actions.push_back({h, trip, tripDistance, gain});
            }
        }
    }

    sort(actions.begin(), actions.end(), [](const CandidateAction& a, const CandidateAction& b) {
        return a.gain > b.gain;
    });

    size_t branchLimit = (problem.villageCount * problem.helicopterCount <= 12)
                             ? actions.size()
                             : min<size_t>(actions.size(), 8);

    for (size_t i = 0; i < branchLimit; i++) {
        if (chrono::steady_clock::now() >= deadline) return;

        const auto& action = actions[i];
        int villageId = action.trip.stops[0].villageId;
        long long mealsUsed = action.trip.pickup[0] + action.trip.pickup[1];
        long long otherUsed = action.trip.pickup[2];

        current.helicopterTrips[action.helicopterId].push_back(action.trip);
        remainingDistance[action.helicopterId] -= action.distance;
        remainingMeals[villageId] -= mealsUsed;
        remainingOther[villageId] -= otherUsed;

        branchAndBoundDfs(
            problem, deadline, outputFile, maxValuePerKg,
            currentValue + action.gain, nodesVisited,
            remainingMeals, remainingOther, remainingDistance,
            current, best, globalBest
        );

        remainingOther[villageId] += otherUsed;
        remainingMeals[villageId] += mealsUsed;
        remainingDistance[action.helicopterId] += action.distance;
        current.helicopterTrips[action.helicopterId].pop_back();
    }
}

Solution runBranchAndBound(
    const Problem& problem,
    chrono::steady_clock::time_point deadline,
    const string& outputFile,
    Solution* globalBest = nullptr
) {
    Solution best;
    best.helicopterTrips.resize(problem.helicopterCount + 1);
    evaluateSolution(problem, best);

    if (globalBest && globalBest->valid && globalBest->objective > best.objective) {
        best = *globalBest;
    } else {
        if (globalBest) *globalBest = best;
        saveSolution(outputFile, problem, best);
    }

    double maxValuePerKg = max({
        problem.value[0] / problem.weight[0],
        problem.value[1] / problem.weight[1],
        problem.value[2] / problem.weight[2]
    });

    vector<long long> remainingMeals(problem.villageCount + 1);
    vector<long long> remainingOther(problem.villageCount + 1);
    for (int v = 1; v <= problem.villageCount; v++) {
        remainingMeals[v] = 9LL * problem.villages[v].people;
        remainingOther[v] = problem.villages[v].people;
    }

    vector<double> remainingDistance(problem.helicopterCount + 1, problem.maxDistance - SAFE_MARGIN);
    Solution current;
    current.helicopterTrips.resize(problem.helicopterCount + 1);

    long long nodesVisited = 0;
    branchAndBoundDfs(
        problem, deadline, outputFile, maxValuePerKg, 0.0, nodesVisited,
        remainingMeals, remainingOther, remainingDistance,
        current, best, globalBest
    );

    return best;
}

// --- Strategy 3: Heuristic Search (A*) ---

Solution runAStar(
    const Problem& problem,
    chrono::steady_clock::time_point deadline,
    const string& outputFile,
    Solution* globalBest = nullptr
) {
    Solution best;
    best.helicopterTrips.resize(problem.helicopterCount + 1);
    evaluateSolution(problem, best);

    if (globalBest && globalBest->valid && globalBest->objective > best.objective) {
        best = *globalBest;
    } else {
        if (globalBest) *globalBest = best;
        saveSolution(outputFile, problem, best);
    }

    double maxValuePerKg = max({
        problem.value[0] / problem.weight[0],
        problem.value[1] / problem.weight[1],
        problem.value[2] / problem.weight[2]
    });

    AStarNode start;
    start.currentValue = 0.0;
    start.remainingMeals.resize(problem.villageCount + 1);
    start.remainingOther.resize(problem.villageCount + 1);
    for (int v = 1; v <= problem.villageCount; v++) {
        start.remainingMeals[v] = 9LL * problem.villages[v].people;
        start.remainingOther[v] = problem.villages[v].people;
    }
    start.remainingDistance.assign(problem.helicopterCount + 1, problem.maxDistance - SAFE_MARGIN);
    start.helicopterTrips.resize(problem.helicopterCount + 1);
    start.estimatedValue = start.currentValue + computeUpperBound(
        problem, maxValuePerKg, start.remainingMeals, start.remainingOther, start.remainingDistance
    );

    priority_queue<AStarNode> openSet;
    openSet.push(move(start));

    unordered_set<string> visited;
    int expansions = 0;

    while (!openSet.empty()) {
        if ((++expansions & 63) == 0 && chrono::steady_clock::now() >= deadline) {
            break;
        }
        if (openSet.size() > 25000) break;

        AStarNode current = openSet.top();
        openSet.pop();

        if (current.estimatedValue <= best.objective + 1e-7) break;

        if (current.currentValue > best.objective + 1e-9) {
            Solution candidate;
            candidate.helicopterTrips = current.helicopterTrips;
            evaluateSolution(problem, candidate);
            if (candidate.valid && candidate.objective > best.objective + 1e-9) {
                best = candidate;
                if (globalBest == nullptr || best.objective > globalBest->objective) {
                    if (globalBest) *globalBest = best;
                    saveSolution(outputFile, problem, best);
                }
            }
        }

        string stateKey;
        for (int v = 1; v <= problem.villageCount; v++) {
            stateKey += to_string(current.remainingMeals[v]) + "," + to_string(current.remainingOther[v]) + ";";
        }
        for (int h = 1; h <= problem.helicopterCount; h++) {
            stateKey += to_string((long long)(current.remainingDistance[h] * 100)) + ";";
        }
        if (visited.count(stateKey)) continue;
        visited.insert(stateKey);

        for (int h = 1; h <= problem.helicopterCount; h++) {
            const auto& helicopter = problem.helicopters[h];
            const Point& home = problem.cities[helicopter.homeCity];

            for (int village = 1; village <= problem.villageCount; village++) {
                if (current.remainingMeals[village] == 0 && current.remainingOther[village] == 0) {
                    continue;
                }

                double tripDistance = 2.0 * distanceBetween(home, problem.villages[village].position);
                if (tripDistance > helicopter.distanceCapacity - SAFE_MARGIN ||
                    tripDistance > current.remainingDistance[h]) {
                    continue;
                }

                long long dry, wet, other;
                double value;
                tie(dry, wet, other, value) = findBestLoad(
                    problem, helicopter.weightCapacity,
                    current.remainingMeals[village], current.remainingOther[village]
                );

                double gain = value - (helicopter.fixedCost + helicopter.costPerDistance * tripDistance);
                if (gain <= 0.0) continue;

                AStarNode next = current;
                Trip trip;
                trip.stops.push_back({village, {dry, wet, other}});
                updatePickup(trip);

                next.helicopterTrips[h].push_back(trip);
                next.remainingDistance[h] -= tripDistance;
                next.remainingMeals[village] -= dry + wet;
                next.remainingOther[village] -= other;
                next.currentValue += gain;
                next.estimatedValue = next.currentValue + computeUpperBound(
                    problem, maxValuePerKg, next.remainingMeals, next.remainingOther, next.remainingDistance
                );

                if (next.estimatedValue > best.objective + 1e-7) {
                    openSet.push(move(next));
                }
            }
        }
    }

    return best;
}

// --- Entry Point ---

int main(int argc, char* argv[]) {
    if (argc < 3) {
        cerr << "Usage: " << argv[0] << " <input_file> <output_file> [mode: auto|local|bnb|astar]\n";
        return 1;
    }

    string inputFile = argv[1];
    string outputFile = argv[2];
    string mode = (argc >= 4) ? argv[3] : "auto";

    ifstream input(inputFile);
    if (!input) {
        cerr << "Error: Cannot open input file " << inputFile << "\n";
        return 1;
    }

    Problem problem;
    if (!(input >> problem.timeLimit >> problem.maxDistance)) {
        cerr << "Error: Invalid header in input file.\n";
        return 1;
    }

    input >> problem.weight[0] >> problem.value[0]
          >> problem.weight[1] >> problem.value[1]
          >> problem.weight[2] >> problem.value[2];

    input >> problem.cityCount;
    problem.cities.resize(problem.cityCount + 1);
    for (int i = 1; i <= problem.cityCount; i++) {
        input >> problem.cities[i].x >> problem.cities[i].y;
    }

    input >> problem.villageCount;
    problem.villages.resize(problem.villageCount + 1);
    for (int i = 1; i <= problem.villageCount; i++) {
        problem.villages[i].id = i;
        input >> problem.villages[i].position.x
              >> problem.villages[i].position.y
              >> problem.villages[i].people;
    }

    input >> problem.helicopterCount;
    problem.helicopters.resize(problem.helicopterCount + 1);
    for (int i = 1; i <= problem.helicopterCount; i++) {
        problem.helicopters[i].id = i;
        input >> problem.helicopters[i].homeCity
              >> problem.helicopters[i].weightCapacity
              >> problem.helicopters[i].distanceCapacity
              >> problem.helicopters[i].fixedCost
              >> problem.helicopters[i].costPerDistance;
    }

    auto programStart = chrono::steady_clock::now();
    double totalSeconds = max(0.5, problem.timeLimit * 60.0 - 1.5);
    auto deadline = programStart + chrono::milliseconds((long long)(totalSeconds * 1000.0));

    Solution globalBest;
    globalBest.helicopterTrips.resize(problem.helicopterCount + 1);
    evaluateSolution(problem, globalBest);
    saveSolution(outputFile, problem, globalBest);

    if (mode == "local") {
        globalBest = runLocalSearch(problem, deadline, outputFile, &globalBest);
    } else if (mode == "bnb") {
        globalBest = runBranchAndBound(problem, deadline, outputFile, &globalBest);
    } else if (mode == "astar") {
        globalBest = runAStar(problem, deadline, outputFile, &globalBest);
    } else {
        if (problem.villageCount <= 6 && problem.helicopterCount <= 4) {
            auto aStarDeadline = programStart + chrono::milliseconds((long long)(totalSeconds * 250.0));
            runAStar(problem, aStarDeadline, outputFile, &globalBest);

            auto bnbDeadline = programStart + chrono::milliseconds((long long)(totalSeconds * 500.0));
            runBranchAndBound(problem, bnbDeadline, outputFile, &globalBest);
        } else {
            auto bnbDeadline = programStart + chrono::milliseconds((long long)(totalSeconds * 150.0));
            runBranchAndBound(problem, bnbDeadline, outputFile, &globalBest);
        }

        runLocalSearch(problem, deadline, outputFile, &globalBest);
    }

    saveSolution(outputFile, problem, globalBest);
    return 0;
}
