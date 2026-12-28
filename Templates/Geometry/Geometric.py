"""Planar geometry with tolerance floor EPS. Angles are in radians."""

import math
from sys import float_info
from typing import List, Optional, Tuple, Union

EPS = 1e-9


# Given an absolute tolerance eps >= 0, check whether x is within eps of zero.
def is_zero(x: float, eps: float = EPS) -> bool:
    return abs(x) <= eps


# Compare two numbers with absolute tolerance eps >= 0.
def equal(a: float, b: float, eps: float = EPS) -> bool:
    return abs(a - b) <= eps


class Point:
    # Store Cartesian coordinates. A Point can also represent a displacement vector.
    def __init__(self, x: float, y: float):
        self.x = x
        self.y = y

    # Format this point with six decimals per coordinate.
    def __repr__(self) -> str:
        return f"Point({self.x:.6f}, {self.y:.6f})"

    # Compare point coordinates using the module tolerance.
    def __eq__(self, other: "Point") -> bool:
        return isinstance(other, type(self)) and equal(self.x, other.x) and equal(self.y, other.y)

    # Add the coordinates of two vectors and return a new point.
    def __add__(self, other: "Point") -> "Point":
        return type(self)(self.x + other.x, self.y + other.y)

    # Return the displacement from other to this point.
    def __sub__(self, other: "Point") -> "Point":
        return type(self)(self.x - other.x, self.y - other.y)

    # Return the vector with both coordinates negated.
    def __neg__(self) -> "Point":
        return type(self)(-self.x, -self.y)

    # Multiply by a scalar to scale this vector or by another vector for the dot product.
    def __mul__(self, other: Union["Point", float]) -> Union["Point", float]:
        if isinstance(other, type(self)):
            return self.x * other.x + self.y * other.y
        return type(self)(self.x * other, self.y * other)

    # Return a new vector for scalar * point.
    def __rmul__(self, k: float) -> "Point":
        return type(self)(self.x * k, self.y * k)

    # Divide both coordinates by a nonzero scalar.
    def __truediv__(self, k: float) -> "Point":
        return type(self)(self.x / k, self.y / k)

    # Use u ^ v for the signed area of the parallelogram spanned by u and v.
    def __xor__(self, other: "Point") -> float:
        return self.x * other.y - self.y * other.x

    # Return the scalar product of this vector and other.
    def dot(self, other: "Point") -> float:
        return self.x * other.x + self.y * other.y

    # Return the signed 2D cross product, positive for a counterclockwise turn.
    def cross(self, other: "Point") -> float:
        return self.x * other.y - self.y * other.x

    # Classify other relative to this directed vector. Integer cross products
    # use exact signs. Floating-point tolerance is a perpendicular distance.
    def toleft(self, other: "Point") -> int:
        t = self.cross(other)
        eps = 0 if isinstance(t, int) else EPS * self.len()
        return (t > eps) - (t < -eps)

    # Return the squared Euclidean norm for distance comparisons.
    def len2(self) -> float:
        return self.x * self.x + self.y * self.y

    # Return this vector's Euclidean norm.
    def len(self) -> float:
        return math.hypot(self.x, self.y)

    # Return squared Euclidean distance to another point.
    def dis2(self, other: "Point") -> float:
        return (other - self).len2()

    # Return Euclidean distance to another point.
    def dis(self, other: "Point") -> float:
        return math.hypot(self.x - other.x, self.y - other.y)

    # Return a copy rotated counterclockwise about the origin by alpha radians.
    def rotate(self, alpha: float) -> "Point":
        cos_a = math.cos(alpha)
        sin_a = math.sin(alpha)
        return type(self)(self.x * cos_a - self.y * sin_a, self.x * sin_a + self.y * cos_a)

    # Return the unit direction, or the zero vector for a near-zero length.
    def normalize(self) -> "Point":
        length = self.len()
        return self / length if length > EPS else type(self)(0, 0)

    # Rotate this vector counterclockwise by a quarter turn.
    def perpendicular(self) -> "Point":
        return type(self)(-self.y, self.x)

    # Return the polar angle in radians in [-pi, pi].
    def angle(self) -> float:
        return math.atan2(self.y, self.x)


