#ifndef CP_GEOMETRY_GEOMETRY_HPP
#define CP_GEOMETRY_GEOMETRY_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace cp {

// Finite Cartesian coordinates, angles in radians. Tune the absolute tolerance
// to the input scale. For exact integer hull predicates use convex_hull.hpp.
inline constexpr long double geometry_eps = 1e-9L;
inline constexpr long double geometry_pi = 3.141592653589793238462643383279502884L;

// Compare x against zero with an absolute tolerance eps >= 0.
inline bool is_zero(long double x, long double eps = geometry_eps) {
    return std::abs(x) <= eps;
}

// Return the sign of a signed distance or cross product with absolute tolerance.
inline int geometry_sign(long double value) {
    return (value > geometry_eps) - (value < -geometry_eps);
}

struct Point {
    long double x = 0, y = 0;

    // Create the origin or a zero vector.
    Point() = default;

    // Store a point or displacement with coordinates (x, y).
    Point(long double x, long double y) : x(x), y(y) {}

    // Compare coordinates approximately. Use exact comparisons in sorting predicates.
    bool operator==(Point b) const { return is_zero(x - b.x) && is_zero(y - b.y); }

    // Add two displacements or translate a point.
    Point operator+(Point b) const { return {x + b.x, y + b.y}; }

    // Return the displacement from b to this point.
    Point operator-(Point b) const { return {x - b.x, y - b.y}; }

    // Reverse the direction of a vector.
    Point operator-() const { return {-x, -y}; }

    // Scale both coordinates by k.
    Point operator*(long double k) const { return {x * k, y * k}; }

    // Scale a vector with the scalar on the left.
    friend Point operator*(long double k, Point v) { return v * k; }

    // Divide both coordinates by a nonzero k.
    Point operator/(long double k) const { return {x / k, y / k}; }

    // Return the scalar product with b.
    long double dot(Point b) const { return x * b.x + y * b.y; }

    // Return the signed cross product with b, positive for a left turn.
    long double cross(Point b) const { return x * b.y - y * b.x; }

    // Return 1, 0 or -1 for b to the left, collinear or to the right.
    int toleft(Point b) const { return geometry_sign(cross(b)); }

    // Return the squared Euclidean norm without a square root.
    long double len2() const { return dot(*this); }

    // Return the Euclidean norm.
    long double len() const { return std::hypot(x, y); }

    // Return the squared distance to b.
    long double dis2(Point b) const { return (*this - b).len2(); }

    // Return the distance to b.
    long double dis(Point b) const { return (*this - b).len(); }

    // Rotate counterclockwise by angle radians about the origin.
    Point rotate(long double angle) const {
        const auto c = std::cos(angle), s = std::sin(angle);
        return {x * c - y * s, x * s + y * c};
    }

    // Return the unit direction, or the zero vector if the input is zero.
    Point normalize() const {
        const auto size = len();
        return size == 0 ? Point{} : *this / size;
    }

    // Rotate a displacement counterclockwise by a quarter turn.
    Point perpendicular() const { return {-y, x}; }

    // Return the polar angle in [-pi, pi], assigning angle zero to the origin.
    long double angle() const { return x == 0 && y == 0 ? 0 : std::atan2(y, x); }
};

struct Line {
    Point p, v;

    // Define p + t*v using a nonzero direction. Store v normalized to unit length.
    Line(Point p, Point direction) : p(p), v(direction.normalize()) {
        if (v.x == 0 && v.y == 0) throw std::invalid_argument("Zero line direction");
    }

    // Return signed perpendicular distance, positive on the left. Compensate
    // the rounded second product when its error can exceed the tolerance.
    long double signed_distance(Point a) const {
        const auto d = a - p;
        const auto product = v.y * d.x;
        constexpr auto safe = geometry_eps / (4 * std::numeric_limits<long double>::epsilon());
        if (std::abs(product) <= safe) return v.x * d.y - product;
        const auto error = std::fma(-v.y, d.x, product);
        return std::fma(v.x, d.y, -product) + error;
    }

