// Author: PRTBWS

#include <bits/stdc++.h>

using namespace std;

constexpr double EPS = 1e-6;

struct Point {
    double x, y;
};

double distanceBetween(const Point& a, const Point& b) {
    return hypot(a.x - b.x, a.y - b.y);
}

int main(int argc, char* argv[]) {
    if (argc != 3) {
        cerr << "Usage: " << argv[0] << " <input_file> <output_file>\n";
        return 1;
    }

    ifstream input(argv[1]);
    ifstream output(argv[2]);
    if (!input || !output) {
        cerr << "Error opening input or output file.\n";
        return 1;
    }

    double timeLimit, maxDistance;
    double weight[3], value[3];

    if (!(input >> timeLimit >> maxDistance)) {
        cerr << "Error reading header from input file.\n";
        return 1;
    }
    input >> weight[0] >> value[0] >> weight[1] >> value[1] >> weight[2] >> value[2];

    int cityCount;
    input >> cityCount;
    vector<Point> cities(cityCount + 1);
    for (int i = 1; i <= cityCount; i++) {
        input >> cities[i].x >> cities[i].y;
    }

    int villageCount;
    input >> villageCount;
    vector<Point> villages(villageCount + 1);
    vector<long long> population(villageCount + 1);
    for (int i = 1; i <= villageCount; i++) {
        input >> villages[i].x >> villages[i].y >> population[i];
    }

    int helicopterCount;
    input >> helicopterCount;
    vector<int> homeCity(helicopterCount + 1);
    vector<double> weightCapacity(helicopterCount + 1);
    vector<double> distanceCapacity(helicopterCount + 1);
    vector<double> fixedCost(helicopterCount + 1);
    vector<double> distanceCost(helicopterCount + 1);

    for (int i = 1; i <= helicopterCount; i++) {
        input >> homeCity[i] >> weightCapacity[i] >> distanceCapacity[i]
              >> fixedCost[i] >> distanceCost[i];
    }

    vector<long long> deliveredDry(villageCount + 1, 0);
    vector<long long> deliveredWet(villageCount + 1, 0);
    vector<long long> deliveredOther(villageCount + 1, 0);
    double totalCost = 0.0;

    // Validate each helicopter's trips in order 1..H
    for (int h = 1; h <= helicopterCount; h++) {
        int helicopterId, tripCount;
        if (!(output >> helicopterId >> tripCount)) {
            cerr << "FAIL: Missing header for helicopter " << h << "\n";
            return 1;
        }
        if (helicopterId != h || tripCount < 0) {
            cerr << "FAIL: Invalid helicopter id or trip count for helicopter " << h << "\n";
            return 1;
        }

        double helicopterDistance = 0.0;

        for (int trip = 0; trip < tripCount; trip++) {
            long long pickupDry, pickupWet, pickupOther;
            int stopCount;
            if (!(output >> pickupDry >> pickupWet >> pickupOther >> stopCount)) {
                cerr << "FAIL: Incomplete trip " << trip + 1 << " for helicopter " << h << "\n";
                return 1;
            }
            if (pickupDry < 0 || pickupWet < 0 || pickupOther < 0 || stopCount < 1) {
                cerr << "FAIL: Negative pickup or zero villages visited on trip "
                     << trip + 1 << " of helicopter " << h << "\n";
                return 1;
            }

            double tripWeight = pickupDry * weight[0] + pickupWet * weight[1] + pickupOther * weight[2];
            if (tripWeight > weightCapacity[h] + EPS) {
                cerr << "FAIL: Weight exceeded on helicopter " << h << " trip " << trip + 1
                     << " (" << tripWeight << " > " << weightCapacity[h] << ")\n";
                return 1;
            }

            long long droppedDry = 0, droppedWet = 0, droppedOther = 0;
            double tripDistance = 0.0;
            Point current = cities[homeCity[h]];

            for (int stop = 0; stop < stopCount; stop++) {
                int villageId;
                long long dry, wet, other;
                if (!(output >> villageId >> dry >> wet >> other)) {
                    cerr << "FAIL: Incomplete stop " << stop + 1 << " on helicopter "
                         << h << " trip " << trip + 1 << "\n";
                    return 1;
                }
                if (villageId < 1 || villageId > villageCount || dry < 0 || wet < 0 || other < 0) {
                    cerr << "FAIL: Invalid village id or negative drop quantity.\n";
                    return 1;
                }

                tripDistance += distanceBetween(current, villages[villageId]);
                current = villages[villageId];

                droppedDry += dry;
                droppedWet += wet;
                droppedOther += other;

                deliveredDry[villageId] += dry;
                deliveredWet[villageId] += wet;
                deliveredOther[villageId] += other;
            }

            tripDistance += distanceBetween(current, cities[homeCity[h]]);

            if (droppedDry > pickupDry || droppedWet > pickupWet || droppedOther > pickupOther) {
                cerr << "FAIL: Dropped more packets than picked up on helicopter "
                     << h << " trip " << trip + 1 << "\n";
                return 1;
            }
            if (tripDistance > distanceCapacity[h] + EPS) {
                cerr << "FAIL: Trip distance exceeded on helicopter " << h << " trip " << trip + 1
                     << " (" << tripDistance << " > " << distanceCapacity[h] << ")\n";
                return 1;
            }

            helicopterDistance += tripDistance;
            totalCost += fixedCost[h] + distanceCost[h] * tripDistance;
        }

        if (helicopterDistance > maxDistance + EPS) {
            cerr << "FAIL: Dmax exceeded for helicopter " << h
                 << " (" << helicopterDistance << " > " << maxDistance << ")\n";
            return 1;
        }

        int endMarker;
        if (!(output >> endMarker) || endMarker != -1) {
            cerr << "FAIL: Missing -1 terminator after helicopter " << h << "\n";
            return 1;
        }
    }

    // Score value at each village (wet meals credited before dry meals)
    double totalValue = 0.0;
    for (int village = 1; village <= villageCount; village++) {
        long long mealLimit = 9LL * population[village];
        long long creditedWet = min(deliveredWet[village], mealLimit);
        long long remainingMeals = mealLimit - creditedWet;
        long long creditedDry = min(deliveredDry[village], remainingMeals);
        long long creditedOther = min(deliveredOther[village], population[village]);

        totalValue += creditedWet * value[1] + creditedDry * value[0] + creditedOther * value[2];
    }

    double finalScore = totalValue - totalCost;

    cout << fixed << setprecision(6);
    cout << "VALID SOLUTION\n";
    cout << "Total Value Achieved : " << totalValue << "\n";
    cout << "Total Trip Cost      : " << totalCost << "\n";
    cout << "Net Objective Score  : " << finalScore << "\n";

    return 0;
}
