"""One layer of a partition DP with nondecreasing leftmost optimal splits."""


# For first <= r <= n, minimize previous[l] + cost(l, r) over first-1 <= l < r.
# Use zero-based [l,r) costs and a previous layer valid for all candidate l.
# For g nonempty groups pass first=g, starting with previous[r]=cost(0,r) for one.
# Require nondecreasing minimizing l. Return n+1 entries, with unused prefix None by default.
# Set return_argmin=True for (values, splits), using -1 for unused splits.
# O(n log(n+1)) cost calls, O(n) result space and O(log(n+1)) stack space.
# Use fill=0 for integer-only layers to keep a homogeneous result list.
def divide_conquer_dp(previous, cost, first=1, *, return_argmin=False, fill=None):
    n = len(previous) - 1
    if not 1 <= first <= n + 1:
        raise ValueError("Expected a prefix layer and 1 <= first <= n+1")
    values = [fill] * (n + 1)
    splits = [-1] * (n + 1) if return_argmin else None
    stack = [(first, n, first - 1, n - 1)] if first <= n else []
    while stack:
        left, right, low, high = stack.pop()
        mid = (left + right) // 2
        arg = low
        best = previous[low] + cost(low, mid)
        for i in range(low + 1, min(mid, high + 1)):
            value = previous[i] + cost(i, mid)
            if value < best:
                best, arg = value, i
        values[mid] = best
        if return_argmin:
            splits[mid] = arg
        if mid < right:
            stack.append((mid + 1, right, arg, high))
        if left < mid:
            stack.append((left, mid - 1, low, arg))
    return (values, splits) if return_argmin else values
