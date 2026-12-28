"""Static functional graphs with cycle decomposition and synchronized walks."""


class FunctionalGraph:
    # Pass the unique successor of each vertex in [0,n). Self-loops are allowed.
    # depth[u] is distance to entry[u] on cycles[component[u]]. Preprocessing
    # costs O(n log(D+2)) time and space for maximum tail length D.
    def __init__(self, successor):
        nxt = self.successor = list(successor)
        n = len(nxt)
        indegree = [0] * n
        for v in nxt:
            if not 0 <= v < n:
                raise IndexError("Invalid successor")
            indegree[v] += 1
        order = [u for u in range(n) if not indegree[u]]
        for u in order:
            v = nxt[u]
            indegree[v] -= 1
            if not indegree[v]:
                order.append(v)
        cycles = self.cycles = []
        component = self.component = [-1] * n
        entry = self.entry = [-1] * n
        position = self.position = [0] * n
        depth = self.depth = [0] * n
        for u in range(n):
            if not indegree[u] or component[u] >= 0:
                continue
            cycle = []
            while component[u] < 0:
                component[u] = len(cycles)
                entry[u] = u
                position[u] = len(cycle)
                cycle.append(u)
                u = nxt[u]
            cycles.append(cycle)
        height = 0
        for u in reversed(order):
            v = nxt[u]
            component[u] = component[v]
            entry[u] = entry[v]
            position[u] = position[v]
            depth[u] = depth[v] + 1
            height = max(height, depth[u])
        self._intervals = None
        self._up = [nxt]
        for _ in range(1, height.bit_length()):
            nxt = [nxt[v] for v in nxt]
            self._up.append(nxt)

    # Follow k >= 0 edges. Use at most O(log(D+2)) jumps before entering
    # a cycle and a single modular index if the walk reaches a cycle.
    def jump(self, u, k):
        if k < 0:
            raise ValueError("Negative jump length")
        if k >= self.depth[u]:
            cycle = self.cycles[self.component[u]]
            return cycle[(self.position[u] + k - self.depth[u]) % len(cycle)]
        while k:
            i = k.bit_length() - 1
            u = self._up[i][u]
            k ^= 1 << i
        return u

    # Optional O(n) reverse-forest intervals for O(1) distance queries.
    # Pass False to release the two index arrays. Jump tables stay unchanged.
    def prepare_distances(self, enabled=True):
        if not enabled:
            self._intervals = None
            return
        if self._intervals is not None:
            return
        n = len(self.depth)
        head, link = [-1] * n, [-1] * n
        stack = []
        for u, p in enumerate(self.successor):
            if self.depth[u]:
                link[u], head[p] = head[p], u
            else:
                stack.append(u)
        tin, end = [0] * n, [0] * n
        pos = 0
        while stack:
            u = stack.pop()
            if u < 0:
                end[~u] = pos
                continue
            tin[u] = pos
            pos += 1
            stack.append(~u)
            v = head[u]
            while v >= 0:
                stack.append(v)
                v = link[v]
        self._intervals = tin, end

    # Minimum steps from u to v, or -1 if unreachable. O(1) after
    # prepare_distances(), O(log(D+2)) otherwise.
    def distance(self, u, v):
        if self.component[u] != self.component[v]:
            return -1
        if not self.depth[v]:
            cycle = self.cycles[self.component[u]]
            return self.depth[u] + (self.position[v] - self.position[u]) % len(cycle)
        steps = self.depth[u] - self.depth[v]
        if self._intervals is not None:
            tin, end = self._intervals
            return steps if tin[v] <= tin[u] < end[v] else -1
        return steps if steps >= 0 and self.jump(u, steps) == v else -1

    # First time two walkers coincide when both advance once per step, or -1.
    # Time zero counts. O(log(D+2)).
    def meeting_time(self, u, v):
        if u == v:
            return 0
        if self.component[u] != self.component[v]:
            return -1
        if self.depth[u] != self.depth[v]:
            t = max(self.depth[u], self.depth[v])
            return t if self.jump(u, t) == self.jump(v, t) else -1
        if self.entry[u] != self.entry[v]:
            return -1
        t = 0
        for i in range(len(self._up)-1, -1, -1):
            row = self._up[i]
            if row[u] != row[v]:
                u, v = row[u], row[v]
                t += 1 << i
        return t + 1
