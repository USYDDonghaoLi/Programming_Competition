from array import array as _arc_array


# Pass N >= 0 and directed pairs (u, v) with 0 <= u, v < N.
# Return strongly connected components in topological order in O(N + M) time and space.
def scc(N, edges, *, narrow=False):
    assert N >= 0
    # narrow=True packs discovery times, low links and component IDs into int32.
    if narrow and N > 0x7fffffff:
        raise OverflowError("Too many vertices for compact indices")
    # Flat rows keep insertion order, including parallel arcs and loops.
    offset = _arc_array("I", [0]) * (N + 1)
    if not isinstance(edges, (list, tuple)):
        edges = list(edges)
    for u, v in edges:
        assert 0 <= u < N and 0 <= v < N
        offset[u] += 1
    for u in range(1, N + 1):
        offset[u] += offset[u - 1]
    to = _arc_array("I", [0]) * offset[N]
    # Fill backwards to turn row ends into starts without an extra cursor copy.
    for u, v in reversed(edges):
        offset[u] -= 1
        to[offset[u]] = v
    del edges

    # Iterative Tarjan. Each active vertex owns one cursor, even for dense graphs.
    unseen = _arc_array("i", [-1]) if narrow else [-1]
    order = unseen * N
    low = unseen * N
    cursor = offset[:-1]
    active = []
    ids = unseen * N
    time = count = 0
    for root in range(N):
        if order[root] != -1:
            continue
        stack = [root]
        while stack:
            v = stack[-1]
            if order[v] == -1:
                order[v] = low[v] = time
                time += 1
                active.append(v)
            if cursor[v] < offset[v + 1]:
                u = to[cursor[v]]
                cursor[v] += 1
                if order[u] == -1:
                    stack.append(u)
                elif ids[u] == -1 and order[u] < low[v]:
                    low[v] = order[u]
                continue
            stack.pop()
            if low[v] == order[v]:
                while True:
                    u = active.pop()
                    ids[u] = count
                    if u == v:
                        break
                count += 1
            if stack and low[v] < low[stack[-1]]:
                low[stack[-1]] = low[v]

    del order, low, cursor, offset, to
    # Tarjan emits sinks first. Reverse the component order and sort members by index.
    groups = [[] for _ in range(count)]
    for v, component in enumerate(ids):
        groups[count - 1 - component].append(v)
    return groups