    // Classify a relative to the oriented line as left (1), on (0), or right (-1).
    int toleft(Point a) const { return geometry_sign(signed_distance(a)); }

    // Return the unique intersection or nullopt for parallel or coincident lines.
    std::optional<Point> inter(const Line& other) const {
        const auto divisor = v.cross(other.v);
        if (is_zero(divisor)) return std::nullopt;
        return p + v * ((other.p - p).cross(other.v) / divisor);
    }

    // Return the orthogonal projection of a onto the line.
    Point projection(Point a) const { return p + v * (a - p).dot(v); }

    // Return the perpendicular distance from a to the line.
    long double dis(Point a) const { return std::abs(signed_distance(a)); }
};

struct Segment {
    Point a, b;

    // Store the two endpoints of a closed segment, allowing equal endpoints.
    Segment(Point a, Point b) : a(a), b(b) {}

    // Reuse the oriented cross product when scanning polygon edges.
    static long double squared(Point u, Point d, long double side) {
        const auto projection = u.dot(d);
        if (projection <= 0) return u.len2();
        const auto length2 = d.len2();
        if (projection >= length2) return (u - d).len2();
        return side * side / length2;
    }

    // Return the minimum squared distance to a point, including degenerate segments.
    long double dis_point_squared(Point p) const {
        const auto u = p - a, d = b - a;
        return squared(u, d, d.cross(u));
    }

    // Return the distance to this closed segment.
    long double dis_point(Point p) const { return std::sqrt(dis_point_squared(p)); }

    // Check membership on the closed segment within the distance tolerance.
    bool is_on(Point p) const { return dis_point_squared(p) <= geometry_eps * geometry_eps; }

    // Check whether the infinite line touches, crosses, or contains the segment.
    bool is_inter_line(const Line& line) const { return line.toleft(a) * line.toleft(b) <= 0; }

    // Check whether closed segments share any point, including collinear overlaps.
    bool is_inter_segment(const Segment& other) const {
        if (is_on(other.a) || is_on(other.b) || other.is_on(a) || other.is_on(b)) return true;
        const auto d = b - a, e = other.b - other.a;
        const auto u = d.cross(other.a - a), v = d.cross(other.b - a);
        const auto x = e.cross(a - other.a), y = e.cross(b - other.a);
        return ((u < 0 && v > 0) || (u > 0 && v < 0))
            && ((x < 0 && y > 0) || (x > 0 && y < 0));
    }

    // Return the minimum distance between two closed segments, zero if they meet.
    long double dis_segment(const Segment& other) const {
        if (is_inter_segment(other)) return 0;
        return std::min({dis_point(other.a), dis_point(other.b),
                         other.dis_point(a), other.dis_point(b)});
    }
};

// Return the unique segment-line intersection or nullopt for no point or overlap.
inline std::optional<Point> segment_line_inter(const Segment& segment, const Line& line) {
    const auto a = line.v.cross(segment.a - line.p);
    const auto b = line.v.cross(segment.b - line.p);
    if (is_zero(a) && is_zero(b)) {
        if (segment.a == segment.b) return segment.a;
        return std::nullopt;
    }
    if (is_zero(a)) return segment.a;
    if (is_zero(b)) return segment.b;
    if ((a > 0) == (b > 0)) return std::nullopt;
    return segment.a + (segment.b - segment.a) * (a / (a - b));
}

struct Polygon {
    std::vector<Point> points;

    // Supply cyclic vertices without repeating the first at the end.
    explicit Polygon(std::vector<Point> vertices = {}) : points(std::move(vertices)) {}

    // Return the next valid vertex index with wraparound.
    std::size_t nxt(std::size_t i) const { return i + 1 == points.size() ? 0 : i + 1; }

