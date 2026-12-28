"""Static ordered range products for an associative operation with an identity.

Build table = DisjointSparseTable(values, operation, identity), then call
table.prod(l, r) on zero-based [l, r). Neither commutativity nor idempotence
is required. For example, use matrix multiplication and the identity matrix.
"""


class DisjointSparseTable:
    __slots__ = ("n", "_op", "_identity", "_rows")

    # Snapshot an iterable in O(n log n) operations and stored values.
    # Use a pure operation and treat the elements and identity as immutable.
    def __init__(self, values, operation, identity):
        base = list(values)
        self.n = n = len(base)
        self._op = operation
        self._identity = identity
        # Adjacent pairs split at bit zero already have singleton halves.
        self._rows = rows = [base]
        half = 2
        while half < n:
            width = 2 * half
            tail = n % width
            # A final block without a right half cannot be queried at this level.
            end = n - tail if tail <= half else n
            row = base[:end]
            for mid in range(half, end, width):
                for i in range(mid - 2, mid - half - 1, -1):
                    row[i] = operation(base[i], row[i + 1])
                for i in range(mid + 1, min(mid + half, end)):
                    row[i] = operation(row[i - 1], base[i])
            rows.append(row)
            half = width

    # Fold [l, r) in order with at most one call to operation. Return the
    # identity for an empty range. Require 0 <= l <= r <= n.
    def prod(self, l, r):
        if not 0 <= l <= r <= self.n:
            raise IndexError("Invalid half-open range")
        if l == r:
            return self._identity
        last = r - 1
        if l == last:
            return self._rows[0][l]
        # The highest differing bit separates a left suffix and a right prefix.
        row = self._rows[(l ^ last).bit_length() - 1]
        return self._op(row[l], row[last])
