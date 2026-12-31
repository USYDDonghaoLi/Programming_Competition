from array import array as _bit_array


class fenwick_tree:
    # Pass N >= 0 to allocate N zeroes in O(N) time and space.
    # narrow=True requires signed 32-bit entries and internal partial sums.
    def __init__(self, N, *, narrow=False):
        assert N >= 0
        self.n = N
        self.data = (_bit_array("i", [0]) if narrow else [0]) * N

    # Copy numeric values from an iterable and build all partial sums in O(n).
    @classmethod
    def from_values(cls, values, *, narrow=False):
        tree = cls(0)
        data = tree.data = _bit_array("i", values) if narrow else list(values)
        n = tree.n = len(data)
        for i in range(n):
            parent = i | (i + 1)
            if parent < n:
                data[parent] += data[i]
        return tree

    # Add x at zero-based position p in [0, n) in O(log n).
    def add(self, p, x):
        if not 0 <= p < self.n:
            raise IndexError("Fenwick index out of range")
        p += 1
        while p <= self.n:
            self.data[p - 1] += x
            p += p & -p

    # Return the sum over [l, r) for 0 <= l <= r <= n in O(log n).
    def sum(self, l, r):
        assert 0 <= l <= r <= self.n
        return self.sum0(r) - self.sum0(l)

    # Return the sum over [0, r) for 0 <= r <= n in O(log n).
    def sum0(self, r):
        assert 0 <= r <= self.n
        total = 0
        while r > 0:
            total += self.data[r - 1]
            r &= r - 1
        return total
