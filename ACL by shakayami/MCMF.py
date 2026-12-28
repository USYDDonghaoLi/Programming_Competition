import heapq
from collections import deque


class _MCFArc:
    __slots__ = ("to", "rev", "cap", "cost")

    # Store a residual arc whose reverse is at g[to][rev].
    def __init__(self, to, rev, cap, cost):
        self.to = to
        self.rev = rev
        self.cap = cap
        self.cost = cost

    # Retain arc["cap"] and similar field reads for older contest code.
    def __getitem__(self, field):
        if field not in self.__slots__:
            raise KeyError(field)
        return getattr(self, field)

    # Support legacy field updates. Keep reverse arcs consistent when editing directly.
    def __setitem__(self, field, value):
        if field not in self.__slots__:
            raise KeyError(field)
        setattr(self, field, value)


class mcf_graph:
    # Pass N >= 0 to build an empty directed network on vertices [0, N) in O(N).
    # Set dag=True for linear-time initialization on acyclic residual networks.
    def __init__(self, N, *, dag=False):
        assert N >= 0
        self.n = N
        self._dag = dag
        self.pos = []
        self.g = [[] for _ in range(N)]
        self._potential = [0] * N

    # Add From -> To with integer cap >= 0 and integer unit cost, returning
    # the zero-based edge ID in amortized O(1). Avoid negative-cost cycles.
    def add_edge(self, From, To, cap, cost):
        assert 0 <= From < self.n and 0 <= To < self.n and cap >= 0
        index = len(self.g[From])
        reverse = len(self.g[To]) + (From == To)
        self.pos.append((From, index))
        self.g[From].append(_MCFArc(To, reverse, cap, cost))
        self.g[To].append(_MCFArc(From, index, 0, -cost))
        h = self._potential
        if cap and h is not None and cost + h[From] < h[To]:
            self._potential = None
        return len(self.pos) - 1

    # Pass a valid edge ID to read endpoints, capacity, flow and unit cost in O(1).
    def get_edge(self, i):
        assert 0 <= i < len(self.pos)
        src, index = self.pos[i]
        edge = self.g[src][index]
        flow = self.g[edge.to][edge.rev].cap
        return {
            "from": src,
            "to": edge.to,
            "cap": edge.cap + flow,
            "flow": flow,
            "cost": edge.cost,
        }

    # Return snapshots of the original edges in insertion order in O(E).
    def edges(self):
        return [self.get_edge(i) for i in range(len(self.pos))]

    # Reset flow to zero in O(V+E) while preserving all edge IDs and capacities.
    def reset_flow(self):
        for u, index in self.pos:
            edge = self.g[u][index]
            reverse = self.g[edge.to][edge.rev]
            edge.cap += reverse.cap
            reverse.cap = 0
        self._potential = [0] * self.n
        if any(self.g[u][i].cap and self.g[u][i].cost < 0 for u, i in self.pos):
            self._potential = None

    # Try Kahn's algorithm on positive-capacity arcs in O(V+E). The virtual
    # source gives every vertex an initial distance of zero, even if disconnected.
    def _init_dag(self):
        indegree = [0] * self.n
        for row in self.g:
            for edge in row:
                if edge.cap:
                    indegree[edge.to] += 1
        order = [u for u, degree in enumerate(indegree) if not degree]
        h = [0] * self.n
        for u in order:
            d = h[u]
            for edge in self.g[u]:
                if not edge.cap:
                    continue
                v = edge.to
                candidate = d + edge.cost
                if candidate < h[v]:
                    h[v] = candidate
                indegree[v] -= 1
                if not indegree[v]:
                    order.append(v)
        if len(order) != self.n:
            return False
        self._potential = h
        return True

    # Initialize on negative reduced costs. If the optional DAG pass finds a
    # cycle, run Bellman-Ford from a virtual source to reject negative cycles.
    def _init_potential(self):
        if self._dag and self._init_dag():
            return
        h = [0] * self.n
        active = deque(range(self.n))
        queued = bytearray([1]) * self.n
        length = [0] * self.n
        while active:
            v = active.popleft()
            queued[v] = 0
            for edge in self.g[v]:
                u = edge.to
                if edge.cap and h[u] > h[v] + edge.cost:
                    h[u] = h[v] + edge.cost
                    length[u] = length[v] + 1
                    if length[u] >= self.n:
                        raise ValueError("Residual network contains a negative-cost cycle")
                    if not queued[u]:
                        queued[u] = 1
                        active.append(u)
        self._potential = h

    # For distinct vertices s, t, send up to flow_limit more units at minimum
    # cost and return (additional flow, additional cost). None removes the limit.
    def flow(self, s, t, flow_limit=None):
        return self._augment(s, t, flow_limit, False)

    # For distinct s, t and a nonnegative limit or None, augment the network.
    # Return (flow, cost) breakpoints starting at (0, 0) for this call only.
    # Each augmentation costs O(V + E log(E + 1)). Negative reduced costs
    # from newly added edges may require O(V * (V + E)) initialization.
    # Ties may lead to different optimal edge flows.
    def slope(self, s, t, flow_limit=None):
        return self._augment(s, t, flow_limit, True)

    # Collect cost breakpoints only on request. All reduced distances are nonnegative.
    def _augment(self, s, t, flow_limit, curve):
        assert 0 <= s < self.n and 0 <= t < self.n and s != t
        graph = self.g
        if flow_limit is None:
            flow_limit = sum(edge.cap for edge in graph[s])
        assert flow_limit >= 0
        if self._potential is None:
            self._init_potential()
        h = self._potential
        previous = None
        flow = cost = 0
        result = [(0, 0)] if curve else None
        parent = [None] * self.n
        dist = [-1] * self.n
        touched = []

        while flow < flow_limit:
            # Clear discovered vertices, even if the previous search ended early.
            for u in touched:
                dist[u] = -1
            touched.clear()
            touched.append(s)
            dist[s] = 0
            queue = []
            same = [s]
            settled = []
            # Zero reduced costs stay at the current minimum distance.
            while same or queue:
                if same:
                    v = same.pop()
                    value = dist[v]
                else:
                    value, v = heapq.heappop(queue)
                    if value != dist[v]:
                        continue
                settled.append(v)
                if v == t:
                    break
                base = value + h[v]
                for edge in graph[v]:
                    if not edge.cap:
                        continue
                    u = edge.to
                    cand = base + edge.cost - h[u]
                    if dist[u] < 0 or cand < dist[u]:
                        if dist[u] < 0:
                            touched.append(u)
                        dist[u] = cand
                        parent[u] = edge
                        if cand == value:
                            same.append(u)
                        else:
                            heapq.heappush(queue, (cand, u))
            else:
                break

            for v in settled:
                h[v] += dist[v] - dist[t]
            push = flow_limit - flow
            v = t
            while v != s:
                edge = parent[v]
                push = min(push, edge.cap)
                v = graph[v][edge.rev].to
            v = t
            while v != s:
                edge = parent[v]
                reverse = graph[v][edge.rev]
                edge.cap -= push
                reverse.cap += push
                v = reverse.to
            unit_cost = h[t] - h[s]
            flow += push
            cost += push * unit_cost
            if curve:
                if previous == unit_cost:
                    result.pop()
                result.append((flow, cost))
                previous = unit_cost
        return result if curve else (flow, cost)