class Line:
    # Define the infinite line p + t*v with a nonzero direction v.
    def __init__(self, p: Point, v: Point):
        if v.x == 0 and v.y == 0:
            raise ValueError("Line direction must be nonzero")
        self.p = p
        self.v = v

    # Classify a relative to this oriented line as left (1), on (0) or right (-1).
    def toleft(self, a: Point) -> int:
        return self.v.toleft(a - self.p)

    # Test parallelism using unit directions for floats, exact determinants for
    # integer directions. Scaling a nonzero direction preserves the same line.
    def inter(self, l: "Line") -> Optional[Point]:
        v, w = self.v, l.v
        d = v.cross(w)
        if isinstance(d, int):
            if not d:
                return None
        else:
            v, w = v / v.len(), w / w.len()
            d = v.cross(w)
            if is_zero(d):
                return None
        return self.p + v * ((l.p - self.p).cross(w) / d)

    # Return the orthogonal projection of point a onto the line.
    def projection(self, a: Point) -> Point:
        unit = self.v / self.v.len()
        return self.p + unit * ((a - self.p) * unit)

    # Return the perpendicular distance from a to the line.
    def dis(self, a: Point) -> float:
        return abs((self.p - a).cross(self.v)) / self.v.len()


# For edge vector v and point offset u from the first endpoint, return the
# squared distance to the closed edge. Reuse side = v.cross(u) in polygon scans.
def _edge_distance2(v, u, side):
    projection = u.dot(v)
    if projection <= 0:
        return u.len2()
    length2 = v.len2()
    if projection >= length2:
        return (u - v).len2()
    return side * side / length2


class Segment:
    # Store endpoints of a closed segment. Coincident endpoints are allowed.
    def __init__(self, a: Point, b: Point):
        self.a = a
        self.b = b

    # Return whether point p belongs to this segment, including endpoints.
    def is_on(self, p: Point) -> bool:
        v, u = self.b - self.a, p - self.a
        side = v.cross(u)
        if isinstance(side, int):
            return side == 0 and u.dot(p - self.b) <= 0
        return _edge_distance2(v, u, side) <= EPS * EPS

    # Return whether line l touches or crosses this closed segment.
    def is_inter_line(self, l: Line) -> bool:
        return l.toleft(self.a) * l.toleft(self.b) <= 0

    # Return whether two closed segments share any point, including overlaps.
    def is_inter_segment(self, s: "Segment") -> bool:
        if self.is_on(s.a) or self.is_on(s.b) or s.is_on(self.a) or s.is_on(self.b):
            return True

        d, e = self.b - self.a, s.b - s.a
        u, v = d.cross(s.a - self.a), d.cross(s.b - self.a)
        x, y = e.cross(self.a - s.a), e.cross(self.b - s.a)
        return (u < 0 < v or v < 0 < u) and (x < 0 < y or y < 0 < x)

    # Return the minimum distance to p, including either endpoint.
    def dis_point(self, p: Point) -> float:
        v, u = self.b - self.a, p - self.a
        return math.sqrt(_edge_distance2(v, u, v.cross(u)))

    # Return the distance between two closed segments, zero if they meet.
    def dis_segment(self, s: "Segment") -> float:
        if self.is_inter_segment(s):
            return 0
        return min(
            self.dis_point(s.a), self.dis_point(s.b), s.dis_point(self.a), s.dis_point(self.b)
        )


class Polygon:
    # Supply boundary vertices in cyclic order without repeating the first vertex.
    def __init__(self, points: List[Point] = None):
        self.points = points or []

    # Return the successor of a valid vertex index with wraparound.
    def nxt(self, i: int) -> int:
        return 0 if i == len(self.points) - 1 else i + 1

    # Return the predecessor of a valid vertex index with wraparound.
    def pre(self, i: int) -> int:
        return len(self.points) - 1 if i == 0 else i - 1

    # Return signed area in O(n), positive for counterclockwise order.
    def area(self) -> float:
        res = 0
        for i in range(len(self.points)):
            res += self.points[i].cross(self.points[self.nxt(i)])
        return res / 2.0

    # For a simple polygon, allow collinear edges and check turn consistency in O(n).
    def is_convex(self) -> bool:
        turn = 0
        for i, point in enumerate(self.points):
            direction = (point - self.points[i - 1]).toleft(self.points[self.nxt(i)] - point)
            if direction:
                if turn and turn != direction:
                    return False
                turn = direction
        return True

    # Classify a in O(n) by the even-odd rule, returning 0 outside, 1 on edges, 2 inside.
    def is_in(self, a: Point) -> int:
        winding = self.winding_number(a)
        if winding == -10000:
            return 1
        return 2 if winding % 2 else 0

    # Return the signed winding around a in O(n), or -10000 on an edge.
    def winding_number(self, a: Point) -> int:
        return self._scan(a)[0]

    # Compute winding and minimum squared edge distance in a single pass.
    def _scan(self, a):
        winding = 0
        best = math.inf
        for i, q in enumerate(self.points):
            p = self.points[i - 1]
            v, u = q - p, a - p
            side = v.cross(u)
            d2 = _edge_distance2(v, u, side)
            if d2 == 0 or (not isinstance(side, int) and d2 <= EPS * EPS):
                return -10000, 0
            best = min(best, d2)
            if p.y <= a.y < q.y and side > 0:
                winding += 1
            elif q.y <= a.y < p.y and side < 0:
                winding -= 1
        return winding, best


