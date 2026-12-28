"""Find first successful prefixes for many monotone predicates on one event stream."""


# reset() clears state. apply(i) appends event i (zero-based). check(j) reads
# query j and must stay true after its first success. Return prefix lengths
# in [0, steps], using steps+1 if never true. O(log(steps+2)) sweeps.
def parallel_binary_search(q, steps, reset, apply, check):
    if q < 0 or steps < 0:
        raise ValueError("Negative size")
    if not q:
        return []
    lo = [-1] * q
    hi = [steps + 1] * q
    link = [-1] * q
    # Reuse a large sparse bucket array. Dense sweeps favor bulk initialization.
    sparse = q <= steps // 8
    if sparse:
        head = [-1] * (steps+1)
    while True:
        last = -1
        if not sparse:
            head = [-1] * (steps+1)
        for j in range(q):
            if lo[j] + 1 < hi[j]:
                mid = (lo[j] + hi[j]) // 2
                link[j], head[mid] = head[mid], j
                if mid > last:
                    last = mid
        if last < 0:
            return hi
        reset()
        for k in range(last + 1):
            if k:
                apply(k-1)
            j = head[k]
            if sparse and j >= 0:
                head[k] = -1
            while j >= 0:
                if check(j):
                    hi[j] = k
                else:
                    lo[j] = k
                j = link[j]