    // Return the previous valid vertex index with wraparound.
    std::size_t pre(std::size_t i) const { return i ? i - 1 : points.size() - 1; }

    // Compute signed area in O(n), positive for counterclockwise order.
    long double area() const {
        long double sum = 0;
        for (std::size_t i = 2; i < points.size(); ++i)
            sum += (points[i - 1] - points[0]).cross(points[i] - points[0]);
        return sum / 2;
    }

    // For a simple polygon check consistent turns in O(n), accepting collinear edges.
    bool is_convex() const {
        int turn = 0;
        for (std::size_t i = 0; i < points.size(); ++i) {
            const int side = (points[i] - points[pre(i)]).toleft(points[nxt(i)] - points[i]);
            if (side && turn && turn != side) return false;
            if (side) turn = side;
        }
        return true;
    }

    // Compute signed winding and minimum squared edge distance in one scan.
    // On the boundary return nullopt and set best to zero.
    std::optional<int> scan(Point p, long double& best) const {
        best = std::numeric_limits<long double>::infinity();
        int winding = 0;
        for (std::size_t i = 0; i < points.size(); ++i) {
            const auto a = points[i], b = points[nxt(i)];
            const auto d = b - a, u = p - a;
            const auto side = d.cross(u);
            best = std::min(best, Segment::squared(u, d, side));
            if (best <= geometry_eps * geometry_eps) {
                best = 0;
                return std::nullopt;
            }
            if (a.y <= p.y && p.y < b.y && side > 0) ++winding;
            if (b.y <= p.y && p.y < a.y && side < 0) --winding;
        }
        return winding;
    }

    // Return signed winding around p in O(n), or nullopt on the boundary.
    std::optional<int> winding_number(Point p) const {
        long double ignored;
        return scan(p, ignored);
    }

    // Classify p by even-odd parity in O(n) as outside (0), boundary (1), or inside (2).
    int is_in(Point p) const {
        const auto winding = winding_number(p);
        return !winding ? 1 : (*winding % 2 ? 2 : 0);
    }
};

// Return a strict counterclockwise polygon hull of finite real points in O(n log n).
inline Polygon convex_hull_polygon(std::vector<Point> points) {
    // Strict lexicographic order keeps sorting well-defined near the tolerance.
    std::sort(points.begin(), points.end(), [](Point a, Point b) {
        return a.x == b.x ? a.y < b.y : a.x < b.x;
    });
    // Remove exact duplicate coordinates before constructing chains.
    points.erase(std::unique(points.begin(), points.end(), [](Point a, Point b) {
        return a.x == b.x && a.y == b.y;
    }), points.end());
    if (points.size() < 3) return Polygon(std::move(points));
    std::vector<Point> hull;
    hull.reserve(points.size() + 1);
    for (int pass = 0; pass < 2; ++pass) {
        const auto start = hull.size();
        for (Point p : points) {
            while (hull.size() >= start + 2) {
                const auto a = hull[hull.size() - 2];
                if ((hull.back() - a).cross(p - a) > 0) break;
                hull.pop_back();
            }
            hull.push_back(p);
        }
        hull.pop_back();
        if (!pass) std::reverse(points.begin(), points.end());
    }
    return Polygon(std::move(hull));
}

// Sort by angle in [-pi, pi], then by distance, about origin or the lowest-left
// input point. O(n log n) comparisons and O(n) trigonometric evaluations.
inline std::vector<Point> polar_sort(std::vector<Point> points,
                                     std::optional<Point> origin = std::nullopt) {
    if (points.empty()) return points;
    if (!origin) {
        // Select the smallest y, breaking ties by x.
        origin = *std::min_element(points.begin(), points.end(), [](Point a, Point b) {
            return a.y == b.y ? a.x < b.x : a.y < b.y;
        });
    }
    struct Entry {
        long double angle, distance;
        std::size_t index;
    };
    std::vector<Entry> order;
    order.reserve(points.size());
    for (std::size_t i = 0; i < points.size(); ++i) {
        const auto d = points[i] - *origin;
        order.push_back({d.angle(), d.len2(), i});
    }
    // Compare cached angles and squared radii to avoid trigonometry during sorting.
    std::sort(order.begin(), order.end(), [](const Entry& a, const Entry& b) {
        return a.angle == b.angle ? a.distance < b.distance : a.angle < b.angle;
    });
    std::vector<Point> sorted;
    sorted.reserve(points.size());
    for (const auto& item : order) sorted.push_back(points[item.index]);
    return sorted;
}

