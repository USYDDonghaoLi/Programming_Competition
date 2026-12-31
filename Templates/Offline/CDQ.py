"""Offline three-dimensional dominance counting by CDQ divide and conquer."""

from operator import itemgetter


# Pass an iterable of integer triples. Result[i] counts indices j with all
# three coordinates <= point i's, in original input order. Equal points at
# other indices always count. Pass include_self=True to count i as well.
# O(n log^2 n) time and O(n) space, without modifying the input.
def dominance_counts_3d(points, include_self=False, *, radix=None):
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
    ids = None
    if radix is True or (radix is None and len(rows) >= 32768 and _sort_runtime.name == "pypy"):
        ids = _cp_integer_order([row[1] for row in rows], radix=True)
        by_z = (rows[i] for i in ids)
    else:
        by_z = sorted(rows, key=itemgetter(1))
    for row in by_z:
        if not size or row[1] != last_z:
            last_z = row[1]
            size += 1
        row[1] = size
    del by_z, ids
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
        # Sparse merges only clear the touched cells. A dense merge can
        # reset the entire shared buffer since each call leaves it empty.
        if len(touched) * 4 > size:
            tree[:] = [0] * (size + 1)
        else:
            for k in touched:
                tree[k] = 0

    divide(0, len(rows))
    # Drop the recursive closure promptly between large independent batches.
    divide = None
    subtract = 0 if include_self else 1
    return [weight + earlier - subtract for _, _, weight, earlier in original]


# Locally embedded so a copied snippet needs no sibling files.
from sys import implementation as _sort_runtime, maxsize as _sort_max


# Stable ID order for a sequence of numeric keys. radix=None selects the
# PyPy fast path for large bounded integers. False always uses comparison.
# True also permits small radix batches. Wide or noninteger keys fall back.
def _cp_integer_order(keys, *, reverse=False, radix=None):
    n = len(keys)
    if radix is False or (radix is None and (n < 32768 or _sort_runtime.name != "pypy")):
        return sorted(range(n), key=keys.__getitem__, reverse=reverse)
    if not n:
        return []
    lo = hi = prev = keys[0]
    ordered = True
    for x in keys:
        if type(x) is not int or x < -_sort_max - 1 or x > _sort_max:
            return sorted(range(n), key=keys.__getitem__, reverse=reverse)
        if (x > prev if reverse else x < prev):
            ordered = False
        if x < lo:
            lo = x
        if x > hi:
            hi = x
        prev = x
    if ordered:
        return list(range(n))
    if hi - lo > _sort_max:
        return sorted(range(n), key=keys.__getitem__, reverse=reverse)
    if reverse:
        keys = [hi - x for x in keys]
    elif lo < 0:
        keys = [x - lo for x in keys]
    order = list(range(n))
    work = [0] * n
    # Constant digits cannot change a stable ordering.
    limit = hi - lo if reverse or lo < 0 else hi
    for shift in range(0, limit.bit_length(), 10):
        freq = [0] * 1024
        for x in keys:
            freq[(x >> shift) & 1023] += 1
        if freq[(keys[0] >> shift) & 1023] == n:
            continue
        start = 0
        for j, count in enumerate(freq):
            freq[j] = start
            start += count
        for i in order:
            digit = (keys[i] >> shift) & 1023
            work[freq[digit]] = i
            freq[digit] += 1
        order, work = work, order
    return order
