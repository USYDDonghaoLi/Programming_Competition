"""Offline, order-independent statistics on inclusive vertex paths."""

from math import isqrt
from sys import maxsize


# Pass adjacency lists on [0,n), pairs (u,v), and an empty state with add(v),
# remove(v) and answer() returning a snapshot. Restore the empty state on exit.
# The iterative traversal supports deep trees and arbitrary roots.
# By default, use a direct walk for cheap paths and ordinary ranges on chains.
# Set block_size to force a width and bypass the shallow-tree heuristic.
# skip_subtrees=True keeps both Euler index arrays during the sweep to jump
# over complete subtrees. This can cost more on deep, thin trees.
# O(n log n + q log q) preprocessing and O(n sqrt(q) + q) default moves.
def tree_mo(adj, queries, add, remove, answer, root=0, *, block_size=None,
            skip_subtrees=False):
    n = len(adj)
    queries = list(queries)
    q = len(queries)
    if block_size is not None and (not isinstance(block_size, int) or block_size < 1):
        raise ValueError("Expected a positive integer block size")
    if not q:
        return []
    if not 0 <= root < n:
        raise IndexError("Invalid root")
    parent, depth = [-1] * n, [0] * n
    parent[root] = root
    stack, preorder = [root], []
    height = 0
    chain = True
    endpoint = root
    while stack:
        u = stack.pop()
        preorder.append(u)
        if depth[u] > height:
            height = depth[u]
        degree = 0
        for v in adj[u]:
            degree += 1
            if v == parent[u] and u != root:
                continue
            if not 0 <= v < n or parent[v] >= 0:
                raise ValueError("Expected a tree")
            parent[v] = u
            depth[v] = depth[u] + 1
            stack.append(v)
        if degree > 2:
            chain = False
        if degree == 1:
            endpoint = u
    if len(preorder) != n:
        raise ValueError("Disconnected tree")

    budget = n * isqrt(q)
    bound = 0
    for i, pair in enumerate(queries):
        u, v = pair
        if not isinstance(pair, (tuple, list)):
            queries[i] = (u, v)
        if not (0 <= u < n and 0 <= v < n):
            raise IndexError("Invalid path endpoint")
        if u != v:
            bound += depth[u] + depth[v]
    result = [None] * q
    if not bound:
        for i, (u, _) in enumerate(queries):
            add(u)
            result[i] = answer()
            remove(u)
        return result

    # The sum of endpoint depths bounds all direct parent steps, even on a broom.
    if block_size is None and not chain and 2 * bound <= budget:
        for i, (u, v) in enumerate(queries):
            path = []
            if depth[u] < depth[v]:
                u, v = v, u
            while depth[u] > depth[v]:
                path.append(u)
                u = parent[u]
            while u != v:
                path.append(u)
                path.append(v)
                u, v = parent[u], parent[v]
            path.append(u)
            for x in path:
                add(x)
            result[i] = answer()
            for x in path:
                remove(x)
        return result

    lefts, rights = [], []
    if chain:
        # Number from a leaf even when the root is internal.
        tour, tin = [], [-1] * n
        u = endpoint
        while u != root:
            tin[u] = len(tour)
            tour.append(u)
            u = parent[u]
        tin[root] = len(tour)
        tour.append(root)
        # The other branch, if present, follows preorder from the root.
        if len(tour) < n:
            for v in preorder:
                if tin[v] < 0:
                    tin[v] = len(tour)
                    tour.append(v)
        for u, v in queries:
            l, r = tin[u], tin[v]
            if l > r:
                l, r = r, l
            lefts.append(l)
            rights.append(r + 1)
        del tin
    else:
        # Before entry i, exactly depth[v] earlier vertices have not exited.
        tour, tin, tout = [0] * (2 * n), [0] * n, [0] * n
        for i, v in enumerate(preorder):
            tin[v] = 2 * i - depth[v]
            tout[v] = tin[v] + 1
        for v in reversed(preorder):
            tour[tin[v]] = tour[tout[v]] = v
            p = parent[v]
            if tout[p] < tout[v]:
                tout[p] = tout[v] + 1
        up = []
        extras = []
        for u, v in queries:
            if tin[u] > tin[v]:
                u, v = v, u
            extra = -1
            l = tin[u]
            if tout[u] < tin[v]:
                l = tout[u]
                # Ancestor-only paths never need a lifting table.
                if not up:
                    up.append(parent)
                    while 1 << len(up) <= height:
                        row = up[-1]
                        up.append([row[p] for p in row])
                for row in reversed(up):
                    if tout[row[u]] < tin[v]:
                        u = row[u]
                extra = parent[u]
            lefts.append(l)
            rights.append(tin[v] + 1)
            extras.append(extra)
        if up:
            del row
        del up
        if not skip_subtrees:
            del tin, tout
    del parent, depth, preorder, queries

    origin, end = min(lefts), max(rights)
    span = end - origin
    width = block_size or max(1, isqrt(span * span // q))
    stride = span + 1
    if (span // width + 1) * stride * q <= maxsize:
        schedule = []
        for i in range(q):
            block = (lefts[i] - origin) // width
            r = end - rights[i] if block & 1 else rights[i] - origin
            schedule.append((block * stride + r) * q + i)
        schedule.sort()
        for i, code in enumerate(schedule):
            schedule[i] = code % q
    else:
        # Preserve snake order even for very wide keys.
        def key(i):
            block = (lefts[i] - origin) // width
            return block, -rights[i] if block & 1 else rights[i]

        schedule = sorted(range(q), key=key)

    left = right = origin
    if chain:
        for i in schedule:
            l, r = lefts[i], rights[i]
            if right <= l or r <= left:
                while left < right:
                    remove(tour[left])
                    left += 1
                left = right = l
            while left > l:
                left -= 1
                add(tour[left])
            while right < r:
                add(tour[right])
                right += 1
            while left < l:
                remove(tour[left])
                left += 1
            while right > r:
                right -= 1
                remove(tour[right])
            result[i] = answer()
        for j in range(left, right):
            remove(tour[j])
        return result

    active = bytearray(n)

    # Toggle one Euler position. Only vertices with odd frequency are active.
    def toggle(j):
        v = tour[j]
        if active[v]:
            remove(v)
        else:
            add(v)
        active[v] ^= 1

    # Toggle a symmetric difference in either direction. Whole subtrees cancel.
    def jump(a, b):
        if a > b:
            a, b = b, a
        while a < b:
            v = tour[a]
            if tin[v] == a and tout[v] < b:
                a = tout[v] + 1
            else:
                toggle(a)
                a += 1

    for i in schedule:
        l, r = lefts[i], rights[i]
        if skip_subtrees:
            jump(left, l)
            jump(right, r)
            left, right = l, r
        else:
            while left > l:
                left -= 1
                toggle(left)
            while right < r:
                toggle(right)
                right += 1
            while left < l:
                toggle(left)
                left += 1
            while right > r:
                right -= 1
                toggle(right)
        extra = extras[i]
        if extra >= 0:
            add(extra)
        result[i] = answer()
        if extra >= 0:
            remove(extra)
    for v in range(n):
        if active[v]:
            remove(v)
    return result