// Return distance to the filled polygon in O(n), or infinity for an empty polygon.
inline long double distance_point_to_polygon(Point p, const Polygon& polygon) {
    long double best;
    const auto winding = polygon.scan(p, best);
    return !winding || *winding % 2 ? 0 : std::sqrt(best);
}

// Rotate a copy counterclockwise about origin by angle radians in O(n).
inline Polygon rotate_polygon(Polygon polygon, Point origin, long double angle) {
    const auto c = std::cos(angle), s = std::sin(angle);
    for (auto& point : polygon.points) {
        const auto d = point - origin;
        point = origin + Point(d.x * c - d.y * s, d.x * s + d.y * c);
    }
    return polygon;
}

struct Circle {
    Point c;
    long double r;

private:
    // Keep an absolute floor. For two circles the smaller local scale matters,
    // since scaling by the larger radius could hide an entire small circle.
    static long double tolerance(long double scale) {
        return std::max(geometry_eps, 4 * std::numeric_limits<long double>::epsilon() * scale);
    }

    // Compare the three triangle sides d, small, large without forming large + small.
    static int classify(long double d, long double small, long double large) {
        const auto gap = large - small;
        if (is_zero(d) && is_zero(gap)) return 5;
        const auto eps = tolerance(std::min(d, small));
        const auto outside = (d - large) - small;
        if (outside > eps) return 0;
        if (std::abs(outside) <= eps) return 1;
        const auto inside = d >= small ? (d - large) + small : d - gap;
        if (std::abs(inside) <= eps) return 3;
        return inside < 0 ? 4 : 2;
    }

public:
    // Construct a circle from its center and a nonnegative radius.
    Circle(Point center, long double radius) : c(center), r(radius) {
        if (r < 0) throw std::invalid_argument("Negative radius");
    }

    // Return the area enclosed by the circumference.
    long double area() const { return geometry_pi * r * r; }

    // Classify p as outside (0), on the circumference (1), or inside (2).
    int contain_point(Point p) const {
        const auto delta = c.dis(p) - r;
        return is_zero(delta, tolerance(r)) ? 1 : (delta < 0 ? 2 : 0);
    }

    // Return 0 apart, 1 externally tangent, 2 crossing, 3 internally tangent,
    // 4 strictly nested, or 5 coincident.
    int relation(const Circle& other) const {
        return classify(c.dis(other.c), std::min(r, other.r), std::max(r, other.r));
    }

    // Return all isolated intersections with another circumference, or an empty
    // vector for disjoint circles and coincident positive-radius circles.
    std::vector<Point> inter(const Circle& other) const {
        const auto d = c.dis(other.c);
        const auto small = std::min(r, other.r), large = std::max(r, other.r);
        const int kind = classify(d, small, large);
        if (kind == 5 && r == 0 && other.r == 0) return {c};
        if (kind == 0 || kind == 4 || kind == 5 || d == 0) return {};
        // Measure the chord from the smaller circle. Factor the difference
        // of the two largest squared sides before dividing by d.
        const auto axis = (other.c - c) / d;
        const auto origin = r <= other.r ? c : other.c;
        const auto toward = r <= other.r ? axis : -axis;
        if (kind != 2) return {origin + toward * (kind == 1 ? small : -small)};
        const auto x = std::max(d, small), y = std::min(d, small), gap = x - large;
        const auto a = (gap / d) * (x / 2 + large / 2) + (y / d) * (y / 2);
        const auto mid = origin + toward * a;
        // Scaled Heron factors give the half chord even near a tangency.
        const auto h = (small / 2) * std::sqrt(((y - gap) / y) * ((y + gap) / y)
                         * (1 + (large - y) / x) * (1 + large / x + y / x));
        const auto offset = axis.perpendicular() * h;
        return {mid + offset, mid - offset};
    }

