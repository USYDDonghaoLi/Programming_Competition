"""Offline range queries interleaved with point assignments."""

from math import isfinite, isqrt
from sys import maxsize


# Use (0, index, value) for assignments and (1, l, r) for queries on [l, r).
# add(i, x) and remove(i, x) maintain an initially empty, order-independent state.
# answer() returns a snapshot. Return results in input order and empty the state.
# Consume any event stream once. The input array is never modified.
# None or "auto" balances spatial and time moves. A positive block_size wins.
# block_factor scales the cube-root term. Try a larger value for cheap callbacks.
# time_first=True sorts by time block, left block, then right endpoint.
# time_block_size sets that time width explicitly and implies time_first.
# history=True stores one extra old value per update instead of swapping.
# tune=True tries several schedules, weighting each time move by time_cost
# plus the estimated cost of two callbacks when the changed index is active.
# It spends extra sorts and O(q) scratch space without invoking any callbacks.
# With n events over n values, the default uses O(n**(5/3)) moves and O(n) space.
# radix=None selects by runtime and batch size. False keeps comparison sorting.
def mo_with_updates(values, operations, add, remove, answer, block_size=None, *,
                    block_factor=1.35, time_first=False, time_block_size=None,
                    history=False, tune=False, time_cost=2.0, radix=None):
    if block_size == "auto":
        block_size = None
    if block_size is not None and (not isinstance(block_size, int) or block_size < 1):
        raise ValueError("Expected a positive integer block size")
    if time_block_size is not None:
        if not isinstance(time_block_size, int) or time_block_size < 1:
            raise ValueError("Expected a positive integer time block size")
        time_first = True
    if not (isfinite(block_factor) and block_factor > 0 and isfinite(time_cost) and time_cost >= 0):
        raise ValueError("Expected a positive finite factor and a nonnegative finite time cost")

    a = list(values)
    n = len(a)
    positions, changes = [], []
    lefts, rights, times = [], [], []
    origin, end, longest = n, 0, 0
    for kind, p, x in operations:
        if kind == 0:
            if not 0 <= p < n:
                raise IndexError("Invalid assignment index")
            positions.append(p)
            changes.append(x)
        elif kind == 1:
            if not 0 <= p <= x <= n:
                raise IndexError("Invalid half-open range")
            lefts.append(p)
            rights.append(x)
            times.append(len(positions))
            if p < origin:
                origin = p
            if x > end:
                end = x
            if x - p > longest:
                longest = x - p
        else:
            raise ValueError("Unknown operation")
    q = len(lefts)
    if not longest:
        return [answer() for _ in range(q)]

    # Assignments after the last query cannot affect any snapshot.
    u = times[-1]
    span = end - origin
    # For a local workload, compact the already parsed history in place.
    # Writes outside the covered span cannot be observed by any query.
    if u and 2 * span < n:
        read = kept = 0
        for i, stop in enumerate(times):
            while read < stop:
                p = positions[read]
                if origin <= p < end:
                    positions[kept] = p
                    changes[kept] = changes[read]
                    kept += 1
                read += 1
            times[i] = kept
        u = kept
    del positions[u:], changes[u:]
    base = max(1, isqrt(span * span // q))
    width = block_size
    if width is None:
        if u:
            scaled = block_factor * (span * span * u / q) ** (1 / 3)
            width = max(base, round(min(span, scaled)))
        else:
            width = 1 if longest <= base or min(rights) == end else base

    # Return a stable permutation of query IDs for this candidate width.
    def schedule(b, by_time):
        side = span // b + 1
        tb = time_block_size or max(1, b // 2)
        if not u:
            by_time = False
        rows = u // tb + 1 if by_time else side
        last = span + 1 if by_time or not u else u + 1
        cols = side if u else 1
        if rows * cols * last > maxsize:
            # Use separate fields for widths that exceed a machine-word key.
            def key(i):
                j = (lefts[i] - origin) // b
                r = rights[i] - origin
                t = times[i]
                if not u:
                    return j, -r if j & 1 else r
                if by_time:
                    j, k, t = t // tb, j, r
                else:
                    k = r // b
                return j, -k if j & 1 else k, -t if (j ^ k) & 1 else t

            return sorted(range(q), key=key)
        order = []
        if not u:
            for i in range(q):
                j = (lefts[i] - origin) // b
                r = end - rights[i] if j & 1 else rights[i] - origin
                order.append(j * last + r)
        else:
            for i in range(q):
                j = (lefts[i] - origin) // b
                r = rights[i] - origin
                t = times[i]
                if by_time:
                    j, k, t = t // tb, j, r
                else:
                    k = r // b
                second = side - 1 - k if j & 1 else k
                third = last - 1 - t if (j ^ k) & 1 else t
                order.append((j * side + second) * last + third)
        order = _cp_mo_order(order, radix)
        return order

    # Score actual endpoint distances and estimate time costs for uniform updates.
    def score(order):
        l = r = 0
        t = u if history else 0
        cost = 0.0
        for i in order:
            x, y, z = lefts[i], rights[i], times[i]
            overlap = max(0, min(y, r) - max(x, l))
            cost += r - l + y - x - 2 * overlap
            cost += abs(z - t) * (time_cost + (2 * (r - l) / n if overlap else 0))
            l, r, t = x, y, z
        return cost + r - l

    order = schedule(width, time_first)
    if tune and q > 1:
        best = score(order)
        widths = [width]
        if block_size is None:
            widths.extend((max(1, width * 3 // 4), min(span, width * 3 // 2)))
        for b in dict.fromkeys(widths):
            for by_time in ((False, True) if u and not time_first else (time_first,)):
                if b == width and by_time == time_first:
                    continue
                candidate = schedule(b, by_time)
                cost = score(candidate)
                if cost < best:
                    order, best = candidate, cost
        del widths

    left = right = time = 0
    if history and u:
        previous = []
        for t in range(u):
            i = positions[t]
            previous.append(a[i])
            a[i] = changes[t]
        time = u

    # Cross a single assignment, preserving membership in the active interval.
    def change(t, forward):
        i = positions[t]
        inside = left <= i < right
        if inside:
            remove(i, a[i])
        if history:
            a[i] = changes[t] if forward else previous[t]
        else:
            a[i], changes[t] = changes[t], a[i]
        if inside:
            add(i, a[i])

    result = [None] * q
    for index in order:
        l, r, t = lefts[index], rights[index], times[index]
        # Clear before replaying time when no old element can be reused.
        if left == right or right <= l or r <= left or l == r:
            while right > left:
                right -= 1
                remove(right, a[right])
            left = right = l
        while time < t:
            change(time, True)
            time += 1
        while time > t:
            time -= 1
            change(time, False)
        while left > l:
            left -= 1
            add(left, a[left])
        while right < r:
            add(right, a[right])
            right += 1
        while left < l:
            remove(left, a[left])
            left += 1
        while right > r:
            right -= 1
            remove(right, a[right])
        result[index] = answer()
    for i in range(left, right):
        remove(i, a[i])
    return result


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


# Sort raw nonnegative snake keys. A small batch can pack its stable ID into
# the unused low bits. Retain a comparison fallback for keys near maxsize.
def _cp_mo_order(keys, radix):
    n = len(keys)
    if radix is True or (radix is None and n >= 32768 and _sort_runtime.name == "pypy"):
        return _cp_integer_order(keys, radix=True)
    if n and max(keys) <= (_sort_max - n + 1) // n:
        for i, key in enumerate(keys):
            keys[i] = key * n + i
        keys.sort()
        for i, code in enumerate(keys):
            keys[i] = code % n
        return keys
    return sorted(range(n), key=keys.__getitem__)
