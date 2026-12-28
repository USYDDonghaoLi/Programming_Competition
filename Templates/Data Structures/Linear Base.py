"""Subset XOR bases over unsigned integers. Bounds count word-size XORs."""

from bisect import insort


class LinearBase:
    # Build from a sequence in O(n*r) for rank r. Store witnesses over independent inputs only.
    def __init__(self, nums) -> None:
        self.n = len(nums)
        self.nums = nums
        self.bases = {}  # Pivot bit -> (basis value, compact witness mask).
        self.max_bit = 0
        self._next_idx = 0
        self._indices = []
        self._pivots = []
        for idx, num in enumerate(nums):
            self.add(num, idx)

    # Insert x >= 0 with a fresh zero-based index (automatic if omitted).
    # Return whether the rank increased, in O(r) operations.
    def add(self, x, idx=None):
        if x < 0 or (idx is not None and idx < 0):
            raise ValueError("Values and indices must be nonnegative")
        if idx is None:
            idx = self._next_idx
        self._next_idx = max(self._next_idx, idx + 1)
        self.n = max(self.n, self._next_idx)
        value, mask = self._reduce(x)
        if not value:
            return False
        bit = value.bit_length() - 1
        self.bases[bit] = (value, mask | (1 << len(self._indices)))
        self._indices.append(idx)
        insort(self._pivots, bit)
        self.max_bit = max(self.max_bit, bit + 1)
        return True

    # Eliminate leading bits of x >= 0. Return the remainder and a compact witness mask.
    def _reduce(self, x):
        mask = 0
        while x:
            pivot = self.bases.get(x.bit_length() - 1)
            if pivot is None:
                break
            x ^= pivot[0]
            mask ^= pivot[1]
        return x, mask

    # Check if any subset, including the empty one, has XOR x in O(r).
    def can_make(self, x):
        return x >= 0 and self._reduce(x)[0] == 0

    # Return sorted input indices with XOR x, or None if unreachable.
    def get_indices(self, x):
        if x < 0:
            return None
        rem, mask = self._reduce(x)
        if rem:
            return None
        result = []
        while mask:
            bit = mask & -mask
            result.append(self._indices[bit.bit_length() - 1])
            mask ^= bit
        return sorted(result)

    # Return the one-based kth largest distinct subset XOR, including zero, or -1 if invalid.
    def kthlargestxor(self, k):
        rank = len(self._pivots)
        if not 1 <= k <= 1 << rank:
            return -1
        value = 0
        # At each pivot the larger half has a one here, regardless of higher choices.
        for bit in reversed(self._pivots):
            rank -= 1
            if ((value >> bit) & 1) == (((k - 1) >> rank) & 1):
                value ^= self.bases[bit][0]
        return value


class LinearBase2:
    # Allocate an empty fixed-width basis for unsigned n-bit values.
    def __init__(self, n) -> None:
        if n < 0:
            raise ValueError("Width must be nonnegative")
        self.n = n
        self.base = [0] * n

    # Return the minimum of x XOR any subset for x >= 0 in O(n).
    def reduce(self, x):
        if x < 0:
            raise ValueError("Expected a nonnegative integer")
        for i in range(min(self.n, x.bit_length()) - 1, -1, -1):
            if x >> i & 1:
                x ^= self.base[i]
        return x

    # Insert 0 <= x < 2**n in O(n). Return whether the rank increased.
    def add(self, x):
        if x.bit_length() > self.n:
            raise ValueError("Value exceeds the configured width")
        x = self.reduce(x)
        if not x:
            return False
        self.base[x.bit_length() - 1] = x
        return True

    # Return whether x can be expressed as a subset XOR in O(n).
    def check(self, x):
        return x >= 0 and self.reduce(x) == 0


