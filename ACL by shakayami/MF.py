from collections import deque


class _MFArc:
    __slots__ = ("to", "rev", "cap")

    # Store a residual arc whose reverse is at g[to][rev].
    def __init__(self, to, rev, cap):
        self.to = to
        self.rev = rev
        self.cap = cap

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


class mf_graph:
    # Pass N >= 0 to build an empty directed network on vertices [0, N) in O(N).
    # Set shared=True to combine long common path prefixes during augmentation.
    def __init__(self, N, shared=False):
        self._shared = shared
        assert N >= 0
        self.n = N
        self.g = [[] for _ in range(N)]
        self.pos = []

    # Append From -> To with integer cap >= 0. Return its zero-based ID in amortized O(1).
    def add_edge(self, From, To, cap):
        assert 0 <= From < self.n and 0 <= To < self.n and cap >= 0
        index = len(self.g[From])
        reverse = len(self.g[To]) + (From == To)
        self.pos.append((From, index))
        self.g[From].append(_MFArc(To, reverse, cap))
        self.g[To].append(_MFArc(From, index, 0))
        return len(self.pos) - 1

    # Pass a valid edge ID to get a snapshot of its endpoints, capacity and flow in O(1).
    def get_edge(self, i):
        assert 0 <= i < len(self.pos)
        src, index = self.pos[i]
        edge = self.g[src][index]
        flow = self.g[edge.to][edge.rev].cap
        return {"from": src, "to": edge.to, "cap": edge.cap + flow, "flow": flow}

    # Return snapshots of all original edges in insertion order in O(E).
    def edges(self):
        return [self.get_edge(i) for i in range(len(self.pos))]

    # Set edge i to 0 <= new_flow <= new_cap in O(1). Keep flow conservation
    # at internal vertices when changing several edges before another flow call.
    def change_edge(self, i, new_cap, new_flow):
        assert 0 <= i < len(self.pos) and 0 <= new_flow <= new_cap
        src, index = self.pos[i]
        edge = self.g[src][index]
        edge.cap = new_cap - new_flow
        self.g[edge.to][edge.rev].cap = new_flow

    # Reset flow to zero in O(E) while preserving all edge IDs and capacities.
    def reset_flow(self):
        for u, index in self.pos:
            edge = self.g[u][index]
            reverse = self.g[edge.to][edge.rev]
            edge.cap += reverse.cap
            reverse.cap = 0

    # Send one blocking flow iteratively, merging updates along common prefixes.
    # Store the outstanding request at each parent until its child returns.
    def _shared_block(self, s, t, limit, level, cursor):
        graph = self.g
        if limit == float("inf"):
            limit = sum(edge.cap for edge in graph[s])
        remaining = limit
        path = []
        u = s
        while True:
            if u == t:
                remaining = 0
            elif remaining > 0:
                row = graph[u]
                i = cursor[u]
                while i < len(row):
                    edge = row[i]
                    if edge.cap and level[edge.to] == level[u] + 1:
                        break
                    i += 1
                cursor[u] = i
                if i < len(row):
                    path.append((u, edge, remaining))
                    remaining = min(remaining, edge.cap)
                    u = edge.to
                    continue
                level[u] = -1
            if not path:
                return limit - remaining
            # No deeper vertex can use this incoming arc in the level graph.
            u, edge, parent = path.pop()
            sent = min(parent, edge.cap) - remaining
            remaining = parent - sent
            edge.cap -= sent
            graph[edge.to][edge.rev].cap += sent

    # For distinct vertices s, t, send and return up to flow_limit additional units.
    # None removes the limit. Iterative Dinic mutates residual capacities in O(V^2 E).
    def flow(self, s, t, flow_limit=None):
        assert 0 <= s < self.n and 0 <= t < self.n and s != t
        graph = self.g
        if flow_limit is None:
            flow_limit = sum(edge.cap for edge in graph[s])
        assert flow_limit >= 0
        total = 0
        while total < flow_limit:
            level = [-1] * self.n
            level[s] = 0
            queue = deque([s])
            while queue and level[t] == -1:
                v = queue.popleft()
                for edge in graph[v]:
                    u = edge.to
                    if edge.cap and level[u] == -1:
                        level[u] = level[v] + 1
                        queue.append(u)
            if level[t] == -1:
                break

            # Cursors advance monotonically until the next BFS.
            cursor = [0] * self.n
            if self._shared:
                remaining = flow_limit if flow_limit == float("inf") else flow_limit - total
                total += self._shared_block(s, t, remaining, level, cursor)
                continue
            path = [s]
            while path and total < flow_limit:
                v = path[-1]
                if v == t:
                    push = flow_limit - total
                    path.pop()
                    for u in path:
                        push = min(push, graph[u][cursor[u]].cap)
                    for u in path:
                        edge = graph[u][cursor[u]]
                        edge.cap -= push
                        graph[edge.to][edge.rev].cap += push
                    total += push
                    path = [s]
                    continue
                while cursor[v] < len(graph[v]):
                    edge = graph[v][cursor[v]]
                    u = edge.to
                    if edge.cap and level[u] == level[v] + 1:
                        path.append(u)
                        break
                    cursor[v] += 1
                else:
                    level[v] = -1
                    path.pop()
        return total

    # Return residual reachability from s in O(V + E). After unrestricted
    # flow(s, t), True marks the source side of a minimum cut.
    def min_cut(self, s):
        assert 0 <= s < self.n
        seen = [False] * self.n
        seen[s] = True
        queue = deque([s])
        while queue:
            v = queue.popleft()
            for edge in self.g[v]:
                u = edge.to
                if edge.cap and not seen[u]:
                    seen[u] = True
                    queue.append(u)
        return seen
