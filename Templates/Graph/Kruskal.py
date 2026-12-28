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
def kruskal(n: int, edges, one_based: bool = False):
    if n <= 1:
        return 0, []
    uf = _KruskalDSU(n + int(one_based))
    chosen = []
    total = 0
    for u, v, weight in sorted(edges, key=lambda edge: edge[2]):
        if uf.Union(u, v):
            chosen.append((u, v, weight))
            total += weight
            if len(chosen) == n - 1:
                return total, chosen
    return None


# Call explicitly to read n, m and m one-based edges and print the MST weight or "orz".
def solve():
    n, m = map(int, input().split())
    edges = (tuple(map(int, input().split())) for _ in range(m))
    result = kruskal(n, edges, one_based=True)
    print("orz" if result is None else result[0])
