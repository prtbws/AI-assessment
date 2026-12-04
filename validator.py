import sys
import math

EPS = 1e-6


class Point:
    def __init__(self, x=0.0, y=0.0):
        self.x = x
        self.y = y


def get_distance(a, b):
    dx = a.x - b.x
    dy = a.y - b.y
    return math.sqrt(dx * dx + dy * dy)


def main():
    if len(sys.argv) != 3:
        sys.stderr.write("Usage: " + sys.argv[0] + " <input_file> <output_file>\n")
        sys.exit(1)

    try:
        with open(sys.argv[1], "r") as f:
            in_tokens = f.read().split()
        with open(sys.argv[2], "r") as f:
            out_tokens = f.read().split()
    except Exception:
        sys.stderr.write("Error opening input or output file.\n")
        sys.exit(1)

    in_idx = 0
    if len(in_tokens) < 2:
        sys.stderr.write("Error reading header from input file.\n")
        sys.exit(1)

    time_limit = float(in_tokens[in_idx])
    in_idx += 1
    max_distance = float(in_tokens[in_idx])
    in_idx += 1

    weight = [0.0, 0.0, 0.0]
    value = [0.0, 0.0, 0.0]
    for i in range(3):
        weight[i] = float(in_tokens[in_idx])
        in_idx += 1
        value[i] = float(in_tokens[in_idx])
        in_idx += 1

    city_count = int(in_tokens[in_idx])
    in_idx += 1
    cities = [Point() for _ in range(city_count + 1)]
    for i in range(1, city_count + 1):
        cx = float(in_tokens[in_idx])
        cy = float(in_tokens[in_idx + 1])
        in_idx += 2
        cities[i] = Point(cx, cy)

    village_count = int(in_tokens[in_idx])
    in_idx += 1
    villages = [Point() for _ in range(village_count + 1)]
    population = [0] * (village_count + 1)
    for i in range(1, village_count + 1):
        vx = float(in_tokens[in_idx])
        vy = float(in_tokens[in_idx + 1])
        vp = int(in_tokens[in_idx + 2])
        in_idx += 3
        villages[i] = Point(vx, vy)
        population[i] = vp

    helicopter_count = int(in_tokens[in_idx])
    in_idx += 1
    home_city = [0] * (helicopter_count + 1)
    weight_capacity = [0.0] * (helicopter_count + 1)
    distance_capacity = [0.0] * (helicopter_count + 1)
    fixed_cost = [0.0] * (helicopter_count + 1)
    distance_cost = [0.0] * (helicopter_count + 1)

    for i in range(1, helicopter_count + 1):
        home_city[i] = int(in_tokens[in_idx])
        weight_capacity[i] = float(in_tokens[in_idx + 1])
        distance_capacity[i] = float(in_tokens[in_idx + 2])
        fixed_cost[i] = float(in_tokens[in_idx + 3])
        distance_cost[i] = float(in_tokens[in_idx + 4])
        in_idx += 5

    delivered_dry = [0] * (village_count + 1)
    delivered_wet = [0] * (village_count + 1)
    delivered_other = [0] * (village_count + 1)
    total_cost = 0.0

    out_idx = 0

    for h in range(1, helicopter_count + 1):
        if out_idx + 1 >= len(out_tokens):
            sys.stderr.write("FAIL: Missing header for helicopter " + str(h) + "\n")
            sys.exit(1)

        helicopter_id = int(out_tokens[out_idx])
        trip_count = int(out_tokens[out_idx + 1])
        out_idx += 2

        if helicopter_id != h or trip_count < 0:
            sys.stderr.write("FAIL: Invalid helicopter id or trip count for helicopter " + str(h) + "\n")
            sys.exit(1)

        helicopter_distance = 0.0

        for t in range(trip_count):
            if out_idx + 3 >= len(out_tokens):
                sys.stderr.write("FAIL: Incomplete trip " + str(t + 1) + " for helicopter " + str(h) + "\n")
                sys.exit(1)

            pickup_dry = int(out_tokens[out_idx])
            pickup_wet = int(out_tokens[out_idx + 1])
            pickup_other = int(out_tokens[out_idx + 2])
            stop_count = int(out_tokens[out_idx + 3])
            out_idx += 4

            if pickup_dry < 0 or pickup_wet < 0 or pickup_other < 0 or stop_count < 1:
                sys.stderr.write(
                    "FAIL: Negative pickup or zero villages visited on trip "
                    + str(t + 1)
                    + " of helicopter "
                    + str(h)
                    + "\n"
                )
                sys.exit(1)

            trip_weight = pickup_dry * weight[0] + pickup_wet * weight[1] + pickup_other * weight[2]
            if trip_weight > weight_capacity[h] + EPS:
                sys.stderr.write(
                    "FAIL: Weight exceeded on helicopter "
                    + str(h)
                    + " trip "
                    + str(t + 1)
                    + " ("
                    + str(trip_weight)
                    + " > "
                    + str(weight_capacity[h])
                    + ")\n"
                )
                sys.exit(1)

            dropped_dry = 0
            dropped_wet = 0
            dropped_other = 0
            trip_distance = 0.0
            current_pos = cities[home_city[h]]

            for s in range(stop_count):
                if out_idx + 3 >= len(out_tokens):
                    sys.stderr.write(
                        "FAIL: Incomplete stop "
                        + str(s + 1)
                        + " on helicopter "
                        + str(h)
                        + " trip "
                        + str(t + 1)
                        + "\n"
                    )
                    sys.exit(1)

                village_id = int(out_tokens[out_idx])
                dry = int(out_tokens[out_idx + 1])
                wet = int(out_tokens[out_idx + 2])
                other = int(out_tokens[out_idx + 3])
                out_idx += 4

                if village_id < 1 or village_id > village_count or dry < 0 or wet < 0 or other < 0:
                    sys.stderr.write("FAIL: Invalid village id or negative drop quantity.\n")
                    sys.exit(1)

                trip_distance += get_distance(current_pos, villages[village_id])
                current_pos = villages[village_id]

                dropped_dry += dry
                dropped_wet += wet
                dropped_other += other

                delivered_dry[village_id] += dry
                delivered_wet[village_id] += wet
                delivered_other[village_id] += other

            trip_distance += get_distance(current_pos, cities[home_city[h]])

            if dropped_dry > pickup_dry or dropped_wet > pickup_wet or dropped_other > pickup_other:
                sys.stderr.write(
                    "FAIL: Dropped more packets than picked up on helicopter "
                    + str(h)
                    + " trip "
                    + str(t + 1)
                    + "\n"
                )
                sys.exit(1)

            if trip_distance > distance_capacity[h] + EPS:
                sys.stderr.write(
                    "FAIL: Trip distance exceeded on helicopter "
                    + str(h)
                    + " trip "
                    + str(t + 1)
                    + " ("
                    + str(trip_distance)
                    + " > "
                    + str(distance_capacity[h])
                    + ")\n"
                )
                sys.exit(1)

            helicopter_distance += trip_distance
            total_cost += fixed_cost[h] + distance_cost[h] * trip_distance

        if helicopter_distance > max_distance + EPS:
            sys.stderr.write(
                "FAIL: Dmax exceeded for helicopter "
                + str(h)
                + " ("
                + str(helicopter_distance)
                + " > "
                + str(max_distance)
                + ")\n"
            )
            sys.exit(1)

        if out_idx >= len(out_tokens):
            sys.stderr.write("FAIL: Missing -1 terminator after helicopter " + str(h) + "\n")
            sys.exit(1)

        end_marker = int(out_tokens[out_idx])
        out_idx += 1
        if end_marker != -1:
            sys.stderr.write("FAIL: Missing -1 terminator after helicopter " + str(h) + "\n")
            sys.exit(1)

    total_value = 0.0
    for v in range(1, village_count + 1):
        meal_limit = 9 * population[v]
        credited_wet = min(delivered_wet[v], meal_limit)
        remaining_meals = meal_limit - credited_wet
        credited_dry = min(delivered_dry[v], remaining_meals)
        credited_other = min(delivered_other[v], population[v])

        total_value += credited_wet * value[1] + credited_dry * value[0] + credited_other * value[2]

    final_score = total_value - total_cost

    print("VALID SOLUTION")
    print(f"Total Value Achieved : {total_value:.6f}")
    print(f"Total Trip Cost      : {total_cost:.6f}")
    print(f"Net Objective Score  : {final_score:.6f}")


if __name__ == "__main__":
    main()
