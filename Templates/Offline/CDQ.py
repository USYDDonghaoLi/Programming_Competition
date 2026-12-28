"""Offline three-dimensional dominance counting by CDQ divide and conquer."""

from operator import itemgetter


# Pass an iterable of integer triples. Result[i] counts indices j with all
# three coordinates <= point i's, in original input order. Equal points at
# other indices always count. Pass include_self=True to count i as well.
# O(n log^2 n) time and O(n) space, without modifying the input.
def dominance_counts_3d(points, include_self=False):
    ordered = sorted((x, y, z, i) for i, (x, y, z) in enumerate(points))
    if not ordered:
        return []

    # Only earlier distinct triples can contribute to a point in lexicographic order.
    # Equal triples share one mutable [y, z, multiplicity, earlier count] row.
    original = [None] * len(ordered)
    rows = []
    previous = None
    for x, y, z, i in ordered:
        if previous != (x, y, z):
            previous = (x, y, z)
            row = [y, z, 1, 0]
            rows.append(row)
        else:
            row[2] += 1
        original[i] = row
    del ordered

    # Compress z to positive Fenwick indices, preserving ties.
    size = 0
    last_z = None
    for row in sorted(rows, key=itemgetter(1)):
        if not size or row[1] != last_z:
            last_z = row[1]
            size += 1
        row[1] = size
    tree = [0] * (size + 1)
    work = [None] * len(rows)

    # Count internal contributions in the nonempty range [lo, hi), then leave
    # it sorted by y. The Fenwick tree is empty on entry and on return.
    def divide(lo, hi):
        if hi - lo == 1:
            return
        mid = (lo + hi) // 2
        divide(lo, mid)
        divide(mid, hi)

        left = out = lo
        touched = []
        for right in range(mid, hi):
            target = rows[right]
            while left < mid and rows[left][0] <= target[0]:
                source = rows[left]
                k, weight = source[1], source[2]
                while k <= size:
                    if not tree[k]:
                        touched.append(k)
                    tree[k] += weight
                    k += k & -k
                work[out] = source
                left += 1
                out += 1
            if left > lo:
                k = target[1]
                total = 0
                while k:
                    total += tree[k]
                    k &= k - 1
                target[3] += total
            work[out] = target
            out += 1

        work[out:hi] = rows[left:mid]
        rows[lo:hi] = work[lo:hi]
        for k in touched:
            tree[k] = 0

    divide(0, len(rows))
    # Drop the recursive closure promptly between large independent batches.
    divide = None
    subtract = 0 if include_self else 1
    return [weight + earlier - subtract for _, _, weight, earlier in original]
