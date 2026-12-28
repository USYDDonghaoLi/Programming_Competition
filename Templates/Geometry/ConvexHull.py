"""Monotone chain, convex point location and rotating calipers. Prefer integer coordinates."""

from math import hypot, sqrt


class HullPoint:
    # Store numeric Cartesian coordinates.
    def __init__(self, x, y):
        self.x, self.y = x, y

    # Return a readable representation with both coordinates.
    def __repr__(self):
        return f"Point({self.x}, {self.y})"

    # Compare both coordinates exactly against another point.
    def __eq__(self, other):
        return isinstance(other, HullPoint) and self.x == other.x and self.y == other.y

    # Sort points lexicographically by x, then y.
    def __lt__(self, other):
        return (self.x, self.y) < (other.x, other.y)

    # Compare two points lexicographically, allowing equality.
    def __le__(self, other):
        return self == other or self < other

    # Return Euclidean distance to another point.
    def distance_to(self, other):
        return hypot(self.x - other.x, self.y - other.y)


Point = HullPoint


# For three Point objects return twice the signed area, positive for a left turn.
def cross_product(o, a, b):
    return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x)


class ConvexHullSimple:
    # Supply coordinate pairs. Sort and deduplicate them in O(n log n).
    def __init__(self, points):
        self.points = []
        for point in sorted((x, y) for x, y in points):
            if not self.points or point != self.points[-1]:
                self.points.append(point)

    # Return twice the signed area of the triangle given by three coordinate pairs.
    @staticmethod
    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])

    # Scan sorted points from either direction. Drop the final endpoint to join chains.
    def _chain(self, points, include_collinear):
        chain = []
        for point in points:
            while len(chain) >= 2:
                turn = self.cross(chain[-2], chain[-1], point)
                if turn > 0 or (turn == 0 and include_collinear):
                    break
                chain.pop()
            chain.append(point)
        return chain[:-1]

    # Return the lower hull left to right, excluding the rightmost point, in O(n).
    def lower_hull(self):
        return self._chain(self.points, False)

    # Return the upper hull right to left, excluding the leftmost point, in O(n).
    def upper_hull(self):
        return self._chain(reversed(self.points), False)

    # Return unique counterclockwise hull tuples, optionally retaining boundary points.
    def build(self, include_collinear=False):
        points = self.points
        if len(points) < 3:
            return points[:]
        if include_collinear and all(self.cross(points[0], points[-1], p) == 0 for p in points):
            return points[:]
        return self._chain(points, include_collinear) + self._chain(
            reversed(points), include_collinear
        )


# Supply coordinate pairs. Return a counterclockwise hull from the lexicographic minimum
# in O(n log n). Set include_collinear to keep all distinct points on boundary edges.
def convex_hull(points, include_collinear=False):
    return ConvexHullSimple(points).build(include_collinear)


class ConvexHull:
    # Supply coordinate pairs. Build the strict hull in O(n log n) for repeated queries.
    def __init__(self, points):
        self.original_points = points
        self.hull_points = self._build_hull(points)
        self.n = len(self.hull_points)

    # Convert raw coordinate pairs into the ordered list of extreme Point objects.
    @staticmethod
    def _build_hull(points):
        return [HullPoint(x, y) for x, y in ConvexHullSimple(points).build()]

    # Return the unsigned area in O(h) for h hull vertices, including degenerate hulls.
    def area(self):
        points = self.hull_points
        return (
            abs(sum(points[i - 1].x * p.y - p.x * points[i - 1].y for i, p in enumerate(points)))
            / 2
        )

    # Return the closed perimeter in O(h). A segment contributes twice its length.
    def perimeter(self):
        return sum(p.distance_to(self.hull_points[i - 1]) for i, p in enumerate(self.hull_points))

    # Locate a point in the fan from vertex zero in O(log h). Classify as outside (0),
    # boundary (1), or strict interior (2), including point and segment hulls.
    def _locate(self, p):
        h = self.hull_points
        if self.n < 2:
            return int(bool(h) and h[0] == p)
        left = cross_product(h[0], h[1], p)
        right = cross_product(h[0], h[-1], p)
        if left < 0 or right > 0:
            return 0
        if left == 0 or right == 0:
            end = h[1] if left == 0 else h[-1]
            return int(h[0] <= p <= end)
        lo, hi = 1, self.n - 1
        while hi - lo > 1:
            mid = (lo + hi) // 2
            if cross_product(h[0], h[mid], p) >= 0:
                lo = mid
            else:
                hi = mid
        side = cross_product(h[lo], h[hi], p)
        return 2 if side > 0 else int(side == 0)

    # Return whether (x, y) is strictly inside the hull, excluding the boundary.
    def contains_point(self, x, y):
        return self._locate(HullPoint(x, y)) == 2

    # Return whether (x, y) lies inside or on the hull, including vertices.
    def contains_or_on_boundary(self, x, y):
        return self._locate(HullPoint(x, y)) != 0

    # Return a fresh list of hull coordinate pairs in counterclockwise order.
    def get_hull_points(self):
        return [(p.x, p.y) for p in self.hull_points]

    # Return the squared diameter in O(h), exact for integer coordinates.
    def diameter_squared(self):
        h, n = self.hull_points, self.n
        if n < 2:
            return 0
        best = 0
        j = 1
        for i, a in enumerate(h):
            b = h[(i + 1) % n]
            while cross_product(a, b, h[(j + 1) % n]) > cross_product(a, b, h[j]):
                j = (j + 1) % n
            c = h[j]
            best = max(best, (a.x - c.x)**2 + (a.y - c.y)**2,
                       (b.x - c.x)**2 + (b.y - c.y)**2)
        return best

    # Return the Euclidean diameter in O(h), taking just one square root.
    def diameter(self):
        return sqrt(self.diameter_squared())
