"""Solve difference constraints by queue-based Bellman-Ford."""

from collections import defaultdict, deque


class differenceconstraint:
    # Create variables x[1..n] with x[i] <= w using a fixed source x[0] = 0.
    # Pass dag=True to try topological relaxation first when calling go().
    def __init__(self, n, w=0, *, dag=False) -> None:
        self.n = n
        self._dag = dag
        self.graph = defaultdict(list)
        self.graph[0] = [(i, w) for i in range(1, n + 1)]
        self.dist = [float("inf")] * (n + 1)
        self.in_queue = [False] * (n + 1)
        self.cnt = [0] * (n + 1)

    # Encode x[TO] - x[FROM] <= w as a directed edge in O(1).
    def add(self, FROM, TO, w):
        self.graph[FROM].append((TO, w))

    # Run from vertex s with n variables. Return False on a reachable negative cycle.
    def SPFA(self, s, n):
        self.dist = [float("inf")] * (n + 1)
        self.in_queue = [False] * (n + 1)
        self.cnt = [0] * (n + 1)
        self.dist[s] = 0
        self.in_queue[s] = True
        queue = deque([s])
        while queue:
            u = queue.popleft()
            self.in_queue[u] = False
            for v, weight in self.graph[u]:
                candidate = self.dist[u] + weight
                if candidate < self.dist[v]:
                    self.dist[v] = candidate
                    self.cnt[v] = self.cnt[u] + 1
                    if self.cnt[v] > n:
                        return False
                    if not self.in_queue[v]:
                        self.in_queue[v] = True
                        queue.append(v)
        return True

    # Solve an acyclic constraint graph in O(n+m). Return False for a cycle
    # so go() can distinguish feasible cycles from negative cycles with SPFA.
    def _solve_dag(self):
        size = self.n + 1
        indegree = [0] * size
        graph = self.graph
        for row in graph.values():
            for v, _ in row:
                indegree[v] += 1
        # Every variable is reachable via a direct bound from vertex zero.
        if indegree[0]:
            return False
        order = [0]
        dist = [float("inf")] * size
        length = [0] * size
        dist[0] = 0
        for u in order:
            for v, w in graph.get(u, ()):
                candidate = dist[u] + w
                if candidate < dist[v]:
                    dist[v] = candidate
                    length[v] = length[u] + 1
                indegree[v] -= 1
                if not indegree[v]:
                    order.append(v)
        if len(order) != size:
            return False
        self.dist, self.cnt = dist, length
        self.in_queue = [False] * size
        return True

    # After all adds, return feasibility and store the largest solution in dist[1:].
    # With dag=True, solve DAGs in O(n+m). Cyclic graphs still use O(n(n+m)) worst case.
    def go(self):
        if self._dag and self._solve_dag():
            return True
        return self.SPFA(0, self.n)
