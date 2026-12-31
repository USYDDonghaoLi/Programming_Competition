"""Union by size with snapshots for offline dynamic connectivity."""

from array import array as _uf_array


class RollbackUnionFind:
    # Create n singletons indexed 0..n-1 with empty history in O(n) time and space.
    # Set narrow=True to store only component indices and sizes in 32 bits.
    def __init__(self, n: int, *, narrow=False):
        if n < 0:
            raise ValueError("The number of elements must be nonnegative")
        if narrow and n > 0x7fffffff:
            raise OverflowError("Too many elements for compact indices")
        self.parent = _uf_array("i", range(n)) if narrow else list(range(n))
        self.size = (_uf_array("i", [1]) if narrow else [1]) * n
        self.component_count = n
        self._history = _uf_array("i") if narrow else []

    # Return x's root in O(log n). Avoid path compression so reads need no undo log.
    def find(self, x: int) -> int:
        while self.parent[x] != x:
            x = self.parent[x]
        return x

    # Merge the components of x and y in O(log n). Only successful merges return
    # True and add an entry to the history.
    def union(self, x: int, y: int) -> bool:
        a, b = self.find(x), self.find(y)
        if a == b:
            return False
        if self.size[a] < self.size[b]:
            a, b = b, a
        self._history.append(b)
        self.parent[b] = a
        self.size[a] += self.size[b]
        self.component_count -= 1
        return True

    # Return the current history length in O(1). Save it before a batch of unions.
    def snapshot(self) -> int:
        return len(self._history)

    # Restore a snapshot on the current history branch in O(k) for k undone merges.
    # Discard tokens from abandoned branches. Pass 0 to restore all singletons.
    def rollback(self, token: int) -> None:
        if not 0 <= token <= len(self._history):
            raise ValueError("Snapshot outside the current history")
        while len(self._history) > token:
            # Later merges have been undone, so the immediate parent is the old root.
            b = self._history.pop()
            a = self.parent[b]
            self.parent[b] = b
            self.size[a] -= self.size[b]
            self.component_count += 1

    # Return whether x and y currently have the same representative in O(log n).
    def is_connected(self, x: int, y: int) -> bool:
        return self.find(x) == self.find(y)

    # Return the size of x's current component in O(log n).
    def get_component_size(self, x: int) -> int:
        return self.size[self.find(x)]
