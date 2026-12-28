"""Convex piecewise-linear functions with integer slope changes and a minimum."""

from heapq import heappush, heappushpop


class SlopeTrick:
    __slots__ = ("_left", "_right", "_lo", "_hi", "_min")

    # Start with the constant function f(x)=value. Store one heap entry per hinge.
    def __init__(self, value=0):
        self._left = []
        self._right = []
        self._lo = self._hi = 0
        self._min = value

    # Return the current minimum in O(1).
    def minimum(self):
        return self._min

    # Return the closed interval of minimizers. None denotes an unbounded side.
    def argmin(self):
        left = self._lo - self._left[0] if self._left else None
        right = self._hi + self._right[0] if self._right else None
        return left, right

    # Add a constant in O(1).
    def add_constant(self, value):
        self._min += value

    # Add max(a-x,0) in O(log n) by transferring the smallest right breakpoint.
    def add_a_minus_x(self, a):
        b = heappushpop(self._right, a - self._hi) + self._hi
        self._min += a - b
        heappush(self._left, self._lo - b)

    # Add max(x-a,0) in O(log n) by transferring the largest left breakpoint.
    def add_x_minus_a(self, a):
        b = self._lo - heappushpop(self._left, self._lo - a)
        self._min += b - a
        heappush(self._right, b - self._hi)

    # Add abs(x-a) in O(log n).
    def add_abs(self, a):
        self.add_a_minus_x(a)
        self.add_x_minus_a(a)

    # Replace f(x) with f(x-delta) in O(1).
    def shift(self, delta):
        self._lo += delta
        self._hi += delta

    # Replace f(x) with min(f(y) for x-high <= y <= x-low) in O(1).
    def window_min(self, low, high):
        if low > high:
            raise ValueError("Empty shift interval")
        self._lo += low
        self._hi += high

    # Replace f(x) with min over y <= x of f(y). Discard the increasing side.
    def prefix_min(self):
        self._right.clear()
        self._hi = 0

    # Replace f(x) with min over y >= x of f(y). Discard the decreasing side.
    def suffix_min(self):
        self._left.clear()
        self._lo = 0

    # Evaluate f(x) without consuming breakpoints. Only one heap can
    # contribute at a time. O(1) on the minimizer interval, O(n) otherwise.
    def value_at(self, x):
        value = self._min
        left, right = self._left, self._right
        lo, hi = self._lo - x, x - self._hi
        if left and left[0] < lo:
            for v in left:
                if v < lo:
                    value += lo - v
        elif right and right[0] < hi:
            for v in right:
                if v < hi:
                    value += hi - v
        return value