class PositionXorBasis:
    """Unsigned XOR basis filtered by position. Operations count word-size XORs.

    Insert a prefix ending before r and use min_position=l for [l, r).
    For a tree, copy the parent's basis and insert the vertex value at its depth.
    Larger positions have priority at every pivot. This preserves all suffix spans.
    """

    __slots__ = ("_pivots", "_rows")

    # Start with an empty basis. Only independent rows are stored.
    def __init__(self):
        self._pivots = []
        self._rows = {}

    # Copy an independent snapshot of a prefix or root-to-vertex basis in O(rank).
    def copy(self):
        result = PositionXorBasis()
        result._pivots = self._pivots.copy()
        result._rows = self._rows.copy()
        return result

    # Insert x >= 0 at a nonnegative index or depth in O(rank).
    # Return whether total rank grew. A dependent insertion may still improve suffixes.
    def add(self, x, position):
        if x < 0 or position < 0:
            raise ValueError("Values and positions must be nonnegative")
        while x:
            bit = x.bit_length() - 1
            row = self._rows.get(bit)
            if row is None:
                self._rows[bit] = (x, position)
                insort(self._pivots, bit)
                return True
            value, stamp = row
            if position > stamp:
                self._rows[bit] = (x, position)
                position = stamp
            x ^= value
        return False

    # Return the rank of inputs whose positions are >= min_position in O(rank).
    def rank(self, min_position=0):
        return sum(stamp >= min_position for _, stamp in self._rows.values())

    # Check if x is a subset XOR using only positions >= min_position in O(rank).
    def can_make(self, x, min_position=0):
        if x < 0:
            return False
        while x:
            row = self._rows.get(x.bit_length() - 1)
            if row is None or row[1] < min_position:
                return False
            x ^= row[0]
        return True

    # Maximize x XOR a subset of positions >= min_position for x >= 0 in O(rank).
    def max_xor(self, x=0, min_position=0):
        if x < 0:
            raise ValueError("XOR key must be nonnegative")
        for bit in reversed(self._pivots):
            value, stamp = self._rows[bit]
            if stamp >= min_position and not (x >> bit & 1):
                x ^= value
        return x

    # Merge eligible rows of another basis into this one in O(rank^2) for the combined rank.
    def merge(self, other, min_position=0):
        for value, stamp in other._rows.values():
            if stamp >= min_position:
                self.add(value, stamp)

    # For two root-to-vertex bases, return the inclusive path basis in O(rank^2).
    # Pass their LCA depth. Including the LCA twice does not change the XOR span.
    def path(self, other, lca_depth):
        result = PositionXorBasis()
        result.merge(self, lca_depth)
        result.merge(other, lca_depth)
        return result

    # Answer a sequence of (l, r, x) queries on [l, r) in input order.
    # A single running basis avoids storing n snapshots. For B-bit values this
    # costs O((n+q)*B) word operations and O(n+q+B) auxiliary storage.
    # Use parallel lists up to 64 bits and sparse pivots for wider integers.
    @staticmethod
    def range_can_make(values, queries):
        n, q = len(values), len(queries)
        heads = [-1] * (n + 1)
        links = [-1] * q
        for i, (left, right, _) in enumerate(queries):
            if not 0 <= left <= right <= n:
                raise IndexError("Invalid half-open XOR range")
            links[i], heads[right] = heads[right], i
        result = [False] * q
        bits = max(values, default=0).bit_length()
        if bits <= 64:
            rows = [0] * bits
            stamps = [-1] * bits
            rank = last = 0
            full = -1
            for right in range(n + 1):
                if right:
                    pos = right - 1
                    x = values[pos]
                    if x < 0:
                        raise ValueError("Values and positions must be nonnegative")
                    while x:
                        bit = x.bit_length() - 1
                        if pos > stamps[bit]:
                            # Keep the newer row here and reduce the displaced one.
                            x, rows[bit] = rows[bit], x
                            pos, stamps[bit] = stamps[bit], pos
                            if not x:
                                rank += 1
                                break
                        x ^= rows[bit]
                i = heads[right]
                # Once every pivot is present, any range covering all their
                # positions spans the whole width. Older minima stay valid
                # as positions increase, so refresh at most once per B inserts.
                if i != -1 and bits and rank == bits and right - last >= bits:
                    full = min(stamps)
                    last = right
                while i != -1:
                    left, _, x = queries[i]
                    if x >= 0 and x.bit_length() <= bits:
                        if left <= full:
                            result[i] = True
                        else:
                            while x:
                                bit = x.bit_length() - 1
                                if stamps[bit] < left:
                                    break
                                x ^= rows[bit]
                            result[i] = not x
                    i = links[i]
            return result
        basis = PositionXorBasis()
        for right in range(n + 1):
            if right:
                basis.add(values[right - 1], right - 1)
            i = heads[right]
            while i != -1:
                left, _, x = queries[i]
                result[i] = basis.can_make(x, left)
                i = links[i]
        return result
