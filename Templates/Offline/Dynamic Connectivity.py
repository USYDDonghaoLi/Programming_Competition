"""Offline undirected dynamic connectivity with rollback and duplicate edges."""


class DynamicConnectivity:
    # Start with n isolated vertices. Record events, then call solve() once.
    def __init__(self, n):
        if n < 0:
            raise ValueError("Negative vertex count")
        self.n = n
        self._shift = (n-1).bit_length()
        self._open = {}
        self._closed = []
        self._queries = []

    # Require a zero-based vertex in [0,n).
    def _check(self, v):
        if not 0 <= v < self.n:
            raise IndexError("Invalid vertex")

    # Encode an undirected edge once, with its smaller endpoint first.
    def _key(self, u, v):
        self._check(u)
        self._check(v)
        return (u << self._shift) | v if u <= v else (v << self._shift) | u

    # Insert one copy. Edge lifetimes are measured only at query times.
    def add(self, u, v):
        key = self._key(u, v)
        state = self._open.get(key)
        if state is None:
            self._open[key] = [len(self._queries), 1]
        else:
            state[1] += 1

    # Delete one active copy. Only the final deletion closes the interval.
    def remove(self, u, v):
        key = self._key(u, v)
        state = self._open[key]
        state[1] -= 1
        if not state[1]:
            end = len(self._queries)
            if state[0] < end and u != v:
                self._closed.append((state[0], end, key))
            del self._open[key]

    # Record connectivity of u and v (0 or 1), returning its answer index.
    def same(self, u, v):
        self._check(u)
        self._check(v)
        self._queries.append((u, v))
        return len(self._queries) - 1

    # Record component size of u, returning its answer index.
    def size(self, u):
        self._check(u)
        self._queries.append((u, -1))
        return len(self._queries) - 1

    # Record the number of components, returning its answer index.
    def count(self):
        self._queries.append((-1, -1))
        return len(self._queries) - 1

    # Return answers in query order without changing the event log.
    # For m intervals and q queries, O((m log(q+2)+q) log(n+2)+n) time
    # and O(n+q+m log(q+2)) space. Insertion-only histories use path halving
    # in O(n + (m+q) alpha(n)) time. Rollback never compresses paths.
    def solve(self):
        # No closed interval means edges only accumulate at observable times.
        if not self._closed:
            return self._incremental()
        n, q = self.n, len(self._queries)
        if not q:
            return []
        base = 1 << (q-1).bit_length()
        buckets = [None] * (2*base)

        # Distribute one active interval over its canonical time segments.
        def put(l, r, key):
            l += base
            r += base
            while l < r:
                if l & 1:
                    if buckets[l] is None:
                        buckets[l] = []
                    buckets[l].append(key)
                    l += 1
                if r & 1:
                    r -= 1
                    if buckets[r] is None:
                        buckets[r] = []
                    buckets[r].append(key)
                l >>= 1
                r >>= 1

        for l, r, key in self._closed:
            put(l, r, key)
        for key, (l, _) in self._open.items():
            if l < q:
                put(l, q, key)

        parent = list(range(n))
        sizes = [1] * n
        history = []
        result = [0] * q

        # Follow parents only. Union by size bounds the height by log n.
        def root(u):
            while parent[u] != u:
                u = parent[u]
            return u

        shift = self._shift
        mask = (1 << shift) - 1
        stack = [1]
        while stack:
            node = stack.pop()
            if node < 0:
                token = ~node
                while len(history) > token:
                    v = history.pop()
                    sizes[parent[v]] -= sizes[v]
                    parent[v] = v
                continue
            if buckets[node]:
                stack.append(~len(history))
                for key in buckets[node]:
                    u, v = root(key >> shift), root(key & mask)
                    if u != v:
                        if sizes[u] < sizes[v]:
                            u, v = v, u
                        history.append(v)
                        parent[v] = u
                        sizes[u] += sizes[v]
            if node < base:
                stack.append(2*node+1)
                stack.append(2*node)
            elif node-base < q:
                i = node-base
                u, v = self._queries[i]
                if u < 0:
                    result[i] = n-len(history)
                elif v < 0:
                    result[i] = sizes[root(u)]
                else:
                    result[i] = int(root(u) == root(v))
        return result

    # Replay insertions in dictionary order, which is first-activation order.
    # No rollback is needed. Use path halving and O(n+q) auxiliary space.
    def _incremental(self):
        if not self._queries:
            return []
        parent = [-1] * self.n
        shift = self._shift
        mask = (1 << shift) - 1
        count = self.n
        edges = iter(self._open.items())
        edge = next(edges, None)
        result = []

        # Find a representative and shorten the path in place.
        def root(u):
            while parent[u] >= 0:
                p = parent[u]
                if parent[p] >= 0:
                    parent[u] = parent[p]
                u = p
            return u

        for t, (u, v) in enumerate(self._queries):
            while edge is not None and edge[1][0] <= t:
                key = edge[0]
                x, y = root(key >> shift), root(key & mask)
                if x != y:
                    if parent[x] > parent[y]:
                        x, y = y, x
                    parent[x] += parent[y]
                    parent[y] = x
                    count -= 1
                edge = next(edges, None)
            if u < 0:
                result.append(count)
            elif v < 0:
                result.append(-parent[root(u)])
            else:
                result.append(int(root(u) == root(v)))
        return result
