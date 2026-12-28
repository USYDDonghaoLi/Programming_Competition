class LazySegmentTree:
    __slots__ = ("n", "log", "size", "leaves", "cut", "d", "lz", "e", "op", "mapping", "composition",
                 "identity", "bounds")

    # Build from V, associative OP, identity E, MAPPING(tag, aggregate),
    # COMPOSITION(new, old) applying old then new, and identity tag ID.
    # MAPPING must distribute over OP. Use pure O(1) callbacks for O(n) build.
    # Set bounds=True for MAPPING(tag, aggregate, l, r) using absolute [l, r) coordinates.
    # Set compact=True to store exactly 2n values and n tags, with no padded leaves.
    def __init__(self, V, OP, E, MAPPING, COMPOSITION, ID, *, compact=False, bounds=False):
        self.n = len(V)
        self.log = (max(1, self.n) - 1).bit_length()
        self.size = 1 << self.log
        self.leaves = self.n if compact else self.size
        self.cut = 2 * self.leaves - self.size
        self.d = [E] * (2 * self.leaves)
        self.lz = [ID] * self.leaves
        self.e = E
        self.op = OP
        self.mapping = MAPPING
        self.composition = COMPOSITION
        self.identity = ID
        self.bounds = bounds
        # Short leaves occupy the previous level after the last internal node.
        if self.leaves == self.size:
            self.d[self.size : self.size + self.n] = V
        else:
            for i, value in enumerate(V):
                self.d[self.size + i if i < self.cut else self.leaves + i - self.cut] = value
        for k in range(self.leaves - 1, 0, -1):
            self._update(k)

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
        self._push_range(l, r)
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
            self._push(p)
            p = 2 * p + last
            if not match(self.d[p]):
                p ^= 1
        return self._position(p)

    # Map a virtual bottom-row offset to its logical boundary for position-aware tags.
    def _logical(self, offset):
        return offset if offset <= self.cut else (offset + self.cut) // 2

    # Recompute internal node k from both children after pushing its own tag.
    def _update(self, k):
        self.d[k] = self.op(self.d[2 * k], self.d[2 * k + 1])

    # Apply tag f to all of node k and defer propagation if k has children.
    def _all_apply(self, k, f):
        if self.bounds:
            width = 1 << (self.log + 1 - k.bit_length())
            start = k * width - self.size
            self.d[k] = self.mapping(f, self.d[k], self._logical(start), self._logical(start + width))
        else:
            self.d[k] = self.mapping(f, self.d[k])
        if k < self.leaves:
            old = self.lz[k]
            self.lz[k] = f if old is self.identity else self.composition(f, old)

    # Propagate the pending tag at internal node k to both children and clear it.
    def _push(self, k):
        if k >= self.leaves:
            return
        tag = self.lz[k]
        if tag is self.identity:
            return
        self._all_apply(2 * k, tag)
        self._all_apply(2 * k + 1, tag)
        self.lz[k] = self.identity

    # Push pending updates on the two boundary paths of a nonempty leaf range [l, r).
    def _push_range(self, l, r):
        for i in range(self.log, 0, -1):
            mask = (1 << i) - 1
            left = l >> i if l & mask else 0
            if left:
                self._push(left)
            if r & mask and r >> i != left:
                self._push(r >> i)

    # Assign x to zero-based position 0 <= p < n in O(log n).
    def set(self, p, x):
        assert 0 <= p < self.n
        p = self._boundary(p)
        for i in range(self.log, 0, -1):
            self._push(p >> i)
        if p >= 2 * self.leaves:
            p >>= 1
        self.d[p] = x
        while p > 1:
            p >>= 1
            self._update(p)

    # Return the current element at 0 <= p < n in O(log n).
    def get(self, p):
        assert 0 <= p < self.n
        p = self._boundary(p)
        for i in range(self.log, 0, -1):
            self._push(p >> i)
        if p >= 2 * self.leaves:
            p >>= 1
        return self.d[p]

    # Fold [l, r) from left to right for 0 <= l <= r <= n in O(log n).
    def prod(self, l, r):
        assert 0 <= l <= r <= self.n
        if l == r:
            return self.e
        l = self._boundary(l)
        r = self._boundary(r)
        self._push_range(l, r)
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

    # Apply tag f only at position 0 <= p < n in O(log n).
    def apply_point(self, p, f):
        assert 0 <= p < self.n
        p = self._boundary(p)
        for i in range(self.log, 0, -1):
            self._push(p >> i)
        if p >= 2 * self.leaves:
            p >>= 1
        self._all_apply(p, f)
        while p > 1:
            p >>= 1
            self._update(p)

    # Apply tag f to every element in [l, r) for 0 <= l <= r <= n in O(log n).
    def apply(self, l, r, f):
        assert 0 <= l <= r <= self.n
        if l == r:
            return
        if r == l + 1:
            return self.apply_point(l, f)
        l = self._boundary(l)
        r = self._boundary(r)
        self._push_range(l, r)
        left, right = l, r
        while left < right:
            if left & 1:
                self._all_apply(left, f)
                left += 1
            if right & 1:
                right -= 1
                self._all_apply(right, f)
            left >>= 1
            right >>= 1
        for i in range(1, self.log + 1):
            mask = (1 << i) - 1
            left = l >> i if l & mask else 0
            if left:
                self._update(left)
            if r & mask and r >> i != left:
                self._update(r >> i)

    # Given 0 <= l <= n and monotone g accepting E, find the largest r
    # such that g(prod(l, r)) holds in O(log n).
    def max_right(self, l, g):
        assert 0 <= l <= self.n and g(self.e)
        if l == self.n:
            return self.n
        l = self._boundary(l)
        for i in range(self.log, 0, -1):
            self._push(l >> i)
        acc = self.e
        while True:
            while l % 2 == 0:
                l >>= 1
            candidate = self.op(acc, self.d[l])
            if not g(candidate):
                while l < self.leaves:
                    self._push(l)
                    l *= 2
                    candidate = self.op(acc, self.d[l])
                    if g(candidate):
                        acc = candidate
                        l += 1
                return self._position(l)
            acc = candidate
            l += 1
            if l & -l == l:
                return self.n

    # Given 0 <= r <= n and monotone g accepting E, find the smallest l
    # such that g(prod(l, r)) holds in O(log n).
    def min_left(self, r, g):
        assert 0 <= r <= self.n and g(self.e)
        if r == 0:
            return 0
        r = self._boundary(r)
        for i in range(self.log, 0, -1):
            self._push((r - 1) >> i)
        acc = self.e
        while True:
            r -= 1
            while r > 1 and r % 2:
                r >>= 1
            candidate = self.op(self.d[r], acc)
            if not g(candidate):
                while r < self.leaves:
                    self._push(r)
                    r = 2 * r + 1
                    candidate = self.op(self.d[r], acc)
                    if g(candidate):
                        acc = candidate
                        r -= 1
                return self._position(r) + 1
            acc = candidate
            if r & -r == r:
                return 0
