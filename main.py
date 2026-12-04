import sys
import math
import time
import random
import heapq

EPS = 1e-7
SAFE_MARGIN = 1e-6


class Point:
    def __init__(self, x=0.0, y=0.0):
        self.x = x
        self.y = y


class Village:
    def __init__(self, vid=0, pos=None, people=0):
        self.id = vid
        self.pos = pos if pos is not None else Point()
        self.people = people


class Helicopter:
    def __init__(self, hid=0, home_city=0, weight_limit=0.0, dist_limit=0.0, fixed_cost=0.0, cost_per_dist=0.0):
        self.id = hid
        self.home_city = home_city
        self.weight_limit = weight_limit
        self.dist_limit = dist_limit
        self.fixed_cost = fixed_cost
        self.cost_per_dist = cost_per_dist


class Problem:
    def __init__(self):
        self.time_limit = 0.0
        self.max_dist = 0.0
        self.weight = [0.0, 0.0, 0.0]
        self.value = [0.0, 0.0, 0.0]
        self.city_count = 0
        self.cities = []
        self.village_count = 0
        self.villages = []
        self.heli_count = 0
        self.helis = []


class Drop:
    def __init__(self, village_id=0, qty=None):
        self.village_id = village_id
        self.qty = list(qty) if qty is not None else [0, 0, 0]


class Trip:
    def __init__(self):
        self.pickup = [0, 0, 0]
        self.stops = []


class Solution:
    def __init__(self, heli_count=0):
        self.heli_trips = [[] for _ in range(heli_count + 1)]
        self.score = -1e18
        self.valid = False


class Load:
    def __init__(self, dry=0, wet=0, other=0, value=0.0):
        self.dry = dry
        self.wet = wet
        self.other = other
        self.value = value


class FoodItem:
    def __init__(self, ftype, ratio, weight, value):
        self.type = ftype
        self.ratio = ratio
        self.weight = weight
        self.value = value


class Action:
    def __init__(self, heli_id, trip, dist, gain):
        self.heli_id = heli_id
        self.trip = trip
        self.dist = dist
        self.gain = gain


class AStarNode:
    def __init__(self):
        self.current_value = 0.0
        self.estimated_value = 0.0
        self.rem_meals = []
        self.rem_other = []
        self.rem_dist = []
        self.heli_trips = []

    def __lt__(self, other):
        return self.estimated_value > other.estimated_value


def get_distance(a, b):
    dx = a.x - b.x
    dy = a.y - b.y
    return math.sqrt(dx * dx + dy * dy)


def clone_trip(trip):
    new_trip = Trip()
    new_trip.pickup = list(trip.pickup)
    for stop in trip.stops:
        new_trip.stops.append(Drop(stop.village_id, stop.qty))
    return new_trip


def clone_solution(sol):
    new_sol = Solution(0)
    new_sol.score = sol.score
    new_sol.valid = sol.valid
    new_sol.heli_trips = []
    for trips in sol.heli_trips:
        copied_list = []
        for t in trips:
            copied_list.append(clone_trip(t))
        new_sol.heli_trips.append(copied_list)
    return new_sol


def update_pickup(trip):
    trip.pickup[0] = 0
    trip.pickup[1] = 0
    trip.pickup[2] = 0
    for stop in trip.stops:
        for t in range(3):
            trip.pickup[t] += stop.qty[t]


def get_trip_distance(prob, heli_id, trip):
    if len(trip.stops) == 0:
        return 0.0

    home = prob.cities[prob.helis[heli_id].home_city]
    total_dist = get_distance(home, prob.villages[trip.stops[0].village_id].pos)

    for i in range(1, len(trip.stops)):
        prev_pos = prob.villages[trip.stops[i - 1].village_id].pos
        curr_pos = prob.villages[trip.stops[i].village_id].pos
        total_dist += get_distance(prev_pos, curr_pos)

    last_pos = prob.villages[trip.stops[-1].village_id].pos
    total_dist += get_distance(last_pos, home)
    return total_dist


def get_trip_weight(prob, trip):
    return (
        trip.pickup[0] * prob.weight[0]
        + trip.pickup[1] * prob.weight[1]
        + trip.pickup[2] * prob.weight[2]
    )


