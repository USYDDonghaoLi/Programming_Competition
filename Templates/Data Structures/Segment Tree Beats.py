"""Segment tree beats on integers, using 2*n-1 nodes and an iterative traversal.

Ranges are zero-based [l,r). Range chmin, chmax, add and aggregate queries
take O((n+q) log^2(n+2)) total time for q operations and O(n) storage.
"""


class SegmentTreeBeats:
    # Build from an iterable in O(n). Left child follows the parent in preorder.
    def __init__(self, values):
        a = list(values)
        self.n = n = len(a)
        # Two pending actions per ancestor plus one current node, three words each.
        self._stack = [0] * (6*n.bit_length()+3)
        slots = max(0, 2*n-1)
        self._sum = [0]*slots
        self._lo = [0]*slots
        self._hi = [0]*slots
        self._lo2 = [0]*slots
        self._hi2 = [0]*slots
        self._nlo = [1]*slots
        self._nhi = [1]*slots
        self._lazy = [0]*slots
        if not n:
            return
        stack = [(0, 0, n)]
        while stack:
            p, l, r = stack.pop()
            if p < 0:
                self._pull(~p, l)
            elif r-l == 1:
                self._sum[p] = self._lo[p] = self._hi[p] = a[l]
                self._lo2[p] = self._hi2[p] = a[l]
            else:
                mid = (l+r)//2
                right = p + 2*(mid-l)
                stack.append((~p, right, 0))
                stack.append((right, mid, r))
                stack.append((p+1, l, mid))

    # Merge children a=p+1 and b. Uniform nodes repeat their only extremum
    # as the second extremum, so all arrays store integers without sentinels.
    def _pull(self, p, b):
        a = p+1
        self._sum[p] = self._sum[a] + self._sum[b]
        lo, hi = self._lo, self._hi
        lo2, hi2 = self._lo2, self._hi2
        nlo, nhi = self._nlo, self._nhi
        if lo[a] == lo[b]:
            lo[p] = lo[a]
            nlo[p] = nlo[a] + nlo[b]
            lo2[p] = (lo2[b] if lo[a] == hi[a] else lo2[a] if lo[b] == hi[b]
                      else min(lo2[a], lo2[b]))
        else:
            i, j = (a, b) if lo[a] < lo[b] else (b, a)
            lo[p] = lo[i]
            nlo[p] = nlo[i]
            lo2[p] = lo[j] if lo[i] == hi[i] else min(lo2[i], lo[j])
        if hi[a] == hi[b]:
            hi[p] = hi[a]
            nhi[p] = nhi[a] + nhi[b]
            hi2[p] = (hi2[b] if lo[a] == hi[a] else hi2[a] if lo[b] == hi[b]
                      else max(hi2[a], hi2[b]))
        else:
            i, j = (a, b) if hi[a] > hi[b] else (b, a)
            hi[p] = hi[i]
            nhi[p] = nhi[i]
            hi2[p] = hi[j] if lo[i] == hi[i] else max(hi2[i], hi[j])

    # Add to every value of a node of length size.
    def _add(self, p, x, size):
        self._sum[p] += x*size
        self._lo[p] += x
        self._hi[p] += x
        self._lo2[p] += x
        self._hi2[p] += x
        if size > 1:
            self._lazy[p] += x

    # Lower only the maximal group, keeping it distinct unless uniform.
    def _cap(self, p, x):
        old = self._hi[p]
        self._sum[p] += (x-old)*self._nhi[p]
        self._hi[p] = x
        if self._lo[p] == old:
            self._lo[p] = self._lo2[p] = self._hi2[p] = x
        elif self._lo2[p] == old:
            self._lo2[p] = x

    # Raise only the minimal group, keeping it distinct unless uniform.
    def _floor(self, p, x):
        old = self._lo[p]
        self._sum[p] += (x-old)*self._nlo[p]
        self._lo[p] = x
        if self._hi[p] == old:
            self._hi[p] = self._lo2[p] = self._hi2[p] = x
        elif self._hi2[p] == old:
            self._hi2[p] = x

    # Push addition first, then enforce both bounds inherited from the parent.
    def _push(self, p, b, left_size, right_size):
        a = p+1
        delta = self._lazy[p]
        if delta:
            self._add(a, delta, left_size)
            self._add(b, delta, right_size)
            self._lazy[p] = 0
        lo, hi = self._lo, self._hi
        for i in (a, b):
            if hi[i] > hi[p]:
                self._cap(i, hi[p])
            if lo[i] < lo[p]:
                self._floor(i, lo[p])

    # Traverse the affected nodes. Operations 0..2 update, 3..5 aggregate.
    def _range(self, l, r, op, x=0):
        if not 0 <= l <= r <= self.n:
            raise IndexError("Invalid half-open range")
        if l == r:
            if op > 3:
                raise ValueError("Empty extrema query")
            return 0
        result = 0 if op == 3 else None
        stack = self._stack
        stack[0], stack[1], stack[2] = 0, 0, self.n
        end = 3
        while end:
            end -= 3
            p, a, b = stack[end], stack[end+1], stack[end+2]
            if p < 0:
                self._pull(~p, a)
                continue
            lo, hi = self._lo[p], self._hi[p]
            if (op == 0 and hi <= x) or (op == 1 and lo >= x):
                continue
            if l <= a and b <= r:
                if op == 0:
                    if lo == hi or self._hi2[p] < x:
                        self._cap(p, x)
                        continue
                elif op == 1:
                    if lo == hi or self._lo2[p] > x:
                        self._floor(p, x)
                        continue
                elif op == 2:
                    self._add(p, x, b-a)
                    continue
                elif op == 3:
                    result += self._sum[p]
                    continue
                elif op == 4:
                    if result is None or lo < result:
                        result = lo
                    continue
                else:
                    if result is None or hi > result:
                        result = hi
                    continue
            mid = (a+b)//2
            right = p + 2*(mid-a)
            self._push(p, right, mid-a, b-mid)
            if op < 3:
                stack[end], stack[end+1] = ~p, right
                end += 3
            if mid < r:
                stack[end], stack[end+1], stack[end+2] = right, mid, b
                end += 3
            if l < mid:
                stack[end], stack[end+1], stack[end+2] = p+1, a, mid
                end += 3
        return result

    # Replace each a[i] in [l,r) by min(a[i],x).
    def range_chmin(self, l, r, x):
        self._range(l, r, 0, x)

    # Replace each a[i] in [l,r) by max(a[i],x).
    def range_chmax(self, l, r, x):
        self._range(l, r, 1, x)

    # Add x to every element of [l,r).
    def range_add(self, l, r, x):
        self._range(l, r, 2, x)

    # Return the sum on [l,r), including zero for an empty range.
    def range_sum(self, l, r):
        return self._range(l, r, 3)

    # Return the minimum over a nonempty [l,r).
    def range_min(self, l, r):
        return self._range(l, r, 4)

    # Return the maximum over a nonempty [l,r).
    def range_max(self, l, r):
        return self._range(l, r, 5)
