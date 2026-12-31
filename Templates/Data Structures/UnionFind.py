"""Disjoint sets with union by size and path halving."""

from array import array as _uf_array
from collections import defaultdict


class UnionFind:
    # Allocate n singleton sets for indices 0..n-1 in O(n) time and space.
    # Set narrow=True to store only component indices and sizes in 32 bits.
    def __init__(self, n: int, *, narrow=False):
        if narrow and n > 0x7fffffff:
            raise OverflowError("Too many elements for compact indices")
        self.parent = _uf_array("i", range(n)) if narrow else list(range(n))
        self.size = (_uf_array("i", [1]) if narrow else [1]) * n
        self.n = n
        self.component_count = n

    # Return the representative of x and shorten its path in amortized O(alpha(n)).
    def find(self, x: int) -> int:
        parent = self.parent
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    # Merge the sets of x and y and report whether they differed, amortized O(alpha(n)).
    def union(self, x: int, y: int) -> bool:
        x, y = self.find(x), self.find(y)
        if x == y:
            return False
        if self.size[x] < self.size[y]:
            x, y = y, x
        self.parent[y] = x
        self.size[x] += self.size[y]
        self.component_count -= 1
        return True

    Find = find
    Union = union

    # Return whether x and y currently belong to the same set.
    def is_connected(self, x: int, y: int) -> bool:
        return self.find(x) == self.find(y)

    # Return the number of elements in the set containing x.
    def get_component_size(self, x: int) -> int:
        return self.size[self.find(x)]

    # Scan all indices and list the members of x's set in increasing order.
    def get_members(self, x: int) -> list:
        root = self.find(x)
        return [i for i in range(self.n) if self.find(i) == root]

    # List current representatives in index order in O(n).
    def get_roots(self) -> list:
        return [i for i, parent in enumerate(self.parent) if i == parent]

    # Return the current number of sets in O(1).
    def get_component_count(self) -> int:
        return self.component_count

    # Group all elements by representative in O(n alpha(n)) amortized time.
    def get_all_components(self) -> dict:
        components = defaultdict(list)
        for element in range(self.n):
            components[self.find(element)].append(element)
        return dict(components)
