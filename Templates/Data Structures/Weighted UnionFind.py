"""Disjoint sets with additive constraints on integer potentials."""

from array import array as _uf_array


class WeightedUnionFind:
    # Create n singletons indexed 0..n-1 in O(n). Set a positive integer mod
    # for congruences or leave it unset for exact differences.
    # Set narrow=True to store only component indices and sizes in 32 bits.
    def __init__(self, n: int, mod=None, *, narrow=False):
        if n < 0:
            raise ValueError("The number of elements must be nonnegative")
        if mod is not None and mod <= 0:
            raise ValueError("The modulus must be positive")
        self.mod = mod
        if narrow and n > 0x7fffffff:
            raise OverflowError("Too many elements for compact indices")
        self.parent = _uf_array("i", range(n)) if narrow else list(range(n))
        self.size = (_uf_array("i", [1]) if narrow else [1]) * n
        self.component_count = n
        # Each entry stores potential[x] - potential[parent[x]].
        self._delta = [0] * n

    # Return x's root and compress its path, preserving offsets in amortized O(alpha(n)).
    def find(self, x: int) -> int:
        parent = self.parent
        root = parent[x]
        if parent[root] == root:
            return root
        delta = self._delta
        total = delta[x]
        while parent[root] != root:
            total += delta[root]
            root = parent[root]
        # The last edge already stores a normalized difference to the root.
        while parent[x] != root:
            next_node = parent[x]
            offset = delta[x]
            parent[x] = root
            delta[x] = total if self.mod is None else total % self.mod
            total -= offset
            x = next_node
        return root

    # Require potential[y] - potential[x] = weight, modulo mod if set.
    # Return True for new or repeated consistent equations. Reject contradictions
    # with False while keeping all earlier constraints. Amortized O(alpha(n)).
    def union(self, x: int, y: int, weight: int) -> bool:
        a, b = self.find(x), self.find(y)
        # Infer potential[b] - potential[a] from each endpoint's root offset.
        gap = weight + self._delta[x] - self._delta[y]
        if a == b:
            return gap == 0 if self.mod is None else gap % self.mod == 0
        if self.size[a] < self.size[b]:
            a, b = b, a
            gap = -gap
        self.parent[b] = a
        self._delta[b] = gap if self.mod is None else gap % self.mod
        self.size[a] += self.size[b]
        self.component_count -= 1
        return True

    # Return potential[y] - potential[x] or None if disconnected in amortized
    # O(alpha(n)). Modular results lie in [0, mod).
    def difference(self, x: int, y: int):
        if self.find(x) != self.find(y):
            return None
        gap = self._delta[y] - self._delta[x]
        # Modular offsets are in [0, mod), so at most one correction is needed.
        return gap if self.mod is None or gap >= 0 else gap + self.mod

    # Return whether the difference between x and y is known in amortized O(alpha(n)).
    def is_connected(self, x: int, y: int) -> bool:
        return self.find(x) == self.find(y)

    # Return the size of x's component in amortized O(alpha(n)).
    def get_component_size(self, x: int) -> int:
        return self.size[self.find(x)]
