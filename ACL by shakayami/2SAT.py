# Pass n >= 0 and clauses (i, f, j, g) meaning (x[i] == f) OR (x[j] == g).
# Use zero-based indices and boolean flags. Return a satisfying list of booleans
# or None if impossible, in O(n + number of clauses) time and space.
def two_sat(n, clause):
    assert n >= 0
    N = 2 * n
    adj = [[] for _ in range(N)]
    for i, f, j, g in clause:
        assert 0 <= i < n and 0 <= j < n
        a = 2 * i + bool(f)
        b = 2 * j + bool(g)
        adj[a ^ 1].append(b)
        adj[b ^ 1].append(a)

    # Iterative Tarjan. Each active vertex owns one cursor, even for dense graphs.
    order = [-1] * N
    low = [0] * N
    cursor = [0] * N
    active = []
    ids = [-1] * N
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
            if cursor[v] < len(adj[v]):
                u = adj[v][cursor[v]]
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

    # The literal in the earlier sink component can be made true.
    answer = []
    for i in range(0, N, 2):
        if ids[i] == ids[i + 1]:
            return None
        answer.append(ids[i + 1] < ids[i])
    return answer