def evaluate_solution(prob, sol):
    sol.valid = False
    sol.score = -1e18

    if len(sol.heli_trips) != prob.heli_count + 1:
        return -1e18

    got_dry = [0] * (prob.village_count + 1)
    got_wet = [0] * (prob.village_count + 1)
    got_other = [0] * (prob.village_count + 1)
    total_cost = 0.0

    for h in range(1, prob.heli_count + 1):
        heli = prob.helis[h]
        heli_dist = 0.0

        for trip in sol.heli_trips[h]:
            if len(trip.stops) == 0:
                return -1e18

            trip_qty = [0, 0, 0]
            for stop in trip.stops:
                v = stop.village_id
                if v < 1 or v > prob.village_count:
                    return -1e18
                for k in range(3):
                    if stop.qty[k] < 0:
                        return -1e18
                    trip_qty[k] += stop.qty[k]
                got_dry[v] += stop.qty[0]
                got_wet[v] += stop.qty[1]
                got_other[v] += stop.qty[2]

            for k in range(3):
                if trip.pickup[k] < trip_qty[k]:
                    return -1e18

            w = get_trip_weight(prob, trip)
            if w > heli.weight_limit + EPS:
                return -1e18

            d = get_trip_distance(prob, h, trip)
            if d > heli.dist_limit + EPS:
                return -1e18

            heli_dist += d
            total_cost += heli.fixed_cost + heli.cost_per_dist * d

        if heli_dist > prob.max_dist + EPS:
            return -1e18

    total_value = 0.0
    for v in range(1, prob.village_count + 1):
        people = prob.villages[v].people
        meal_limit = 9 * people
        used_wet = min(got_wet[v], meal_limit)
        left_meals = meal_limit - used_wet
        used_dry = min(got_dry[v], left_meals)
        used_other = min(got_other[v], people)

        total_value += (
            used_wet * prob.value[1]
            + used_dry * prob.value[0]
            + used_other * prob.value[2]
        )

    sol.valid = True
    sol.score = total_value - total_cost
    return sol.score


def save_solution(filename, prob, sol):
    try:
        with open(filename, "w") as out:
            for h in range(1, prob.heli_count + 1):
                trips = sol.heli_trips[h]
                out.write(f"{h} {len(trips)}\n")
                for trip in trips:
                    line = f"{trip.pickup[0]} {trip.pickup[1]} {trip.pickup[2]} {len(trip.stops)}"
                    for stop in trip.stops:
                        line += f" {stop.village_id} {stop.qty[0]} {stop.qty[1]} {stop.qty[2]}"
                    out.write(line + "\n")
                out.write("-1\n")
    except Exception:
        pass


def save_if_better(prob, output_file, candidate, global_best):
    if candidate.valid and candidate.score > global_best.score:
        copied = clone_solution(candidate)
        global_best.heli_trips = copied.heli_trips
        global_best.score = copied.score
        global_best.valid = copied.valid
        save_solution(output_file, prob, global_best)


def food_sort_key(item):
    return item.ratio


def action_sort_key(act):
    return act.gain


def find_best_load(prob, available_weight, rem_meals, rem_other):
    if available_weight <= 0.0 or (rem_meals <= 0 and rem_other <= 0):
        return Load(0, 0, 0, 0.0)

    foods = []
    for i in range(3):
        foods.append(FoodItem(i, prob.value[i] / prob.weight[i], prob.weight[i], prob.value[i]))
    foods.sort(key=food_sort_key, reverse=True)

    qty = [0, 0, 0]
    rem_weight = max(0.0, available_weight - SAFE_MARGIN)

    for f in foods:
        demand = rem_other if f.type == 2 else rem_meals
        if demand <= 0:
            continue

        can_take = int(math.floor((rem_weight + 1e-11) / f.weight))
        if can_take < 0:
            can_take = 0
        take = min(demand, can_take)

        qty[f.type] = take
        rem_weight -= take * f.weight

        if f.type == 2:
            rem_other -= take
        else:
            rem_meals -= take

    if prob.value[1] > prob.value[0] and prob.weight[1] > prob.weight[0] and qty[0] > 0:
        extra_weight = prob.weight[1] - prob.weight[0]
        can_upgrade = int(math.floor((rem_weight + 1e-11) / extra_weight))
        upgrades = min(qty[0], max(0, can_upgrade))
        if upgrades > 0:
            qty[0] -= upgrades
            qty[1] += upgrades
            rem_weight -= upgrades * extra_weight

    total_val = qty[0] * prob.value[0] + qty[1] * prob.value[1] + qty[2] * prob.value[2]
    return Load(qty[0], qty[1], qty[2], total_val)


