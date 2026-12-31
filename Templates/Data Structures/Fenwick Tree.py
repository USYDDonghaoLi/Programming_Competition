"""One-based FenwickTree for points and zero-based RangeFenwickTree for intervals."""


from array import array as _bit_array


class FenwickTree:
    # Allocate n >= 0 zero values in O(n) time and space.
    # narrow=True requires all entries and partial sums to fit signed 32 bits.
    def __init__(self, n: int, *, narrow=False):
        if n < 0:
            raise ValueError("Size must be nonnegative")
        self.n = n
        self._narrow = narrow
        self.tree = (_bit_array("i", [0]) if narrow else [0]) * (n + 1)

    # Return the length of the Fenwick interval ending at positive index x.
    def _lowbit(self, x: int) -> int:
        return x & -x

    # Replace the contents with n numeric values in O(n), propagating each sum once.
    def build(self, arr: list) -> None:
        if len(arr) != self.n:
            raise ValueError("Expected exactly n values")
        if self._narrow:
            tree = _bit_array("i", [0])
            tree.extend(arr)
        else:
            tree = [0, *arr]
        for i in range(1, self.n + 1):
            parent = i + (i & -i)
            if parent <= self.n:
                tree[parent] += tree[i]
        self.tree = tree

    # Add delta at 1 <= pos <= n in O(log n).
    def update(self, pos: int, delta: int) -> None:
        if not 1 <= pos <= self.n:
            raise IndexError("Update index must be in [1, n]")
        while pos <= self.n:
            self.tree[pos] += delta
            pos += pos & -pos

    # Return the sum of the first pos values, 0 <= pos <= n, in O(log n).
    def query(self, pos: int) -> int:
        if not 0 <= pos <= self.n:
            raise IndexError("Prefix length must be in [0, n]")
        result = 0
        while pos:
            result += self.tree[pos]
            pos &= pos - 1
        return result

    # Sum the one-based inclusive interval [left, right] in O(log n).
    def range_query(self, left: int, right: int) -> int:
        return self.query(right) - self.query(left - 1)

    # For nonnegative values, find the first index with prefix >= target or n+1 in O(log n).
    def lower_bound(self, target: int) -> int:
        pos = total = 0
        for i in range(self.n.bit_length() - 1, -1, -1):
            nxt = pos + (1 << i)
            if nxt <= self.n and total + self.tree[nxt] < target:
                total += self.tree[nxt]
                pos = nxt
        return pos + 1

    # For nonnegative values, find the first index with prefix > target or n+1 in O(log n).
    def upper_bound(self, target: int) -> int:
        pos = total = 0
        for i in range(self.n.bit_length() - 1, -1, -1):
            nxt = pos + (1 << i)
            if nxt <= self.n and total + self.tree[nxt] <= target:
                total += self.tree[nxt]
                pos = nxt
        return pos + 1


class RangeFenwickTree:
    """Range addition and range sums over zero-based half-open intervals.

    The two trees store differences d[i] and weighted differences i*d[i].
    The sum of the first r values is the sum of (r-i)*d[i] for i < r.
    """

    __slots__ = ("n", "_diff", "_weighted")

    # Create n >= 0 zero entries in O(n) time and space.
    def __init__(self, n):
        if n < 0:
            raise ValueError("Size must be nonnegative")
        self.n = n
        self._diff = [0] * (n + 1)
        self._weighted = [0] * (n + 1)

    # Build both trees in O(n) from numeric values, including a one-pass iterable.
    @classmethod
    def from_values(cls, values):
        if not hasattr(values, "__len__"):
            values = list(values)
        n = len(values)
        tree = cls(n)
        diff, weighted = tree._diff, tree._weighted
        previous = 0
        for i, value in enumerate(values, 1):
            delta = value - previous
            previous = value
            diff[i] += delta
            weighted[i] += (i - 1) * delta
            parent = i + (i & -i)
            if parent <= n:
                diff[parent] += diff[i]
                weighted[parent] += weighted[i]
        return tree

    # Change the difference at a valid boundary i. Boundary n lies beyond all queries.
    def _add(self, i, delta):
        diff, weighted = self._diff, self._weighted
        moment = i * delta
        i += 1
        while i <= self.n:
            diff[i] += delta
            weighted[i] += moment
            i += i & -i

    # Add delta to every entry of [left, right) in O(log n). Empty ranges are valid.
    def range_add(self, left, right, delta):
        if not 0 <= left <= right <= self.n:
            raise IndexError("Invalid half-open range")
        if left != right:
            self._add(left, delta)
            self._add(right, -delta)

    # Return the sum over [0, end) for 0 <= end <= n in O(log n).
    def prefix_sum(self, end):
        if not 0 <= end <= self.n:
            raise IndexError("Prefix length must be in [0, n]")
        diff, weighted = self._diff, self._weighted
        i = end
        total = moment = 0
        while i:
            total += diff[i]
            moment += weighted[i]
            i &= i - 1
        return end * total - moment

    # Return the sum over [left, right) in O(log n), or zero for an empty range.
    def range_sum(self, left, right):
        if not 0 <= left <= right <= self.n:
            raise IndexError("Invalid half-open range")
        return self.prefix_sum(right) - self.prefix_sum(left)
