"""Iterative rerooting over a tree with ordered incident edges."""


# Pass n vertices and n-1 undirected (u,v) edges, each edge numbered by input order.
# merge(a,b) is associative with identity. finish(merged,u) returns u's DP value.
# lift(value,u,v,id) sends u's DP to v using edge id (e.g. to look up a weight).
# Keep callbacks pure. Incident edges are merged in input order, even on the way up.
# Return answers for all roots in O(n) space and O(n) callback invocations.
def rerooting_dp(n, edges, identity, merge, lift, finish, root=0):
    if n <= 0 or not 0 <= root < n:
        raise ValueError("Expected a valid root and a nonempty tree")
    adj = [[] for _ in range(n)]
    for i, (u, v) in enumerate(edges):
        if not 0 <= u < n or not 0 <= v < n:
            raise IndexError("Invalid vertex")
        adj[u].append((v, i))
        adj[v].append((u, i))
    parent = [-1] * n
    parent[root] = root
    order = [root]
    for u in order:
        for v, _ in adj[u]:
            if v == parent[u] and u != root:
                continue
            if parent[v] != -1:
                raise ValueError("Expected a tree")
            parent[v] = u
            order.append(v)
    if len(order) != n:
        raise ValueError("Disconnected tree")

    # Messages start child-to-parent. Overwrite each with its reverse only
    # after including the old value in both the prefix and the suffix.
    msg = [identity] * n
    for u in reversed(order):
        if u == root:
            break
        total = identity
        for v, i in adj[u]:
            if v == parent[u]:
                incoming = i
            else:
                total = merge(total, msg[v])
        msg[u] = lift(finish(total, u), u, parent[u], incoming)
    result = [None] * n
    for u in order:
        # Skip prefix storage for leaves and one-child subtrees. Preserve
        # the relative order of incoming messages for noncommutative merges.
        if u != root and len(adj[u]) == 1:
            result[u] = finish(msg[u], u)
            continue
        if u != root and len(adj[u]) == 2:
            (a, i), (b, j) = adj[u]
            if a == parent[u]:
                result[u] = finish(merge(msg[u], msg[b]), u)
                msg[b] = lift(finish(msg[u], u), u, b, j)
            else:
                result[u] = finish(merge(msg[a], msg[u]), u)
                msg[a] = lift(finish(msg[u], u), u, a, i)
            continue
        prefix = [identity]
        for v, _ in adj[u]:
            prefix.append(merge(prefix[-1], msg[u if v == parent[u] else v]))
        result[u] = finish(prefix.pop(), u)
        suffix = identity
        for v, i in reversed(adj[u]):
            left = prefix.pop()
            if v == parent[u]:
                suffix = merge(msg[u], suffix)
            else:
                value = finish(merge(left, suffix), u)
                suffix = merge(msg[v], suffix)
                msg[v] = lift(value, u, v, i)
    return result
