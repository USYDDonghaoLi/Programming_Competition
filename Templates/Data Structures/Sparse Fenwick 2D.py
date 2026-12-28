"""Sparse additive 2D Fenwick tree. Only update points must be known at build time."""

from bisect import bisect_left


class SparseFenwick2D:
    # Reserve all possible (x,y) update locations. Build in O(n log n)
    # expected time and space by visiting points in sorted y order.
    def __init__(self, points):
        # Keep insertion order so prepare_updates() can assign stable unique IDs.
        points = dict.fromkeys((x, y) for x, y in points)
        self._plan = None
        self._locations = points
        self._xs = sorted({x for x, y in points})
        n = len(self._xs)
        self._ys = rows = [[] for _ in range(n+1)]
        for x, y in sorted(points, key=lambda p: p[1]):
            i = bisect_left(self._xs, x) + 1
            while i <= n:
                row = rows[i]
                if not row or row[-1] != y:
                    row.append(y)
                i += i & -i
        self._bits = [[0] * (len(row)+1) for row in rows]

    # Add delta at a reserved point in O(log^2 n).
    def add(self, x, y, delta):
        if (x,y) not in self._locations:
            raise KeyError("Unregistered update location")
        i = bisect_left(self._xs, x) + 1
        while i < len(self._bits):
            j = bisect_left(self._ys[i], y) + 1
            tree = self._bits[i]
            while j < len(tree):
                tree[j] += delta
                j += j & -j
            i += i & -i

    # Cache the registered points in first-seen order, or pass an explicit
    # sequence (including repeats) to use its zero-based positions as IDs.
    # Costs O(k log^2 n) time and O(k log n) extra entries for k planned updates.
    def prepare_updates(self, points=None):
        if points is None:
            points = self._locations
        starts, rows, columns = [0], [], []
        for x, y in points:
            if (x, y) not in self._locations:
                raise KeyError("Unregistered update location")
            i = bisect_left(self._xs, x) + 1
            while i < len(self._bits):
                rows.append(i)
                columns.append(bisect_left(self._ys[i], y) + 1)
                i += i & -i
            starts.append(len(rows))
        self._plan = starts, rows, columns

    # After prepare_updates, apply delta to point i without coordinate searches.
    def add_by_id(self, i, delta):
        if self._plan is None:
            raise ValueError("Call prepare_updates first")
        starts, rows, columns = self._plan
        if not 0 <= i < len(starts)-1:
            raise IndexError("Unknown update ID")
        bits = self._bits
        for k in range(starts[i], starts[i+1]):
            tree = bits[rows[k]]
            j = columns[k]
            while j < len(tree):
                tree[j] += delta
                j += j & -j

    # Discard the optional paths without changing accumulated values.
    def release_updates(self):
        self._plan = None

    # Return the sum over coordinates strictly below x and y in O(log^2 n).
    def prefix(self, x, y):
        result = 0
        i = bisect_left(self._xs, x)
        while i:
            j = bisect_left(self._ys[i], y)
            tree = self._bits[i]
            while j:
                result += tree[j]
                j &= j-1
            i &= i-1
        return result

    # Sum [x1,x2) times [y1,y2). Return zero for an empty rectangle.
    def rect(self, x1, y1, x2, y2):
        if x1 >= x2 or y1 >= y2:
            return 0
        return (self.prefix(x2, y2) - self.prefix(x1, y2)
                - self.prefix(x2, y1) + self.prefix(x1, y1))
