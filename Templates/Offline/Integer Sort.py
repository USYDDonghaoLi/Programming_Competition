"""Stable integer ordering and coordinate compression. No external imports."""

from sys import implementation as _sort_runtime, maxsize as _sort_max


# Stable ID order for a sequence of numeric keys. radix=None selects the
# PyPy fast path for large bounded integers. False always uses comparison.
# True also permits small radix batches. Wide or noninteger keys fall back.
def integer_order(keys, *, reverse=False, radix=None, workspace=None):
    if workspace is keys:
        raise ValueError("Pass a separate workspace")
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
    # A workspace is an optional caller-owned list. Keep returned IDs
    # independent even if an odd number of digit passes swaps the buffers.
    if workspace is None:
        work = [0] * n
    else:
        work = workspace
        if len(work) != n:
            work[:] = [0] * n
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
    return order.copy() if order is workspace else order


# Return a sorted list without mutating values. Ties retain input order.
def integer_sort(values, *, reverse=False, radix=None, workspace=None):
    if workspace is values:
        raise ValueError("Pass a separate workspace")
    data = list(values)
    return [data[i] for i in integer_order(data, reverse=reverse, radix=radix, workspace=workspace)]


# Map ordered integer keys to zero-based ranks. Return (ranks, unique_values).
def compress_integers(values, *, radix=None):
    data = list(values)
    ranks, unique = [0] * len(data), []
    for i in integer_order(data, radix=radix):
        if not unique or data[i] != unique[-1]:
            unique.append(data[i])
        ranks[i] = len(unique) - 1
    return ranks, unique
