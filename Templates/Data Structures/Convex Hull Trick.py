"""Exact integer line queries with monotone slopes and nondecreasing x.

For minima, insert slopes in nonincreasing order. For maxima, insert slopes
in nondecreasing order. Updates and queries may interleave. Each removed
line is permanently discarded, giving amortized O(1) per operation.
"""

from collections import deque


class ConvexHullTrick:
    __slots__ = ("_lines", "_sign", "_last_x")

    # Start an empty minimum hull, or set maximize=True for a maximum hull.
    def __init__(self, maximize=False):
        self._lines = deque()
        self._sign = -1 if maximize else 1
        self._last_x = None

    # Insert integer y = slope*x + intercept in monotone slope order. Equal slopes are allowed.
    def add_line(self, slope, intercept):
        m = self._sign * slope
        b = self._sign * intercept
        lines = self._lines
        if lines and m > lines[-1][0]:
            raise ValueError("Use decreasing slopes for minima or increasing slopes for maxima")
        if lines and m == lines[-1][0]:
            if b >= lines[-1][1]:
                return
            lines.pop()
        while len(lines) >= 2:
            m1, b1 = lines[-2]
            m2, b2 = lines[-1]
            # Retain the middle line only if its useful interval has positive length.
            if (b2 - b1) * (m2 - m) < (b - b2) * (m1 - m2):
                break
            lines.pop()
        lines.append((m, b))

    # Return the optimum at integer x in nondecreasing query order, or None if empty.
    def query(self, x):
        if self._last_x is not None and x < self._last_x:
            raise ValueError("Query coordinates must be nondecreasing")
        self._last_x = x
        lines = self._lines
        if not lines:
            return None
        while len(lines) >= 2:
            m1, b1 = lines[0]
            m2, b2 = lines[1]
            if m1 * x + b1 < m2 * x + b2:
                break
            lines.popleft()
        m, b = lines[0]
        return self._sign * (m * x + b)