# Return the counterclockwise hull polygon of Point objects in O(n log n).
def convex_hull(points: List[Point]) -> "Polygon":
    if len(points) <= 1:
        return Polygon(points[:])

    points = sorted(points, key=lambda p: (p.x, p.y))

    if points[0] == points[-1]:
        return Polygon(points[:1])
    lower = []
    for p in points:
        while len(lower) >= 2 and (lower[-1] - lower[-2]).cross(p - lower[-2]) <= 0:
            lower.pop()
        lower.append(p)

    upper = []
    for p in reversed(points):
        while len(upper) >= 2 and (upper[-1] - upper[-2]).cross(p - upper[-2]) <= 0:
            upper.pop()
        upper.append(p)

    hull = lower[:-1] + upper[:-1]
    return Polygon(hull)


# Return points ordered by angle about origin or the bottom-left point in O(n log n).
def polar_sort(points: List[Point], origin: Point = None) -> List[Point]:
    if not points:
        return []
    if origin is None:
        origin = min(points, key=lambda p: (p.y, p.x))

    # Break ties in polar angle by increasing squared distance from the origin.
    def key_func(p: Point) -> Tuple[float, float]:
        return ((p - origin).angle(), (p - origin).len2())

    return sorted(points, key=key_func)


# Use the smaller local scale so a large circle cannot hide a small one.
def _circle_eps(scale: float) -> float:
    return max(EPS, 4 * float_info.epsilon * scale)


# Compare the three sides without rounding away the smaller radius.
def _circle_relation(d: float, small: float, large: float) -> int:
    gap = large - small
    if is_zero(d) and is_zero(gap):
        return 5
    eps = _circle_eps(min(d, small))
    outside = (d - large) - small
    if outside > eps:
        return 0
    if abs(outside) <= eps:
        return 1
    inside = (d - large) + small if d >= small else d - gap
    if abs(inside) <= eps:
        return 3
    return 4 if inside < 0 else 2


