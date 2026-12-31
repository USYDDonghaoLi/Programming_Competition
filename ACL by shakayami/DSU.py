from array import array as _dsu_array


class dsu:
    # Pass N >= 0 to create N singleton sets numbered 0 through N - 1 in O(N).
    # Set narrow=True to store parent indices and negative sizes in 32 bits.
    def __init__(self, N, *, narrow=False):
        assert N >= 0
        self.n = N
        if narrow and N > 0x7fffffff:
            raise OverflowError("Too many elements for compact indices")
        self.parent_or_size = (_dsu_array("i", [-1]) if narrow else [-1]) * N

    # Unite the sets of valid indices a and b and return their leader in amortized O(alpha(n)).
    def merge(self, a, b):
        x, y = self.leader(a), self.leader(b)
        if x == y:
            return x
        parent = self.parent_or_size
        if parent[x] > parent[y]:
            x, y = y, x
        parent[x] += parent[y]
        parent[y] = x
        return x

    # Return whether zero-based indices a and b share a set in amortized O(alpha(n)).
    def same(self, a, b):
        return self.leader(a) == self.leader(b)

    # Pass 0 <= a < n to find its representative with path halving in amortized O(alpha(n)).
    def leader(self, a):
        assert 0 <= a < self.n
        parent = self.parent_or_size
        while parent[a] >= 0:
            p = parent[a]
            if parent[p] < 0:
                return p
            parent[a] = parent[p]
            a = parent[a]
        return a

    # Return the size of the set containing 0 <= a < n in amortized O(alpha(n)).
    def size(self, a):
        return -self.parent_or_size[self.leader(a)]

    # Call on any DSU to list sets by leader, with members in increasing order.
    def groups(self):
        result = [None] * self.n
        for i in range(self.n):
            root = self.leader(i)
            if result[root] is None:
                result[root] = []
            result[root].append(i)
        return [group for group in result if group is not None]