def build_greedy_solution(prob):
    sol = Solution(prob.heli_count)

    rem_meals = [0] * (prob.village_count + 1)
    rem_other = [0] * (prob.village_count + 1)
    for v in range(1, prob.village_count + 1):
        rem_meals[v] = 9 * prob.villages[v].people
        rem_other[v] = prob.villages[v].people

    rem_dist = [prob.max_dist - SAFE_MARGIN] * (prob.heli_count + 1)
    min_packet_weight = min(prob.weight[0], min(prob.weight[1], prob.weight[2]))

    while True:
        best_gain = 1e-6
        best_heli = -1
        best_trip = Trip()
        best_dist = 0.0

        for h in range(1, prob.heli_count + 1):
            heli = prob.helis[h]
            home = prob.cities[heli.home_city]

            for v1 in range(1, prob.village_count + 1):
                if rem_meals[v1] == 0 and rem_other[v1] == 0:
                    continue

                d1 = 2.0 * get_distance(home, prob.villages[v1].pos)
                if d1 > heli.dist_limit - SAFE_MARGIN or d1 > rem_dist[h]:
                    continue

                load1 = find_best_load(prob, heli.weight_limit, rem_meals[v1], rem_other[v1])
                cost1 = heli.fixed_cost + heli.cost_per_dist * d1
                gain1 = load1.value - cost1

                if gain1 > best_gain:
                    best_gain = gain1
                    best_heli = h
                    best_dist = d1
                    best_trip = Trip()
                    best_trip.stops.append(Drop(v1, [load1.dry, load1.wet, load1.other]))
                    update_pickup(best_trip)

                used_weight = (
                    load1.dry * prob.weight[0]
                    + load1.wet * prob.weight[1]
                    + load1.other * prob.weight[2]
                )
                free_weight = heli.weight_limit - used_weight

                if free_weight > min_packet_weight:
                    for v2 in range(1, prob.village_count + 1):
                        if v2 == v1 or (rem_meals[v2] == 0 and rem_other[v2] == 0):
                            continue

                        d2 = (
                            get_distance(home, prob.villages[v1].pos)
                            + get_distance(prob.villages[v1].pos, prob.villages[v2].pos)
                            + get_distance(prob.villages[v2].pos, home)
                        )

                        if d2 > heli.dist_limit - SAFE_MARGIN or d2 > rem_dist[h]:
                            continue

                        load2 = find_best_load(prob, free_weight, rem_meals[v2], rem_other[v2])
                        cost2 = heli.fixed_cost + heli.cost_per_dist * d2
                        gain2 = load1.value + load2.value - cost2

                        if gain2 > best_gain:
                            best_gain = gain2
                            best_heli = h
                            best_dist = d2
                            best_trip = Trip()
                            best_trip.stops.append(Drop(v1, [load1.dry, load1.wet, load1.other]))
                            best_trip.stops.append(Drop(v2, [load2.dry, load2.wet, load2.other]))
                            update_pickup(best_trip)

        if best_heli == -1:
            break

        sol.heli_trips[best_heli].append(best_trip)
        rem_dist[best_heli] -= best_dist

        for stop in best_trip.stops:
            v = stop.village_id
            rem_meals[v] -= stop.qty[0] + stop.qty[1]
            rem_other[v] -= stop.qty[2]

    evaluate_solution(prob, sol)
    return sol


