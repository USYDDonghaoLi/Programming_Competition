"""Discrete Li Chao tree for integer lines and known integer query coordinates.

Insertions and queries can be interleaved in any order. For d distinct
coordinates, each takes O(log(d+1)) time and the tree uses O(d) space.
"""

from bisect import bisect_left


class LiChaoTree:
    __slots__ = ("xs", "_lines", "_sign")

    # Pass all possible query coordinates. Build a minimum or maximum tree in O(n log(n+1)).
    def __init__(self, xs, maximize=False):
        self.xs = sorted(set(xs))
        if not self.xs:
            raise ValueError("At least one query coordinate is required")
        self._lines = [None] * (4 * len(self.xs))
        self._sign = -1 if maximize else 1

    # Insert integer y = slope*x + intercept over the whole domain in arbitrary slope order.
    def add_line(self, slope, intercept):
        m, b = self._sign * slope, self._sign * intercept
        xs, lines = self.xs, self._lines
        node, lo, hi = 1, 0, len(xs)
        while lines[node] is not None:
            mid = (lo + hi) // 2
            old_m, old_b = lines[node]
            # Keep the better line at the midpoint. The other can win on only one side.
            if m * xs[mid] + b < old_m * xs[mid] + old_b:
                lines[node] = (m, b)
                m, b, old_m, old_b = old_m, old_b, m, b
            if m * xs[lo] + b < old_m * xs[lo] + old_b:
                node, hi = node * 2, mid
            elif m * xs[hi - 1] + b < old_m * xs[hi - 1] + old_b:
                node, lo = node * 2 + 1, mid
            else:
                return
        lines[node] = (m, b)

    # Return the optimum at a registered coordinate x, or None if no line has been added.
    def query(self, x):
        xs, lines = self.xs, self._lines
        pos = bisect_left(xs, x)
        if pos == len(xs) or xs[pos] != x:
            raise KeyError("Query coordinate missing from the initial domain")
        node, lo, hi = 1, 0, len(xs)
        best = None
        while lines[node] is not None:
            m, b = lines[node]
            value = m * x + b
            if best is None or value < best:
                best = value
            if hi - lo == 1:
                break
            mid = (lo + hi) // 2
            if pos < mid:
                node, hi = node * 2, mid
            else:
                node, lo = node * 2 + 1, mid
        return self._sign * best if best is not None else None
