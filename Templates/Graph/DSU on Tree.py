"""Sack technique for subtree statistics without recursion."""

from array import array as _sack_array


# adj is a tree of zero-based vertex IDs (undirected or children only). Start
# with an empty bag. add(v) and remove(v) insert and erase v's contribution.
# answer(u) returns a snapshot of the aggregate for u's subtree. The bag is
# empty again on return. O(n log n) updates, n queries and O(n) extra space.
# Optional clear() empties the whole bag instead of calling remove per vertex.
# Use narrow=True to pack tree indices while leaving callback values unrestricted.
def dsu_on_tree(adj, add, remove, answer, root=0, *, clear=None, narrow=False):
    offsets = getattr(adj, "offset", None) if hasattr(adj, "to") else None
    n = len(adj)
    if not 0 <= root < n:
        raise ValueError("Invalid root")
    if narrow and n > 0x7fffffff:
        raise OverflowError("Too many vertices for compact indices")
    missing = _sack_array("i", [-1]) if narrow else [-1]
    parent = missing * n
    parent[root] = root
    order = _sack_array("i") if narrow else []
    stack = [root]
    tin = missing * n
    while stack:
        u = stack.pop()
        tin[u] = len(order)
        order.append(u)
        row = adj[u] if offsets is None else range(offsets[u], offsets[u + 1])
        for item in row:
            v = item if offsets is None else adj.to[item]
            if v == parent[u] and u != root:
                continue
            if not 0 <= v < n or parent[v] >= 0:
                raise ValueError("Expected a tree")
            parent[v] = u
            stack.append(v)
    if len(order) != n:
        raise ValueError("Disconnected tree")
    size = (_sack_array("i", [1]) if narrow else [1]) * n
    heavy = missing * n
    for v in reversed(order):
        if v != root:
            p = parent[v]
            size[p] += size[v]
            if heavy[p] == -1 or size[v] > size[heavy[p]]:
                heavy[p] = v

    result = [None] * n
    stack.append(root)
    while stack:
        u = stack.pop()
        if u >= 0:
            # Visit light children first and keep only the heavy child's bag.
            stack.append(~u)
            if heavy[u] >= 0:
                stack.append(heavy[u])
            row = adj[u] if offsets is None else range(offsets[u], offsets[u + 1])
            for item in row:
                v = item if offsets is None else adj.to[item]
                if v != parent[u] and v != heavy[u]:
                    stack.append(v)
            continue
        u = ~u
        row = adj[u] if offsets is None else range(offsets[u], offsets[u + 1])
        for item in row:
            v = item if offsets is None else adj.to[item]
            if v != parent[u] and v != heavy[u]:
                for j in range(tin[v], tin[v] + size[v]):
                    add(order[j])
        add(u)
        result[u] = answer(u)
        if u == root or heavy[parent[u]] != u:
            if clear is not None:
                clear()
            else:
                for j in range(tin[u], tin[u] + size[u]):
                    remove(order[j])
    return result