class Circle:
    # Store the circle with this center and a nonnegative radius.
    def __init__(self, center: Point, radius: float):
        if radius < 0:
            raise ValueError("Radius must be nonnegative")
        self.c = center
        self.r = radius

    # Return the area enclosed by this circle.
    def area(self) -> float:
        return math.pi * self.r * self.r

    # Return 0 outside, 1 on the circumference, or 2 inside for a point p.
    def contain_point(self, p: Point) -> int:
        delta = p.dis(self.c) - self.r
        return 1 if abs(delta) <= _circle_eps(self.r) else (2 if delta < 0 else 0)

    # Return 0 apart, 1 externally tangent, 2 crossing, 3 internally tangent, 4 nested, 5 coincident.
    def relation(self, other: "Circle") -> int:
        return _circle_relation(self.c.dis(other.c), min(self.r, other.r), max(self.r, other.r))

    # Return intersections, or [] for disjoint or coincident positive-radius circles.
    def inter(self, other: "Circle") -> List[Point]:
        d = self.c.dis(other.c)
        small, large = min(self.r, other.r), max(self.r, other.r)
        rel = _circle_relation(d, small, large)
        if rel == 5 and large == 0:
            return [self.c]
        if rel in (0, 4, 5) or d == 0:
            return []
        # Measure from the smaller circle but keep the input orientation.
        axis = (other.c - self.c) / d
        origin, toward = (self.c, axis) if self.r <= other.r else (other.c, -axis)
        if rel != 2:
            return [origin + toward * (small if rel == 1 else -small)]
        x, y = max(d, small), min(d, small)
        gap = x - large
        a = (gap / d) * (x / 2 + large / 2) + (y / d) * (y / 2)
        mid = origin + toward * a
        # Scaled Heron factors avoid subtracting nearly equal squared lengths.
        h = (small / 2) * math.sqrt(((y - gap) / y) * ((y + gap) / y)
                                    * (1 + (large - y) / x) * (1 + large / x + y / x))
        perp = axis.perpendicular() * h
        return [mid + perp, mid - perp]

    # Return the number of intersections with an infinite line.
    def line_relation(self, l: Line) -> int:
        delta = l.dis(self.c) - self.r
        return 1 if abs(delta) <= _circle_eps(self.r) else (2 if delta < 0 else 0)

    # Use a unit direction so both the chord and endpoint tests use distance units.
    def _line_inter(self, origin: Point, unit: Point) -> List[Point]:
        signed = unit.cross(self.c - origin)
        d = abs(signed)
        eps = _circle_eps(self.r)
        if d - self.r > eps:
            return []
        proj = self.c - unit.perpendicular() * signed
        if abs(d - self.r) <= eps:
            return [proj]
        h = self.r * math.sqrt(((self.r - d) / self.r) * (1 + d / self.r))
        offset = unit * h
        return [proj + offset, proj - offset]

    # Return intersections with line l, larger line parameter first.
    def line_inter(self, l: Line) -> List[Point]:
        return self._line_inter(l.p, l.v / l.v.len())

    # Supply a nonzero direction. Return forward intersections nearest to origin first.
    def ray_inter(self, origin: Point, direction: Point) -> List[Point]:
        length = direction.len()
        if not length:
            raise ValueError("Ray direction must be nonzero")
        unit = direction / length
        points = self._line_inter(origin, unit)
        return [p for p in reversed(points) if (p - origin) * unit >= -EPS]

    # Return circle intersections within the closed segment s.
    def segment_inter(self, s: Segment) -> List[Point]:
        direction = s.b - s.a
        length = direction.len()
        if not length:
            return [s.a] if self.contain_point(s.a) == 1 else []
        unit = direction / length
        return [p for p in self._line_inter(s.a, unit)
                if (p - s.a) * unit >= -EPS and (p - s.b) * unit <= EPS]


# Return the unique segment-line intersection or None for no point or an overlap.
def segment_line_inter(seg: Segment, line: Line) -> Optional[Point]:
    a, b = line.toleft(seg.a), line.toleft(seg.b)
    if not a and not b:
        return seg.a if seg.a == seg.b else None
    if not a or not b:
        return seg.b if a else seg.a
    if a == b:
        return None
    u = line.v.cross(seg.a - line.p)
    v = line.v.cross(seg.b - line.p)
    return seg.a + (seg.b - seg.a) * (u / (u - v))


# Given a positive radius, return all tangent lines from p, or [] if p is inside.
def tangent_of_circle(p: Point, circle: Circle) -> List[Line]:
    if circle.r <= 0:
        raise ValueError("Tangents require a positive radius")
    d = p.dis(circle.c)

    eps = _circle_eps(circle.r)
    if d == 0 or d - circle.r < -eps:
        return []

    if abs(d - circle.r) <= eps:
        v = (p - circle.c).perpendicular()
        return [Line(p, v)]

    unit = (circle.c - p) / d
    sine = circle.r / d
    along = unit * math.sqrt(((d - circle.r) / d) * (1 + sine))
    normal = unit.perpendicular() * sine
    return [Line(p, along + normal), Line(p, along - normal)]


# Supply distinct endpoints to obtain the line bisecting their segment at right angles.
def perpendicular_bisector(p1: Point, p2: Point) -> Line:
    mid = (p1 + p2) / 2
    direction = (p2 - p1).perpendicular()
    return Line(mid, direction)


# For a and b distinct from p, return the internal bisector of angle apb.
def angle_bisector(p: Point, a: Point, b: Point) -> Line:
    u1 = (a - p).normalize()
    u2 = (b - p).normalize()

    if p == a or p == b:
        raise ValueError("An angle needs two nonzero rays")
    direction = u1 + u2
    if direction.len() <= EPS:
        direction = u1.perpendicular()

    return Line(p, direction)


# Return distance to the filled polygon in O(n), or infinity for an empty polygon.
def distance_point_to_polygon(p: Point, polygon: Polygon) -> float:
    winding, best = polygon._scan(p)
    return 0 if winding % 2 else math.sqrt(best)


# Return a copy rotated counterclockwise by angle radians about origin in O(n).
def rotate_polygon(polygon: Polygon, origin: Point, angle: float) -> Polygon:
    new_points = []
    for p in polygon.points:
        rotated = (p - origin).rotate(angle) + origin
        new_points.append(rotated)

    return Polygon(new_points)
