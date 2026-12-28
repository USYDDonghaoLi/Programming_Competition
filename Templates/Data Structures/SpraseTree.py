"""Inclusive SparseTable queries and half-open, linear-space BlockRMQ queries."""

from array import array
from operator import gt, lt


class SparseTable:
    # Build in O(n log n) with an associative, idempotent binary operation.
    # Pass min, max or math.gcd. The optional identity is retained for compatibility.
    def __init__(self, values: list, operation, identity=None):
        self.n = len(values)
        self.operation = operation
        self.identity = identity
        self.values = values
        self.max_power = max(0, self.n.bit_length() - 1)
        self.info = [list(values)]
        half = 1
        while 2 * half <= self.n:
            prev = self.info[-1]
            self.info.append([operation(prev[i], prev[i + half]) for i in range(len(prev) - half)])
            half *= 2

    # Combine [left, right] in O(1) calls using two overlapping power-of-two ranges.
    def query(self, left: int, right: int):
        if not 0 <= left <= right < self.n:
            raise IndexError("Invalid inclusive range")
        k = (right - left + 1).bit_length() - 1
        row = self.info[k]
        return self.operation(row[left], row[right + 1 - (1 << k)])

    # With operation=min, return the minimum on the inclusive range.
    def range_min(self, left: int, right: int) -> int:
        return self.query(left, right)

    # With operation=max, return the maximum on the inclusive range.
    def range_max(self, left: int, right: int) -> int:
        return self.query(left, right)

    # With operation=math.gcd, return the GCD on the inclusive range.
    def range_gcd(self, left: int, right: int) -> int:
        return self.query(left, right)


class BlockRMQ:
    # Snapshot up to 2**32-1 ordered values for min or max in O(n) time and space.
    # A monotone stack fits in a word. Only block winners need a sparse table.
    def __init__(self, values, operation=min):
        if operation is not min and operation is not max:
            raise ValueError("BlockRMQ supports min or max")
        self.values = values = list(values)
        self.n = n = len(values)
        if n >= 1 << 32:
            raise ValueError("BlockRMQ needs 32-bit indices")
        self._better = better = lt if operation is min else gt
        self._width = width = max(1, n.bit_length())
        self._masks = masks = array("I")
        winners = array("I")
        for base in range(0, n, width):
            mask = 0
            for i in range(base, min(base + width, n)):
                while mask:
                    top = mask.bit_length() - 1
                    if not better(values[i], values[base + top]):
                        break
                    mask ^= 1 << top
                mask |= 1 << (i - base)
                masks.append(mask)
            winners.append(base + (mask & -mask).bit_length() - 1)
        self._table = [winners]
        half = 1
        while 2 * half <= len(winners):
            prev = self._table[-1]
            row = array("I")
            for i in range(len(prev) - half):
                a, b = prev[i], prev[i + half]
                row.append(b if better(values[b], values[a]) else a)
            self._table.append(row)
            half *= 2

    # For nonempty [left,right) inside one block, return its first surviving candidate.
    def _inside(self, left, right):
        mask = self._masks[right - 1] >> (left % self._width)
        return left + (mask & -mask).bit_length() - 1

    # Compare candidates in index order and retain the leftmost on ties.
    def _choose(self, a, b):
        return b if self._better(self.values[b], self.values[a]) else a

    # Return the leftmost best index of nonempty [left,right) in O(1).
    def arg_query(self, left, right):
        if not 0 <= left < right <= self.n:
            raise IndexError("Invalid half-open range")
        width = self._width
        first, last = left // width, (right - 1) // width
        if first == last:
            return self._inside(left, right)
        best = self._inside(left, (first + 1) * width)
        middle = last - first - 1
        if middle:
            k = middle.bit_length() - 1
            row = self._table[k]
            best = self._choose(best, self._choose(row[first + 1], row[last - (1 << k)]))
        return self._choose(best, self._inside(last * width, right))

    # Return the min or max of nonempty [left,right) in O(1).
    def query(self, left, right):
        return self.values[self.arg_query(left, right)]
