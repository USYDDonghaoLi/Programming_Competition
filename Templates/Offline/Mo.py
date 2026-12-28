"""Static offline range queries. All intervals are zero-based and half-open."""

from math import isqrt
from sys import maxsize


# Supply q ranges [left, right) in [0, n] and an initially empty window.
# With answer(), add(i) and remove(i) update external state. Return a snapshot.
# Without answer(), use add(i, total) and remove(i, total) returning the new
# immutable total. Pass initial=... for the empty window (default 0).
# Separate left callbacks follow the same convention for order-sensitive results.
# Set block_size to override the width derived from the covered span.
# Return results in input order and empty the window. Sorting costs O(q log q).
# With block width B the scan uses O(q*B + n*ceil(n/B)) moves and O(q) space.
def mo_queries(
    n, queries, add, remove, answer=None, *, add_left=None, remove_left=None,
    block_size=None, initial=0
):
    if n < 0 or (block_size is not None and
                 (not isinstance(block_size, int) or block_size < 1)):
        raise ValueError("Expected a nonnegative length and a positive block size")
    queries = list(queries)
    q = len(queries)
    if not q:
        return []
    if add_left is None:
        add_left = add
    if remove_left is None:
        remove_left = remove

    origin, end, min_right, longest = n, 0, n, 0
    for i, pair in enumerate(queries):
        left, right = pair
        if not isinstance(pair, (tuple, list)):
            queries[i] = (left, right)
        if not 0 <= left <= right <= n:
            raise IndexError("Invalid half-open query")
        if left < origin:
            origin = left
        if right > end:
            end = right
        if right < min_right:
            min_right = right
        if right - left > longest:
            longest = right - left
    if not longest:
        if answer is None:
            return [initial] * q
        return [answer() for _ in range(q)]

    span = end - origin
    width = block_size or max(1, isqrt(span * span // q))
    # A fixed right endpoint or a narrow diagonal favors monotone left endpoints.
    if block_size is None and (min_right == end or longest <= width):
        width = 1

    # Keep the entire sort key in one machine integer on PyPy when possible.
    stride = end - min_right + 1
    if (span // width + 1) * stride * q <= maxsize:
        order = []
        for i, (left, right) in enumerate(queries):
            block = (left - origin) // width
            r = end - right if block & 1 else right - min_right
            order.append((block * stride + r) * q + i)
        order.sort()
        for j, code in enumerate(order):
            order[j] = code % q
    else:
        # Sort indices by the same snake order without multiplying large fields.
        def key(i):
            left, right = queries[i]
            block = (left - origin) // width
            return block, -right if block & 1 else right

        order = sorted(range(q), key=key)

    result = [None] * q
    lo = hi = origin
    # Dispatch once. Keep the accumulator local and avoid per-move wrappers.
    if answer is None:
        total = initial
        for i in order:
            left, right = queries[i]
            if lo == hi or right <= lo or hi <= left or left == right:
                while hi > lo:
                    hi -= 1
                    total = remove(hi, total)
                lo = hi = left
            while lo > left:
                lo -= 1
                total = add_left(lo, total)
            while hi < right:
                total = add(hi, total)
                hi += 1
            while lo < left:
                total = remove_left(lo, total)
                lo += 1
            while hi > right:
                hi -= 1
                total = remove(hi, total)
            result[i] = total
        while hi > lo:
            hi -= 1
            total = remove(hi, total)
        return result

    for i in order:
        left, right = queries[i]
        if lo == hi or right <= lo or hi <= left or left == right:
            while hi > lo:
                hi -= 1
                remove(hi)
            lo = hi = left
        while lo > left:
            lo -= 1
            add_left(lo)
        while hi < right:
            add(hi)
            hi += 1
        while lo < left:
            remove_left(lo)
            lo += 1
        while hi > right:
            hi -= 1
            remove(hi)
        result[i] = answer()
    while hi > lo:
        hi -= 1
        remove(hi)
    return result


# Sum contribution(value, frequency) once per distinct hashable value in each [l, r).
# The callback receives original values and must return zero for frequency zero.
# Compress keys in expected O(n) time and space. Return Mo's results in input order.
# Use cache_deltas=True for expensive pure functions of a key and its frequency.
# It evaluates each positive frequency once, using n extra entries across all keys.
# Pass block_size to override the same automatic width as mo_queries.
def mo_frequency_sums(values, queries, contribution, *, cache_deltas=False, block_size=None):
    if cache_deltas and not hasattr(queries, "__len__"):
        queries = list(queries)
    if hasattr(queries, "__len__") and len(queries) == 0:
        return []
    index = {}
    ids = [index.setdefault(value, len(index)) for value in values]
    counts = [0] * len(index)

    if cache_deltas:
        for key in ids:
            counts[key] += 1
        # Each key owns a contiguous run. Reuse its count as the next delta index.
        deltas = []
        for value, key in index.items():
            limit = counts[key]
            counts[key] = len(deltas)
            previous = 0
            for frequency in range(1, limit + 1):
                current = contribution(value, frequency)
                deltas.append(current - previous)
                previous = current
        del index

        # Advance this key by one frequency and consume the corresponding delta.
        def add_cached(i, total):
            key = ids[i]
            pos = counts[key]
            total += deltas[pos]
            counts[key] = pos + 1
            return total

        # Undo the last delta for this key.
        def remove_cached(i, total):
            key = ids[i]
            pos = counts[key] - 1
            total -= deltas[pos]
            counts[key] = pos
            return total

        return mo_queries(len(ids), queries, add_cached, remove_cached,
                          block_size=block_size)
    del index

    # Insert the element at index i and update only its contribution.
    def add(i, total):
        value = values[i]
        key = ids[i]
        count = counts[key]
        total += contribution(value, count + 1) - contribution(value, count)
        counts[key] = count + 1
        return total

    # Remove one active occurrence at index i and undo its marginal contribution.
    def remove(i, total):
        value = values[i]
        key = ids[i]
        count = counts[key]
        total += contribution(value, count - 1) - contribution(value, count)
        counts[key] = count - 1
        return total

    return mo_queries(len(values), queries, add, remove, block_size=block_size)