def run_local_search(prob, deadline, output_file, global_best):
    random.seed(42)

    current = build_greedy_solution(prob)
    best = clone_solution(current)
    save_if_better(prob, output_file, best, global_best)

    if prob.village_count == 0 or prob.heli_count == 0:
        return best

    start_time = time.perf_counter()
    total_seconds = deadline - start_time
    if total_seconds <= 0.005:
        return best

    iteration = 0

    while True:
        if iteration % 64 == 0 and time.perf_counter() >= deadline:
            break
        iteration += 1

        elapsed = time.perf_counter() - start_time
        progress = min(1.0, max(0.0, elapsed / total_seconds))
        temperature = 50.0 * math.pow(0.001, progress) + 0.05

        candidate = clone_solution(current)
        move_type = random.randint(0, 5)

        got_dry = [0] * (prob.village_count + 1)
        got_wet = [0] * (prob.village_count + 1)
        got_other = [0] * (prob.village_count + 1)

        for h in range(1, prob.heli_count + 1):
            for trip in candidate.heli_trips[h]:
                for stop in trip.stops:
                    v = stop.village_id
                    got_dry[v] += stop.qty[0]
                    got_wet[v] += stop.qty[1]
                    got_other[v] += stop.qty[2]

        if move_type == 0:
            h = random.randint(1, prob.heli_count)
            v = random.randint(1, prob.village_count)

            rem_meals = max(0, 9 * prob.villages[v].people - (got_dry[v] + got_wet[v]))
            rem_other = max(0, prob.villages[v].people - got_other[v])

            if rem_meals > 0 or rem_other > 0:
                load = find_best_load(prob, prob.helis[h].weight_limit, rem_meals, rem_other)
                if load.dry + load.wet + load.other > 0:
                    trip = Trip()
                    trip.stops.append(Drop(v, [load.dry, load.wet, load.other]))
                    update_pickup(trip)
                    candidate.heli_trips[h].append(trip)

        elif move_type == 1:
            h = random.randint(1, prob.heli_count)
            if len(candidate.heli_trips[h]) > 0:
                idx = random.randint(0, len(candidate.heli_trips[h]) - 1)
                candidate.heli_trips[h].pop(idx)

        elif move_type == 2:
            h = random.randint(1, prob.heli_count)
            if len(candidate.heli_trips[h]) > 0:
                idx = random.randint(0, len(candidate.heli_trips[h]) - 1)
                stops = candidate.heli_trips[h][idx].stops
                if len(stops) >= 2:
                    left = random.randint(0, len(stops) - 1)
                    right = random.randint(0, len(stops) - 1)
                    if left > right:
                        left, right = right, left
                    if left < right:
                        stops[left : right + 1] = reversed(stops[left : right + 1])

        elif move_type == 3:
            h = random.randint(1, prob.heli_count)
            if len(candidate.heli_trips[h]) > 0:
                t_idx = random.randint(0, len(candidate.heli_trips[h]) - 1)
                trip = candidate.heli_trips[h][t_idx]
                s_idx = random.randint(0, len(trip.stops) - 1)
                stop = trip.stops[s_idx]

                if random.randint(0, 1) == 0 and stop.qty[0] > 0:
                    max_upgrade = min(stop.qty[0], max(1, stop.qty[0] // 4))
                    amount = random.randint(1, max_upgrade)
                    stop.qty[0] -= amount
                    stop.qty[1] += amount
                elif stop.qty[1] > 0:
                    max_downgrade = min(stop.qty[1], max(1, stop.qty[1] // 4))
                    amount = random.randint(1, max_downgrade)
                    stop.qty[1] -= amount
                    stop.qty[0] += amount
                    update_pickup(trip)

                    free_weight = prob.helis[h].weight_limit - get_trip_weight(prob, trip)
                    v = stop.village_id
                    rem_meals = max(0, 9 * prob.villages[v].people - (got_dry[v] + got_wet[v]))
                    rem_other = max(0, prob.villages[v].people - got_other[v])

                    extra = find_best_load(prob, free_weight, rem_meals, rem_other)
                    stop.qty[0] += extra.dry
                    stop.qty[1] += extra.wet
                    stop.qty[2] += extra.other
                update_pickup(trip)

        elif move_type == 4:
            h = random.randint(1, prob.heli_count)
            if len(candidate.heli_trips[h]) >= 2:
                first = random.randint(0, len(candidate.heli_trips[h]) - 1)
                second = random.randint(0, len(candidate.heli_trips[h]) - 1)
                if first != second:
                    if first > second:
                        first, second = second, first
                    merged = clone_trip(candidate.heli_trips[h][first])
                    for stop in candidate.heli_trips[h][second].stops:
                        merged.stops.append(Drop(stop.village_id, stop.qty))
                    update_pickup(merged)
                    candidate.heli_trips[h][first] = merged
                    candidate.heli_trips[h].pop(second)

        else:
            if prob.heli_count >= 2:
                h1 = random.randint(1, prob.heli_count)
                h2 = random.randint(1, prob.heli_count)
                if h1 != h2 and len(candidate.heli_trips[h1]) > 0:
                    idx = random.randint(0, len(candidate.heli_trips[h1]) - 1)
                    trip = candidate.heli_trips[h1].pop(idx)
                    candidate.heli_trips[h2].append(trip)

        new_score = evaluate_solution(prob, candidate)
        if candidate.valid:
            change = new_score - current.score
            if change >= 0.0 or random.random() < math.exp(change / temperature):
                current = candidate
                if current.score > best.score + 1e-9:
                    best = clone_solution(current)
                    save_if_better(prob, output_file, best, global_best)

    return best


def compute_upper_bound(prob, max_value_per_kg, rem_meals, rem_other, rem_dist):
    remaining_value = 0.0
    best_meal_val = max(prob.value[0], prob.value[1])
    for v in range(1, prob.village_count + 1):
        remaining_value += rem_meals[v] * best_meal_val
        remaining_value += rem_other[v] * prob.value[2]

    future_cap_value = 0.0
    for h in range(1, prob.heli_count + 1):
        heli = prob.helis[h]
        shortest_round_trip = 1e18

        for v in range(1, prob.village_count + 1):
            d = 2.0 * get_distance(prob.cities[heli.home_city], prob.villages[v].pos)
            if d < shortest_round_trip:
                shortest_round_trip = d

        if shortest_round_trip > heli.dist_limit:
            continue

        if shortest_round_trip <= 1e-9:
            future_cap_value += remaining_value
            continue

        possible_trips = int(math.floor((rem_dist[h] + EPS) / shortest_round_trip))
        min_trip_cost = heli.fixed_cost + heli.cost_per_dist * shortest_round_trip
        max_trip_gain = heli.weight_limit * max_value_per_kg - min_trip_cost

        if max_trip_gain > 0.0 and possible_trips > 0:
            future_cap_value += possible_trips * max_trip_gain

    return min(remaining_value, future_cap_value)


def branch_and_bound_dfs(
    prob,
    deadline,
    output_file,
    max_value_per_kg,
    current_value,
    nodes_visited,
    rem_meals,
    rem_other,
    rem_dist,
    current,
    best,
    global_best,
):
    nodes_visited[0] += 1
    if nodes_visited[0] % 256 == 0 and time.perf_counter() >= deadline:
        return

    if current_value > best.score + 1e-9:
        checked = clone_solution(current)
        evaluate_solution(prob, checked)
        if checked.valid and checked.score > best.score + 1e-9:
            best.heli_trips = checked.heli_trips
            best.score = checked.score
            best.valid = checked.valid
            save_if_better(prob, output_file, best, global_best)

    upper_bound = current_value + compute_upper_bound(
        prob, max_value_per_kg, rem_meals, rem_other, rem_dist
    )
    if upper_bound <= best.score + 1e-7:
        return

    actions = []
    for h in range(1, prob.heli_count + 1):
        heli = prob.helis[h]
        home = prob.cities[heli.home_city]

        for v in range(1, prob.village_count + 1):
            if rem_meals[v] == 0 and rem_other[v] == 0:
                continue

            trip_dist = 2.0 * get_distance(home, prob.villages[v].pos)
            if trip_dist > heli.dist_limit - SAFE_MARGIN or trip_dist > rem_dist[h]:
                continue

            load = find_best_load(prob, heli.weight_limit, rem_meals[v], rem_other[v])
            gain = load.value - (heli.fixed_cost + heli.cost_per_dist * trip_dist)
            if gain > 0.0:
                trip = Trip()
                trip.stops.append(Drop(v, [load.dry, load.wet, load.other]))
                update_pickup(trip)
                actions.append(Action(h, trip, trip_dist, gain))

    actions.sort(key=action_sort_key, reverse=True)

    branch_limit = len(actions)
    if prob.village_count * prob.heli_count > 12 and branch_limit > 8:
        branch_limit = 8

    for i in range(branch_limit):
        if time.perf_counter() >= deadline:
            return

        act = actions[i]
        v = act.trip.stops[0].village_id
        meals_used = act.trip.pickup[0] + act.trip.pickup[1]
        other_used = act.trip.pickup[2]

        current.heli_trips[act.heli_id].append(act.trip)
        rem_dist[act.heli_id] -= act.dist
        rem_meals[v] -= meals_used
        rem_other[v] -= other_used

        branch_and_bound_dfs(
            prob,
            deadline,
            output_file,
            max_value_per_kg,
            current_value + act.gain,
            nodes_visited,
            rem_meals,
            rem_other,
            rem_dist,
            current,
            best,
            global_best,
        )

        rem_other[v] += other_used
        rem_meals[v] += meals_used
        rem_dist[act.heli_id] += act.dist
        current.heli_trips[act.heli_id].pop()


def run_branch_and_bound(prob, deadline, output_file, global_best):
    best = Solution(prob.heli_count)
    evaluate_solution(prob, best)

    if global_best.valid and global_best.score > best.score:
        best = clone_solution(global_best)
    else:
        save_if_better(prob, output_file, best, global_best)

    r0 = prob.value[0] / prob.weight[0]
    r1 = prob.value[1] / prob.weight[1]
    r2 = prob.value[2] / prob.weight[2]
    max_value_per_kg = max(r0, max(r1, r2))

    rem_meals = [0] * (prob.village_count + 1)
    rem_other = [0] * (prob.village_count + 1)
    for v in range(1, prob.village_count + 1):
        rem_meals[v] = 9 * prob.villages[v].people
        rem_other[v] = prob.villages[v].people

    rem_dist = [prob.max_dist - SAFE_MARGIN] * (prob.heli_count + 1)
    current = Solution(prob.heli_count)
    nodes_visited = [0]

    branch_and_bound_dfs(
        prob,
        deadline,
        output_file,
        max_value_per_kg,
        0.0,
        nodes_visited,
        rem_meals,
        rem_other,
        rem_dist,
        current,
        best,
        global_best,
    )

    return best


def run_astar(prob, deadline, output_file, global_best):
    best = Solution(prob.heli_count)
    evaluate_solution(prob, best)

    if global_best.valid and global_best.score > best.score:
        best = clone_solution(global_best)
    else:
        save_if_better(prob, output_file, best, global_best)

    r0 = prob.value[0] / prob.weight[0]
    r1 = prob.value[1] / prob.weight[1]
    r2 = prob.value[2] / prob.weight[2]
    max_value_per_kg = max(r0, max(r1, r2))

    start = AStarNode()
    start.current_value = 0.0
    start.rem_meals = [0] * (prob.village_count + 1)
    start.rem_other = [0] * (prob.village_count + 1)
    for v in range(1, prob.village_count + 1):
        start.rem_meals[v] = 9 * prob.villages[v].people
        start.rem_other[v] = prob.villages[v].people
    start.rem_dist = [prob.max_dist - SAFE_MARGIN] * (prob.heli_count + 1)
    start.heli_trips = [[] for _ in range(prob.heli_count + 1)]
    start.estimated_value = start.current_value + compute_upper_bound(
        prob, max_value_per_kg, start.rem_meals, start.rem_other, start.rem_dist
    )

    open_set = []
    heapq.heappush(open_set, start)

    visited = set()
    expansions = 0

    while len(open_set) > 0:
        expansions += 1
        if expansions % 64 == 0 and time.perf_counter() >= deadline:
            break
        if len(open_set) > 25000:
            break

        current = heapq.heappop(open_set)

        if current.estimated_value <= best.score + 1e-7:
            break

        if current.current_value > best.score + 1e-9:
            candidate = Solution(prob.heli_count)
            for h in range(1, prob.heli_count + 1):
                for t in current.heli_trips[h]:
                    candidate.heli_trips[h].append(clone_trip(t))
            evaluate_solution(prob, candidate)
            if candidate.valid and candidate.score > best.score + 1e-9:
                best = candidate
                save_if_better(prob, output_file, best, global_best)

        state_parts = []
        for v in range(1, prob.village_count + 1):
            state_parts.append(f"{current.rem_meals[v]},{current.rem_other[v]};")
        for h in range(1, prob.heli_count + 1):
            state_parts.append(f"{int(current.rem_dist[h] * 100)};")
        state_key = "".join(state_parts)

        if state_key in visited:
            continue
        visited.add(state_key)

        for h in range(1, prob.heli_count + 1):
            heli = prob.helis[h]
            home = prob.cities[heli.home_city]

            for v in range(1, prob.village_count + 1):
                if current.rem_meals[v] == 0 and current.rem_other[v] == 0:
                    continue

                trip_dist = 2.0 * get_distance(home, prob.villages[v].pos)
                if trip_dist > heli.dist_limit - SAFE_MARGIN or trip_dist > current.rem_dist[h]:
                    continue

                load = find_best_load(prob, heli.weight_limit, current.rem_meals[v], current.rem_other[v])
                gain = load.value - (heli.fixed_cost + heli.cost_per_dist * trip_dist)
                if gain <= 0.0:
                    continue

                next_node = AStarNode()
                next_node.current_value = current.current_value + gain
                next_node.rem_meals = list(current.rem_meals)
                next_node.rem_other = list(current.rem_other)
                next_node.rem_dist = list(current.rem_dist)
                next_node.heli_trips = []
                for trips in current.heli_trips:
                    copied = []
                    for t in trips:
                        copied.append(clone_trip(t))
                    next_node.heli_trips.append(copied)

                trip = Trip()
                trip.stops.append(Drop(v, [load.dry, load.wet, load.other]))
                update_pickup(trip)

                next_node.heli_trips[h].append(trip)
                next_node.rem_dist[h] -= trip_dist
                next_node.rem_meals[v] -= load.dry + load.wet
                next_node.rem_other[v] -= load.other
                next_node.estimated_value = next_node.current_value + compute_upper_bound(
                    prob, max_value_per_kg, next_node.rem_meals, next_node.rem_other, next_node.rem_dist
                )

                if next_node.estimated_value > best.score + 1e-7:
                    heapq.heappush(open_set, next_node)

    return best


def main():
    if len(sys.argv) < 3:
        sys.stderr.write("Usage: " + sys.argv[0] + " <input_file> <output_file> [mode: auto|local|bnb|astar]\n")
        sys.exit(1)

    input_file = sys.argv[1]
    output_file = sys.argv[2]
    mode = "auto"
    if len(sys.argv) >= 4:
        mode = sys.argv[3]

    try:
        with open(input_file, "r") as f:
            tokens = f.read().split()
    except Exception:
        sys.stderr.write("Error: Cannot open input file " + input_file + "\n")
        sys.exit(1)

    if len(tokens) < 2:
        sys.stderr.write("Error: Invalid header in input file.\n")
        sys.exit(1)

    idx = 0
    prob = Problem()
    prob.time_limit = float(tokens[idx])
    prob.max_dist = float(tokens[idx + 1])
    idx += 2

    for i in range(3):
        prob.weight[i] = float(tokens[idx])
        prob.value[i] = float(tokens[idx + 1])
        idx += 2

    prob.city_count = int(tokens[idx])
    idx += 1
    prob.cities = [Point() for _ in range(prob.city_count + 1)]
    for i in range(1, prob.city_count + 1):
        cx = float(tokens[idx])
        cy = float(tokens[idx + 1])
        idx += 2
        prob.cities[i] = Point(cx, cy)

    prob.village_count = int(tokens[idx])
    idx += 1
    prob.villages = [Village() for _ in range(prob.village_count + 1)]
    for i in range(1, prob.village_count + 1):
        vx = float(tokens[idx])
        vy = float(tokens[idx + 1])
        vp = int(tokens[idx + 2])
        idx += 3
        prob.villages[i] = Village(i, Point(vx, vy), vp)

    prob.heli_count = int(tokens[idx])
    idx += 1
    prob.helis = [Helicopter() for _ in range(prob.heli_count + 1)]
    for i in range(1, prob.heli_count + 1):
        hc = int(tokens[idx])
        wl = float(tokens[idx + 1])
        dl = float(tokens[idx + 2])
        fc = float(tokens[idx + 3])
        cpd = float(tokens[idx + 4])
        idx += 5
        prob.helis[i] = Helicopter(i, hc, wl, dl, fc, cpd)

    program_start = time.perf_counter()
    total_seconds = max(0.5, prob.time_limit * 60.0 - 1.5)
    deadline = program_start + total_seconds

    global_best = Solution(prob.heli_count)
    evaluate_solution(prob, global_best)
    save_solution(output_file, prob, global_best)

    if mode == "local":
        global_best = run_local_search(prob, deadline, output_file, global_best)
    elif mode == "bnb":
        global_best = run_branch_and_bound(prob, deadline, output_file, global_best)
    elif mode == "astar":
        global_best = run_astar(prob, deadline, output_file, global_best)
    else:
        if prob.village_count <= 6 and prob.heli_count <= 4:
            astar_deadline = program_start + total_seconds * 0.25
            run_astar(prob, astar_deadline, output_file, global_best)

            bnb_deadline = program_start + total_seconds * 0.50
            run_branch_and_bound(prob, bnb_deadline, output_file, global_best)
        else:
            bnb_deadline = program_start + total_seconds * 0.15
            run_branch_and_bound(prob, bnb_deadline, output_file, global_best)

        run_local_search(prob, deadline, output_file, global_best)

    save_solution(output_file, prob, global_best)


if __name__ == "__main__":
    main()
