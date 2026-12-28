class SegTree:
    __slots__ = ("n", "op", "e", "log", "size", "leaves", "cut", "d")

    # Pass a sequence V, an associative binary OP and its identity value E.
    # Build in O(n) assuming constant-time, non-mutating operations.
    # Set compact=True to store exactly 2n values, including for non-power-of-two n.
    def __init__(self, V, OP, E, *, compact=False):
        self.n = len(V)
        self.op = OP
        self.e = E
        self.log = (max(1, self.n) - 1).bit_length()
        self.size = 1 << self.log
        self.leaves = self.n if compact else self.size
        self.cut = 2 * self.leaves - self.size
        self.d = [E] * (2 * self.leaves)
        # Short leaves occupy the previous level after the last internal node.
        if self.leaves == self.size:
            self.d[self.size : self.size + self.n] = V
        else:
            for i, value in enumerate(V):
                self.d[self.size + i if i < self.cut else self.leaves + i - self.cut] = value
        for k in range(self.leaves - 1, 0, -1):
            self.update(k)

    # Map a sequence boundary to a virtual complete bottom row in O(1).
    def _boundary(self, i):
        return self.size + (i if i <= self.cut else 2 * i - self.cut)

    # Map a physical leaf position back to its logical index.
    def _position(self, p):
        return p - self.size if p >= self.size else p - self.size + self.leaves

    # Find the first matching element in [l, r) in O(log n), or return -1.
    # For nonempty blocks, match(op(a, b)) must equal match(a) or match(b).
    def find_first(self, l, r, match):
        return self._find(l, r, match, False)

    # Find the last matching element in [l, r) in O(log n) with the same predicate.
    def find_last(self, l, r, match):
        return self._find(l, r, match, True)

    # Select the nearest matching block from either end and descend to one leaf.
    def _find(self, l, r, match, last):
        assert 0 <= l <= r <= self.n
        if l == r:
            return -1
        l, r = self._boundary(l), self._boundary(r)
        p = -1
        while l < r:
            if l & 1:
                if match(self.d[l]):
                    p = l
                    if not last:
                        break
                l += 1
            if r & 1:
                r -= 1
                if match(self.d[r]):
                    p = r
                    if last:
                        break
            l >>= 1
            r >>= 1
        if p == -1:
            return -1
        while p < self.leaves:
            p = 2 * p + last
            if not match(self.d[p]):
                p ^= 1
        return self._position(p)

    # Assign x to position 0 <= p < n and rebuild its path in O(log n).
    def set(self, p, x):
        assert 0 <= p < self.n
        p = self._boundary(p)
        if p >= 2 * self.leaves:
            p >>= 1
        self.d[p] = x
        while p > 1:
            p >>= 1
            self.update(p)

    # Return the element at 0 <= p < n in O(1).
    def get(self, p):
        assert 0 <= p < self.n
        p = self._boundary(p)
        return self.d[p >> 1 if p >= 2 * self.leaves else p]

    # Fold [l, r) from left to right for 0 <= l <= r <= n in O(log n).
    def prod(self, l, r):
        assert 0 <= l <= r <= self.n
        l = self._boundary(l)
        r = self._boundary(r)
        left = right = self.e
        while l < r:
            if l & 1:
                left = self.op(left, self.d[l])
                l += 1
            if r & 1:
                r -= 1
                right = self.op(self.d[r], right)
            l >>= 1
            r >>= 1
        return self.op(left, right)

    # Return the fold of the full array, or E if empty, in O(1).
    def all_prod(self):
        return self.d[1] if self.n else self.e

    # Given 0 <= l <= n and monotone f accepting E, find the largest r
    # such that f(prod(l, r)) holds in O(log n).
    def max_right(self, l, f):
        assert 0 <= l <= self.n and f(self.e)
        if l == self.n:
            return self.n
        l = self._boundary(l)
        acc = self.e
        while True:
            while l % 2 == 0:
                l >>= 1
            candidate = self.op(acc, self.d[l])
            if not f(candidate):
                while l < self.leaves:
                    l *= 2
                    candidate = self.op(acc, self.d[l])
                    if f(candidate):
                        acc = candidate
                        l += 1
                return self._position(l)
            acc = candidate
            l += 1
            if l & -l == l:
                return self.n

    # Given 0 <= r <= n and monotone f accepting E, find the smallest l
    # such that f(prod(l, r)) holds in O(log n).
    def min_left(self, r, f):
        assert 0 <= r <= self.n and f(self.e)
        if r == 0:
            return 0
        r = self._boundary(r)
        acc = self.e
        while True:
            r -= 1
            while r > 1 and r % 2:
                r >>= 1
            candidate = self.op(self.d[r], acc)
            if not f(candidate):
                while r < self.leaves:
                    r = 2 * r + 1
                    candidate = self.op(self.d[r], acc)
                    if f(candidate):
                        acc = candidate
                        r -= 1
                return self._position(r) + 1
            acc = candidate
            if r & -r == r:
                return 0

    # Recompute internal node 1 <= k < leaves from its two children in O(1).
    def update(self, k):
        self.d[k] = self.op(self.d[2 * k], self.d[2 * k + 1])

    # Use str(tree) to render the n logical leaves in index order.
    def __str__(self):
        return str([self.get(i) for i in range(self.n)])
