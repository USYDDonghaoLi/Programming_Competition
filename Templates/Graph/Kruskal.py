"""Kruskal minimum spanning tree for an undirected edge list."""


class UnionFind:
    # Allocate n singleton components for indices 0..n-1.
    def __init__(self, n: int):
        self.parent = list(range(n))
        self.size = [1] * n
        self.n = n
        self.setCount = n

    # Return the representative of x using path halving.
    def Find(self, x: int) -> int:
        parent = self.parent
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    # Merge components by size and return whether the edge connects distinct sets.
    def Union(self, x: int, y: int) -> bool:
        x, y = self.Find(x), self.Find(y)
        if x == y:
            return False
        if self.size[x] > self.size[y]:
            x, y = y, x
        self.parent[x] = y
        self.size[y] += self.size[x]
        self.setCount -= 1
        return True

    # Return whether valid indices x and y have the same representative.
    def connected(self, x: int, y: int) -> bool:
        return self.Find(x) == self.Find(y)


_KruskalDSU = UnionFind


# Pass n and (u, v, weight) edges, indexed 0..n-1 or 1..n with one_based=True.
# Return (weight, chosen_edges) or None if disconnected in O(n + m log(m+1)).
def kruskal(n: int, edges, one_based: bool = False, *, radix=None):
    if n <= 1:
        return 0, []
    uf = _KruskalDSU(n + int(one_based))
    chosen = []
    total = 0
    for u, v, weight in _cp_weight_order(edges, False, radix):
        if uf.Union(u, v):
            chosen.append((u, v, weight))
            total += weight
            if len(chosen) == n - 1:
                return total, chosen
    return None


# Call explicitly to read n, m and m one-based edges and print the MST weight or "orz".
def solve():
    from sys import stdin
    read = getattr(stdin, "buffer", stdin).readline
    n, m = map(int, read().split())
    edges = (tuple(map(int, read().split())) for _ in range(m))
    result = kruskal(n, edges, one_based=True)
    print("orz" if result is None else result[0])


# Locally embedded so a copied snippet needs no sibling files.
from sys import implementation as _sort_runtime, maxsize as _sort_max


# Stable ID order for a sequence of numeric keys. radix=None selects the
# PyPy fast path for large bounded integers. False always uses comparison.
# True also permits small radix batches. Wide or noninteger keys fall back.
def _cp_integer_order(keys, *, reverse=False, radix=None):
    n = len(keys)
    if radix is False or (radix is None and (n < 32768 or _sort_runtime.name != "pypy")):
        return sorted(range(n), key=keys.__getitem__, reverse=reverse)
    if not n:
        return []
    lo = hi = prev = keys[0]
    ordered = True
    for x in keys:
        if type(x) is not int or x < -_sort_max - 1 or x > _sort_max:
            return sorted(range(n), key=keys.__getitem__, reverse=reverse)
        if (x > prev if reverse else x < prev):
            ordered = False
        if x < lo:
            lo = x
        if x > hi:
            hi = x
        prev = x
    if ordered:
        return list(range(n))
    if hi - lo > _sort_max:
        return sorted(range(n), key=keys.__getitem__, reverse=reverse)
    if reverse:
        keys = [hi - x for x in keys]
    elif lo < 0:
        keys = [x - lo for x in keys]
    order = list(range(n))
    work = [0] * n
    # Constant digits cannot change a stable ordering.
    limit = hi - lo if reverse or lo < 0 else hi
    for shift in range(0, limit.bit_length(), 10):
        freq = [0] * 1024
        for x in keys:
            freq[(x >> shift) & 1023] += 1
        if freq[(keys[0] >> shift) & 1023] == n:
            continue
        start = 0
        for j, count in enumerate(freq):
            freq[j] = start
            start += count
        for i in order:
            digit = (keys[i] >> shift) & 1023
            work[freq[digit]] = i
            freq[digit] += 1
        order, work = work, order
    return order


# Keep comparison sorting for small inputs or general weights. Materialize
# each edge once so one-shot edge iterators also work with the integer path.
def _cp_weight_order(edges, reverse, radix):
    if not isinstance(edges, (list, tuple)):
        edges = list(edges)
    if radix is False or (radix is None and (len(edges) < 32768 or _sort_runtime.name != "pypy")):
        return sorted(edges, key=lambda edge: edge[2], reverse=reverse)
    order = _cp_integer_order([edge[2] for edge in edges], reverse=reverse, radix=True)
    return (edges[i] for i in order)