    // Return the number of intersections with an infinite line.
    int line_relation(const Line& line) const {
        const auto delta = line.dis(c) - r;
        return is_zero(delta, tolerance(r)) ? 1 : (delta < 0 ? 2 : 0);
    }

    // Return zero, one, or two intersections in increasing line-parameter order.
    std::vector<Point> line_inter(const Line& line) const {
        const auto signed_distance = line.signed_distance(c);
        const auto d = std::abs(signed_distance);
        const auto eps = tolerance(r);
        if (d - r > eps) return {};
        const auto mid = c - line.v.perpendicular() * signed_distance;
        if (is_zero(d - r, eps)) return {mid};
        const auto offset = line.v * (r * std::sqrt(((r - d) / r) * (1 + d / r)));
        return {mid - offset, mid + offset};
    }

    // Pass a nonzero ray direction. Return forward intersections nearest first.
    std::vector<Point> ray_inter(Point origin, Point direction) const {
        const Line line(origin, direction);
        std::vector<Point> result;
        for (Point p : line_inter(line))
            if ((p - origin).dot(line.v) >= -geometry_eps) result.push_back(p);
        return result;
    }

    // Return circumference intersections on the closed segment, including point segments.
    std::vector<Point> segment_inter(const Segment& s) const {
        std::vector<Point> result;
        const auto d = s.b - s.a;
        if (d.x == 0 && d.y == 0) {
            if (contain_point(s.a) == 1) result.push_back(s.a);
        } else {
            const Line line(s.a, d);
            for (Point p : line_inter(line))
                if ((p - s.a).dot(line.v) >= -geometry_eps &&
                    (p - s.b).dot(line.v) <= geometry_eps) result.push_back(p);
        }
        return result;
    }
};

// For positive radius return the tangent lines through p, or none if inside.
inline std::vector<Line> tangent_of_circle(Point p, const Circle& circle) {
    if (circle.r <= 0) throw std::invalid_argument("Tangents need a positive radius");
    const auto axis = circle.c - p;
    const auto d = axis.len();
    const auto eps = std::max(geometry_eps, 4 * std::numeric_limits<long double>::epsilon() * circle.r);
    if (d == 0 || d - circle.r < -eps) return {};
    if (is_zero(d - circle.r, eps)) return {Line(p, axis.perpendicular())};
    const auto unit = axis / d;
    const auto sine = circle.r / d;
    const auto along = unit * std::sqrt(((d - circle.r) / d) * (1 + sine));
    const auto normal = unit.perpendicular() * sine;
    return {Line(p, along + normal), Line(p, along - normal)};
}

// Return the perpendicular bisector of two distinct points.
inline Line perpendicular_bisector(Point a, Point b) {
    return Line((a + b) / 2, (b - a).perpendicular());
}

// For nonzero rays pa and pb return their internal angle bisector.
// Opposite rays use a perpendicular to pa.
inline Line angle_bisector(Point p, Point a, Point b) {
    const auto first = (a - p).normalize(), second = (b - p).normalize();
    if (first.len2() == 0 || second.len2() == 0)
        throw std::invalid_argument("An angle needs two nonzero rays");
    const auto direction = first + second;
    return Line(p, is_zero(direction.len()) ? first.perpendicular() : direction);
}

}  // namespace cp

#endif  // CP_GEOMETRY_GEOMETRY_HPP
