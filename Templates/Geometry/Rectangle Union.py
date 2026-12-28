"""Sweep axis-aligned rectangles, including shared edges and holes."""


# For integer (x1,y1,x2,y2) rectangles, return (union area, union perimeter).
# Either corner order is accepted. Ignore zero-area rectangles. O(n log n)
# time, O(n) space. Perimeter includes the boundary of every hole.
# Set cache_spans=True to cache one extra width per tree node for repeated pulls.
def rectangle_union(rectangles, *, cache_spans=False):
    events = []
    levels = set()
    for x1, y1, x2, y2 in rectangles:
        if x1 == x2 or y1 == y2:
            continue
        if x2 < x1:
            x1, x2 = x2, x1
        if y2 < y1:
            y1, y2 = y2, y1
        # At one x, add before removing. Covered lengths first increase and
        # then decrease, so their absolute changes count the exposed boundary.
        events.append((x1, -1, y1, y2))
        events.append((x2, 1, y1, y2))
        levels.add(y1)
        levels.add(y2)
    if not events:
        return 0, 0
    events.sort()
    ys = sorted(levels)
    del levels
    n = len(ys) - 1
    base = 1 << (n-1).bit_length()
    index = {y: i+base for i, y in enumerate(ys)}
    size = 2*base
    cover = [0] * size
    length = [0] * size
    parts = [0] * size
    ends = bytearray(size)
    span = None
    if cache_spans:
        span = [0] * size
        for i in range(n):
            span[base+i] = ys[i+1] - ys[i]
        for i in range(base-1, 0, -1):
            span[i] = span[2*i] + span[2*i+1]

    # Pull node v at a level covering width leaf slots. A covered node never
    # overlaps the padding. Bit 0 marks the lower end and bit 1 the upper end.
    def pull(v, width):
        if cover[v]:
            if span is None:
                lo = v*width - base
                length[v] = ys[lo+width] - ys[lo]
            else:
                length[v] = span[v]
            parts[v] = 1
            ends[v] = 3
        elif v >= base:
            length[v] = parts[v] = ends[v] = 0
        else:
            left = 2*v
            right = left+1
            length[v] = length[left] + length[right]
            parts[v] = parts[left] + parts[right] - ((ends[left] >> 1) & ends[right])
            ends[v] = (ends[left] & 1) | (ends[right] & 2)

    area = perimeter = 0
    prev = events[0][0]
    for x, kind, lo, hi in events:
        dx = x - prev
        old = length[1]
        area += old * dx
        perimeter += 2 * parts[1] * dx
        l, r = index[lo], index[hi]
        a, b = l >> 1, (r-1) >> 1
        width = 1
        while l < r:
            if l & 1:
                cover[l] -= kind
                pull(l, width)
                l += 1
            if r & 1:
                r -= 1
                cover[r] -= kind
                pull(r, width)
            l >>= 1
            r >>= 1
            width <<= 1
        width = 2
        while a:
            pull(a, width)
            if a != b:
                pull(b, width)
            a >>= 1
            b >>= 1
            width <<= 1
        perimeter += abs(length[1] - old)
        prev = x
    return area, perimeter
