# Pass N >= 0 and directed pairs (u, v) with 0 <= u, v < N.
# Return strongly connected components in topological order in O(N + M) time and space.
def scc(N, edges):
    assert N >= 0
    adj = [[] for _ in range(N)]
    for u, v in edges:
        assert 0 <= u < N and 0 <= v < N
        adj[u].append(v)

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

    # Tarjan emits sinks first. Reverse the component order and sort members by index.
    groups = [[] for _ in range(count)]
    for v, component in enumerate(ids):
        groups[count - 1 - component].append(v)
    return groups
