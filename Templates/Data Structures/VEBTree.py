"""Sparse van Emde Boas set. Expected O(log log U) updates and searches
for word-sized keys in [0, U), using dictionaries for nonempty clusters.
"""


class VEBTree:
    __slots__ = ("summary", "MIN", "MAX", "size", "u", "divisor", "cluster")

    # Create an empty set for size-bit keys. The universe can be reset with build(size).
    def __init__(self, size=1) -> None:
        self.build(size)

    # Reset to [0, 2**size) for size >= 0. Allocate clusters only on insertion.
    def build(self, size: int) -> None:
        if size < 0:
            raise ValueError("Bit width must be nonnegative")
        self.size = size
        self.u = 1 << size
        self.divisor = 1 << (size // 2)
        self.MIN = self.MAX = -1
        self.summary = None
        self.cluster = {}

    # Return the cluster index of an in-range key.
    def _high(self, x: int) -> int:
        return x // self.divisor

    # Return the offset of an in-range key inside its cluster.
    def _low(self, x: int) -> int:
        return x % self.divisor

    # Reconstruct the key from cluster x and offset y.
    def _index(self, x: int, y: int) -> int:
        return x * self.divisor + y

    # Return the minimum key in O(1), or -1 for an empty set.
    def minimum(self) -> int:
        return self.MIN

    # Return the maximum key in O(1), or -1 for an empty set.
    def maximum(self) -> int:
        return self.MAX

    # Return whether integer x is present. Out-of-range keys are absent.
    def member(self, x: int) -> bool:
        if self.MIN == -1 or not self.MIN <= x <= self.MAX:
            return False
        if x == self.MIN or x == self.MAX:
            return True
        child = self.cluster.get(self._high(x))
        return child is not None and child.member(self._low(x))

    # Return the smallest stored key strictly greater than x, or -1 if absent.
    def successor(self, x: int) -> int:
        if self.MIN == -1 or x >= self.MAX:
            return -1
        if x < self.MIN:
            return self.MIN
        if self.u <= 2:
            return self.MAX
        high, low = divmod(x, self.divisor)
        child = self.cluster.get(high)
        if child is not None and low < child.MAX:
            return self._index(high, child.successor(low))
        nxt = self.summary.successor(high)
        return self._index(nxt, self.cluster[nxt].MIN)

    # Return the largest stored key strictly less than x, or -1 if absent.
    def predecessor(self, x: int) -> int:
        if self.MIN == -1 or x <= self.MIN:
            return -1
        if x > self.MAX:
            return self.MAX
        if self.u <= 2:
            return self.MIN
        high, low = divmod(x, self.divisor)
        child = self.cluster.get(high)
        if child is not None and low > child.MIN:
            return self._index(high, child.predecessor(low))
        prev = self.summary.predecessor(high)
        return self.MIN if prev == -1 else self._index(prev, self.cluster[prev].MAX)

    # Insert a key in [0, 2**size). Ignore duplicates.
    def insert(self, x: int) -> None:
        if not 0 <= x < self.u:
            raise ValueError("Key outside the universe")
        if x == self.MIN or x == self.MAX:
            return
        if self.MIN == -1:
            self.MIN = self.MAX = x
            return
        if x < self.MIN:
            self.MIN, x = x, self.MIN
        if self.u > 2:
            high, low = divmod(x, self.divisor)
            if high not in self.cluster:
                if self.summary is None:
                    self.summary = VEBTree((self.size + 1) // 2)
                self.summary.insert(high)
                self.cluster[high] = VEBTree(self.size // 2)
            self.cluster[high].insert(low)
        if x > self.MAX:
            self.MAX = x

    # Remove x if present and release any cluster that becomes empty.
    def delete(self, x: int) -> None:
        if self.MIN == -1 or not self.MIN <= x <= self.MAX:
            return
        if self.MIN == self.MAX:
            self.MIN = self.MAX = -1
            return
        if self.u <= 2:
            self.MAX = self.MIN = 1 - x
            return
        if x == self.MIN:
            first = self.summary.MIN
            self.MIN = x = self._index(first, self.cluster[first].MIN)
        high, low = divmod(x, self.divisor)
        child = self.cluster.get(high)
        if child is None:
            return
        child.delete(low)
        if child.MIN == -1:
            del self.cluster[high]
            self.summary.delete(high)
            if not self.cluster:
                self.summary = None
                self.MAX = self.MIN
                return
        if x == self.MAX:
            last = self.summary.MAX
            self.MAX = self._index(last, self.cluster[last].MAX)
