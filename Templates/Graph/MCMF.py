"""Successive shortest augmenting paths with potentials and a binary heap."""

from collections import deque
from heapq import heappop, heappush
from math import inf


class MCMFEdge:
    __slots__ = ("to", "rev", "cap", "cost")

    # Store one residual edge with reverse index rev in graph[to] and per-unit cost.
    def __init__(self, to: int, rev: int, cap: int, cost: int):
        self.to = to
        self.rev = rev
        self.cap = cap
        self.cost = cost


class MinCostMaxFlow:
    # Allocate an empty directed network on vertices 0..n-1.
    # Set dag=True to try topological initialization on negative-cost networks.
    def __init__(self, n: int, *, dag=False):
        self.n = n
        self._dag = dag
        self.graph = [[] for _ in range(n)]
        self.edge_list = []
        self._source = None
        self._potential = None

    # Add an arc with nonnegative integer capacity and signed integer cost.
    # Return its zero-based ID. There must be no negative-cost cycles.
    def add_edge(self, from_: int, to: int, cap: int, cost: int) -> int:
        if cap < 0:
            raise ValueError("Capacity must be nonnegative")
        self._potential = None
        i = len(self.graph[from_])
        j = len(self.graph[to]) + (from_ == to)
        self.edge_list.append((from_, i))
        self.graph[from_].append(MCMFEdge(to, j, cap, cost))
        self.graph[to].append(MCMFEdge(from_, i, 0, -cost))
        return len(self.edge_list) - 1

    # Pass an ID from add_edge to read endpoints, capacity, flow and cost in O(1).
    def get_edge(self, edge_id: int) -> dict:
        u, i = self.edge_list[edge_id]
        edge = self.graph[u][i]
        flow = self.graph[edge.to][edge.rev].cap
        return {"from": u, "to": edge.to, "cap": edge.cap + flow, "flow": flow, "cost": edge.cost}

    # Return all original edge snapshots in insertion order in O(E).
    def all_edges(self) -> list:
        return [self.get_edge(i) for i in range(len(self.edge_list))]

    # Reset all flows to zero in O(E) while keeping the current capacities.
    def reset_flow(self) -> None:
        self._potential = None
        for u, i in self.edge_list:
            edge = self.graph[u][i]
            reverse = self.graph[edge.to][edge.rev]
            edge.cap += reverse.cap
            reverse.cap = 0

    # Relax positive-capacity arcs in topological order in O(V+E). Return
    # None on a cycle. Only distances reachable from s affect the potentials.
    def _dag_potentials(self, s):
        indegree = [0] * self.n
        for row in self.graph:
            for edge in row:
                if edge.cap:
                    indegree[edge.to] += 1
        order = [u for u, degree in enumerate(indegree) if not degree]
        dist = [inf] * self.n
        dist[s] = 0
        for u in order:
            d = dist[u]
            for edge in self.graph[u]:
                if not edge.cap:
                    continue
                v = edge.to
                if d != inf and d + edge.cost < dist[v]:
                    dist[v] = d + edge.cost
                indegree[v] -= 1
                if not indegree[v]:
                    order.append(v)
        if len(order) != self.n:
            return None
        return [d if d != inf else 0 for d in dist]

    # Initialize feasible potentials for the residual graph reachable from s.
    # Use queue-based Bellman-Ford for negative costs when the DAG pass is off or fails.
    def _potentials(self, s):
        if all(e.cost >= 0 or not e.cap for row in self.graph for e in row):
            return [0] * self.n
        if self._dag:
            h = self._dag_potentials(s)
            if h is not None:
                return h
        dist = [inf] * self.n
        dist[s] = 0
        length = [0] * self.n
        queue = deque([s])
        queued = bytearray(self.n)
        queued[s] = True
        while queue:
            u = queue.popleft()
            queued[u] = False
            for edge in self.graph[u]:
                v = edge.to
                if edge.cap and dist[u] + edge.cost < dist[v]:
                    dist[v] = dist[u] + edge.cost
                    length[v] = length[u] + 1
                    if length[v] >= self.n:
                        raise ValueError("Reachable negative-cost cycle")
                    if not queued[v]:
                        queued[v] = True
                        queue.append(v)
        return [d if d != inf else 0 for d in dist]

    # Send up to flow_limit more units between distinct s and t. Return (flow, cost).
    def max_flow(self, s: int, t: int, flow_limit: int = inf) -> tuple:
        return self._augment(s, t, flow_limit, False)

    # Return (flow, cost) breakpoints from (0, 0) and mutate the residual network.
    # Use distinct terminals and a nonnegative limit. Each augmentation takes
    # O(V + E log(E+1)), plus one O(VE + V) initialization for negative costs.
    # Ties may lead to different optimal edge flows.
    def slope(self, s: int, t: int, flow_limit: int = inf) -> list:
        return self._augment(s, t, flow_limit, True)

    # Reuse feasible potentials for the same source until a graph edit or reset.
    # Send just the final pair unless the caller requests all breakpoints.
    def _augment(self, s, t, flow_limit, curve):
        if s == t or flow_limit < 0:
            raise ValueError("Use distinct terminals and a nonnegative limit")
        result = [(0, 0)] if curve else None
        if flow_limit == 0:
            return result if curve else (0, 0)
        if self._potential is None or self._source != s:
            self._potential = self._potentials(s)
            self._source = s
        potential = self._potential
        graph = self.graph
        previous = [None] * self.n
        total_flow = total_cost = 0
        last_cost = None
        dist = [-1] * self.n
        touched = []
        while total_flow < flow_limit:
            # Include discovered vertices still waiting in the heap at early exit.
            for v in touched:
                dist[v] = -1
            touched.clear()
            touched.append(s)
            dist[s] = 0
            heap = []
            same = [s]
            settled = []
            # Zero reduced costs stay at the current minimum distance.
            while same or heap:
                if same:
                    u = same.pop()
                    d = dist[u]
                else:
                    d, u = heappop(heap)
                    if d != dist[u]:
                        continue
                settled.append(u)
                if u == t:
                    break
                base = d + potential[u]
                for edge in graph[u]:
                    if not edge.cap:
                        continue
                    v = edge.to
                    candidate = base + edge.cost - potential[v]
                    if dist[v] < 0 or candidate < dist[v]:
                        if dist[v] < 0:
                            touched.append(v)
                        dist[v] = candidate
                        previous[v] = edge
                        if candidate == d:
                            same.append(v)
                        else:
                            heappush(heap, (candidate, v))
            else:
                break
            # Shift capped distances by the sink distance so unsettled
            # vertices keep their old potential after early termination.
            for v in settled:
                potential[v] += dist[v] - dist[t]

            amount = inf if flow_limit == inf else flow_limit - total_flow
            v = t
            while v != s:
                edge = previous[v]
                amount = min(amount, edge.cap)
                v = graph[v][edge.rev].to
            v = t
            while v != s:
                edge = previous[v]
                reverse = graph[v][edge.rev]
                edge.cap -= amount
                reverse.cap += amount
                v = reverse.to

            unit_cost = potential[t] - potential[s]
            total_flow += amount
            total_cost += amount * unit_cost
            if curve:
                if unit_cost == last_cost:
                    result.pop()
                result.append((total_flow, total_cost))
                last_cost = unit_cost
        return result if curve else (total_flow, total_cost)
