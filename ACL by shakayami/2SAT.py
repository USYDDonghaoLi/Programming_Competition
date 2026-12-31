from array import array as _arc_array


# Pass n >= 0 and clauses (i, f, j, g) meaning (x[i] == f) OR (x[j] == g).
# Use zero-based indices and boolean flags. Return a satisfying list of booleans
# or None if impossible, in O(n + number of clauses) time and space.
def two_sat(n, clause, *, narrow=False):
    assert n >= 0
    N = 2 * n
    # narrow=True packs discovery times, low links and component IDs into int32.
    if narrow and N > 0x7fffffff:
        raise OverflowError("Too many vertices for compact indices")
    # Flat rows keep insertion order, including parallel arcs and loops.
    offset = _arc_array("I", [0]) * (N + 1)
    literals = _arc_array("I")
    for i, f, j, g in clause:
        assert 0 <= i < n and 0 <= j < n
        a, b = 2 * i + bool(f), 2 * j + bool(g)
        literals.append(a)
        literals.append(b)
        offset[a ^ 1] += 1
        offset[b ^ 1] += 1
    for u in range(1, N + 1):
        offset[u] += offset[u - 1]
    to = _arc_array("I", [0]) * offset[N]
    # Fill backwards to turn row ends into starts without an extra cursor copy.
    for i in range(len(literals) - 1, -1, -1):
        u = literals[i] ^ 1
        offset[u] -= 1
        to[offset[u]] = literals[i ^ 1]
    del literals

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
    # The literal in the earlier sink component can be made true.
    answer = []
    for i in range(0, N, 2):
        if ids[i] == ids[i + 1]:
            return None
        answer.append(ids[i + 1] < ids[i])
    return answer
