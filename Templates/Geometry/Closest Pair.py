"""Closest pair of planar points with exact squared distances for integers."""


# Pass an iterable of (x,y). Return (distance_squared, i, j), i < j original
# zero-based indices, or None for fewer than two points. Any closest tie wins.
# O(n log n) time, O(n) space, O(log n) recursion depth. Use integer coordinates.
def closest_pair(points):
    order = sorted((x, y, i) for i, (x, y) in enumerate(points))
    n = len(order)
    if n < 2:
        return None
    for i in range(1, n):
        a, b = order[i-1], order[i]
        if a[0] == b[0] and a[1] == b[1]:
            return 0, a[2], b[2]
    scratch = [None] * n
    best = float("inf")
    pair = None

    # Offer one candidate using only squared coordinates in the original domain.
    def consider(a, b):
        nonlocal best, pair
        dx, dy = a[0] - b[0], a[1] - b[1]
        d = dx * dx + dy * dy
        if d < best:
            best = d
            pair = (a[2], b[2]) if a[2] < b[2] else (b[2], a[2])

    # On entry [lo,hi) is sorted by x. Leave it sorted by y, reusing scratch
    # for both the merge and the active strip. Each strip point has O(1) peers.
    def solve(lo, hi):
        if hi - lo <= 8:
            for i in range(lo, hi):
                for j in range(lo, i):
                    consider(order[i], order[j])
            order[lo:hi] = sorted(order[lo:hi], key=lambda p: p[1])
            return
        mid = (lo + hi) >> 1
        split = order[mid][0]
        solve(lo, mid)
        solve(mid, hi)
        i, j = lo, mid
        for k in range(lo, hi):
            if j == hi or (i < mid and order[i][1] <= order[j][1]):
                scratch[k] = order[i]
                i += 1
            else:
                scratch[k] = order[j]
                j += 1
        order[lo:hi] = scratch[lo:hi]
        end = lo
        for i in range(lo, hi):
            p = order[i]
            dx = p[0] - split
            if dx * dx >= best:
                continue
            j = end - 1
            while j >= lo:
                q = scratch[j]
                dy = p[1] - q[1]
                if dy * dy >= best:
                    break
                consider(p, q)
                j -= 1
            scratch[end] = p
            end += 1

    solve(0, n)
    solve = None
    return best, pair[0], pair[1]
