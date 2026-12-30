"""Offline, order-independent statistics on inclusive vertex paths."""

from array import array as _mo_array
from math import isqrt
from sys import maxsize


# Use inclusive, zero-based vertex paths on an undirected tree. Start with an
# empty state and order-independent add(v), remove(v), answer() callbacks.
# indexed=True calls answer(i) with the original zero-based query index.
# values=labels passes labels[v] to add/remove instead of v, even on chains.
# Results follow input order and the state is empty again on normal return.
# block_size overrides the width and disables the shallow-tree shortcut.
# skip_subtrees=False visits both occurrences even for whole subtrees.
# narrow=True stores tour indices, timestamps and lifting rows in 32 bits.
# radix=None selects the large PyPy integer sort automatically.
# O(n log n + q log q) preprocessing, O(n sqrt(q) + q) default moves.
def tree_mo(adj, queries, add, remove, answer, root=0, *, block_size=None,
            skip_subtrees=False, indexed=False, values=None, radix=None, narrow=False):
    if not indexed:
        snapshot = answer

        # Adapt existing zero-argument snapshots without inspecting signatures.
        def answer(i):
            return snapshot()
    return _tree_mo(adj, queries, add, remove, answer, root, block_size,
                    skip_subtrees, values, None, radix, narrow)


# For (u, v, lo, hi), count distinct labels occurring lo..hi times on u..v.
# Labels must be integers in [0,n]. Compress larger values before calling.
# The frequency bounds are inclusive and positive. Both updates and answers
# cost O(1). Example: tree_mo_frequency(adj, labels, [(0, 3, 1, 2)]).
def tree_mo_frequency(adj, labels, queries, root=0, *, block_size=None,
                      skip_subtrees=True, radix=None, narrow=False):
    return _tree_mo_frequency(adj, labels, queries, block_size, radix, root=root,
                              skip_subtrees=skip_subtrees, narrow=narrow)


# Use a built HLD for inclusive (u, v, lo, hi) frequency queries. The same
# label and frequency bounds as tree_mo_frequency apply. No callbacks needed.
def tree_mo_frequency_hld(tree, labels, queries, *, block_size=None,
                          radix=None, light_first=True):
    return _tree_mo_frequency(tree, labels, queries, block_size, radix,
                              hld=True, light_first=light_first)


# Keep the histogram and all update callbacks together. Only these callbacks
# may be inlined when moving between two paths.
def _tree_mo_frequency(graph, labels, queries, block_size, radix, *, root=0,
                       skip_subtrees=True, narrow=False, hld=False, light_first=True):
    n = graph.num_nodes if hld else len(graph)
    if len(labels) != n or any(not 0 <= x <= n for x in labels):
        raise ValueError("Expected one label in [0,n] per vertex")
    paths, low, stop = [], [], []
    for u, v, a, b in queries:
        if not 1 <= a <= b <= n:
            raise ValueError("Expected 1 <= lo <= hi <= n")
        paths.append((u, v))
        low.append(a)
        stop.append(b + 1)
    count, ge = [0] * (n + 1), [0] * (n + 2)

    # Inserting a label crosses just its new frequency threshold.
    def add(x):
        f = count[x] + 1
        count[x] = f
        ge[f] += 1

    # Removing a label crosses just its previous frequency threshold.
    def remove(x):
        f = count[x]
        count[x] = f - 1
        ge[f] -= 1

    # The two thresholds isolate the requested inclusive band.
    def answer(i):
        return ge[low[i]] - ge[stop[i]]

    if hld:
        return _tree_mo_hld(graph, paths, add, remove, answer, True, labels,
                            block_size, radix, light_first, (count, ge))
    return _tree_mo(graph, paths, add, remove, answer, root, block_size,
                    skip_subtrees, labels, (count, ge), radix, narrow)


# Shared iterative traversal and schedule. The optional histogram allows
# direct updates in the Euler sweep, without a Python callback per crossing.
def _tree_mo(adj, queries, add, remove, answer, root, block_size, skip_subtrees,
             values, histogram, radix, narrow):
    offsets = getattr(adj, "offset", None) if hasattr(adj, "to") else None
    n = len(adj)
    queries = list(queries)
    q = len(queries)
    if values is not None and len(values) != n:
        raise ValueError("Expected one value per vertex")
    if block_size is not None and (not isinstance(block_size, int) or block_size < 1):
        raise ValueError("Expected a positive integer block size")
    if not q:
        return []
    if not 0 <= root < n:
        raise IndexError("Invalid root")
    if narrow and 2 * n > 0x7fffffff:
        raise OverflowError("Tour indices exceed signed 32 bits")
    zero = _mo_array("i", [0]) if narrow else [0]
    missing = _mo_array("i", [-1]) if narrow else [-1]
    parent, depth = missing * n, zero * n
    parent[root] = root
    empty = _mo_array("i") if narrow else []
    stack, preorder = [root], empty[:]
    height = 0
    chain = True
    endpoint = root
    while stack:
        u = stack.pop()
        preorder.append(u)
        if depth[u] > height:
            height = depth[u]
        degree = 0
        row = adj[u] if offsets is None else range(offsets[u], offsets[u + 1])
        for item in row:
            v = item if offsets is None else adj.to[item]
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
            if values is not None:
                u = values[u]
            add(u)
            result[i] = answer(i)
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
            if values is not None:
                path = [values[x] for x in path]
            for x in path:
                add(x)
            result[i] = answer(i)
            for x in path:
                remove(x)
        return result

    lefts, rights = empty[:], empty[:]
    if chain:
        # Number from a leaf even when the root is internal.
        tour, tin = empty[:], missing * n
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
        tour, tin, tout = zero * (2 * n), zero * n, zero * n
        for i, v in enumerate(preorder):
            tin[v] = 2 * i - depth[v]
            tout[v] = tin[v] + 1
        for v in reversed(preorder):
            tour[tin[v]] = tour[tout[v]] = v
            p = parent[v]
            if tout[p] < tout[v]:
                tout[p] = tout[v] + 1
        del preorder, depth
        up = []
        extras = empty[:]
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
                        if narrow:
                            level = zero * n
                            for j, p in enumerate(row):
                                level[j] = row[p]
                            up.append(level)
                            del level
                        else:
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
        mate = zero * (2 * n)
        for v in range(n):
            a, b = tin[v], tout[v]
            mate[a], mate[b] = b, a
        del tin, tout
    if chain:
        del depth, preorder
    del parent, queries
    if values is not None:
        tour = [values[v] for v in tour]
    origin, end = min(lefts), max(rights)
    span = end - origin
    width = block_size or max(1, isqrt(span * span // q))
    stride = span + 1
    if (span // width + 1) * stride <= maxsize:
        schedule = []
        for i in range(q):
            block = (lefts[i] - origin) // width
            r = end - rights[i] if block & 1 else rights[i] - origin
            schedule.append(block * stride + r)
        schedule = _cp_mo_order(schedule, radix)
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
            result[i] = answer(i)
        for j in range(left, right):
            remove(tour[j])
        return result

    # A vertex contributes exactly when its other occurrence is outside.
    # Skip paired visits whenever both lie in the current pointer move.
    if histogram is not None:
        count, ge = histogram
    for i in schedule:
        l, r = lefts[i], rights[i]
        while left > l:
            left -= 1
            k = mate[left]
            if skip_subtrees and l <= k < left:
                left = k
                continue
            x = tour[left]
            if left < k < right:
                if histogram is None:
                    remove(x)
                else:
                    f = count[x]
                    count[x] = f - 1
                    ge[f] -= 1
            else:
                if histogram is None:
                    add(x)
                else:
                    f = count[x] + 1
                    count[x] = f
                    ge[f] += 1
        while right < r:
            k = mate[right]
            if skip_subtrees and right < k < r:
                right = k + 1
                continue
            x = tour[right]
            if left <= k < right:
                if histogram is None:
                    remove(x)
                else:
                    f = count[x]
                    count[x] = f - 1
                    ge[f] -= 1
            else:
                if histogram is None:
                    add(x)
                else:
                    f = count[x] + 1
                    count[x] = f
                    ge[f] += 1
            right += 1
        while left < l:
            k = mate[left]
            if skip_subtrees and left < k < l:
                left = k + 1
                continue
            x = tour[left]
            if left < k < right:
                if histogram is None:
                    add(x)
                else:
                    f = count[x] + 1
                    count[x] = f
                    ge[f] += 1
            else:
                if histogram is None:
                    remove(x)
                else:
                    f = count[x]
                    count[x] = f - 1
                    ge[f] -= 1
            left += 1
        while right > r:
            right -= 1
            k = mate[right]
            if skip_subtrees and r <= k < right:
                right = k
                continue
            x = tour[right]
            if left <= k < right:
                if histogram is None:
                    add(x)
                else:
                    f = count[x] + 1
                    count[x] = f
                    ge[f] += 1
            else:
                if histogram is None:
                    remove(x)
                else:
                    f = count[x]
                    count[x] = f - 1
                    ge[f] -= 1
        extra = extras[i]
        if extra >= 0:
            if values is not None:
                extra_value = values[extra]
            else:
                extra_value = extra
            add(extra_value)
        result[i] = answer(i)
        if extra >= 0:
            remove(extra_value)
    for j in range(left, right):
        if not left <= mate[j] < right:
            remove(tour[j])
    return result


# Locally embedded so a copied snippet needs no sibling files.
from sys import implementation as _sort_runtime, maxsize as _sort_max


# Stable ID order for a sequence of numeric keys. radix=None selects the
# PyPy fast path for large bounded integers. False always uses comparison.
# True also permits small radix batches. Wide or noninteger keys fall back.
def _cp_integer_order(keys, *, reverse=False, radix=None):
    n = len(keys)
    if radix is False or (radix is None and (n < 32768 or _sort_runtime.name != "pypy")):
        return sorted(range(n), key=keys.__getitem__, reverse=reverse)
    if not n:
        return []
    lo = hi = prev = keys[0]
    ordered = True
    for x in keys:
        if type(x) is not int or x < -_sort_max - 1 or x > _sort_max:
            return sorted(range(n), key=keys.__getitem__, reverse=reverse)
        if (x > prev if reverse else x < prev):
            ordered = False
        if x < lo:
            lo = x
        if x > hi:
            hi = x
        prev = x
    if ordered:
        return list(range(n))
    if hi - lo > _sort_max:
        return sorted(range(n), key=keys.__getitem__, reverse=reverse)
    if reverse:
        keys = [hi - x for x in keys]
    elif lo < 0:
        keys = [x - lo for x in keys]
    order = list(range(n))
    work = [0] * n
    # Constant digits cannot change a stable ordering.
    limit = hi - lo if reverse or lo < 0 else hi
    for shift in range(0, limit.bit_length(), 10):
        freq = [0] * 1024
        for x in keys:
            freq[(x >> shift) & 1023] += 1
        if freq[(keys[0] >> shift) & 1023] == n:
            continue
        start = 0
        for j, count in enumerate(freq):
            freq[j] = start
            start += count
        for i in order:
            digit = (keys[i] >> shift) & 1023
            work[freq[digit]] = i
            freq[digit] += 1
        order, work = work, order
    return order


# Sort raw nonnegative snake keys. A small batch can pack its stable ID into
# the unused low bits. Retain a comparison fallback for keys near maxsize.
def _cp_mo_order(keys, radix):
    n = len(keys)
    if radix is True or (radix is None and n >= 32768 and _sort_runtime.name == "pypy"):
        return _cp_integer_order(keys, radix=True)
    if n and max(keys) <= (_sort_max - n + 1) // n:
        for i, key in enumerate(keys):
            keys[i] = key * n + i
        keys.sort()
        for i, code in enumerate(keys):
            keys[i] = code % n
        return keys
    return sorted(range(n), key=keys.__getitem__)


# Use a built zero-based HLD. Each root path is a prefix on each heavy chain.
# The two root paths cancel above their LCA, which is inserted separately.
# Use answer() or set indexed=True for answer(original_query_id).
# values maps each vertex to a callback argument. Start and finish empty.
# light_first affects query order only. A block_size overrides automatic width.
# Paths include both endpoints. Updates must be independent of order.
# Use tree_mo_frequency_hld for the specialized frequency histogram.
def tree_mo_hld(tree, queries, add, remove, answer, *, indexed=False, values=None,
                block_size=None, radix=None, light_first=True):
    return _tree_mo_hld(tree, queries, add, remove, answer, indexed, values,
                        block_size, radix, light_first, None)


# Schedule by Euler entry time and move in heavy-first storage order.
# A private histogram lets the frequency wrapper inline its own updates.
def _tree_mo_hld(tree, queries, add, remove, answer, indexed, values,
                 block_size, radix, light_first, histogram):
    n = tree.num_nodes
    if tree.dfs_time != n:
        raise ValueError("Build the decomposition first")
    if values is not None and len(values) != n:
        raise ValueError("Expected one value per vertex")
    if block_size is not None and (not isinstance(block_size, int) or block_size < 1):
        raise ValueError("Invalid block size")
    pos, depth = tree.dfs_num, tree.depth
    size, head, parent = tree.subtree_size, tree.chain_top, tree.parent
    first = [0] * n
    above = [0] * n
    time = [0] * n
    vertex = [0] * n
    for u in range(n):
        i = pos[u] - 1
        h = head[u]
        first[i] = pos[h] - 1
        if h == u and parent[u] >= 0:
            above[i] = pos[parent[u]] - 1
        vertex[i] = u if values is None else values[u]
        # Reverse postorder visits the light children before the heavy child.
        time[i] = 2 * (n - i - size[u]) + depth[u] if light_first else 2 * i - depth[u]

    lefts, rights, lcas = [], [], []
    origin, end = 2 * n, 0
    for u, v in queries:
        if not (0 <= u < n and 0 <= v < n):
            raise IndexError("Invalid vertex")
        a, b = pos[u] - 1, pos[v] - 1
        if time[a] > time[b]:
            a, b = b, a
        lefts.append(a)
        rights.append(b)
        if time[a] < origin:
            origin = time[a]
        if time[b] > end:
            end = time[b]
        while first[a] != first[b]:
            if a > b:
                a = above[first[a]]
            else:
                b = above[first[b]]
        lcas.append(min(a, b))
    q = len(lefts)
    if not q:
        return []
    span = end - origin
    width = block_size or max(1, isqrt(span * span // q))
    keys = [0] * q
    for i in range(q):
        block = (time[lefts[i]] - origin) // width
        r = time[rights[i]]
        keys[i] = block * (span + 1) + (end - r if block & 1 else r - origin)
    ids = _cp_mo_order(keys, radix)
    del keys, time
    ends = [0] * n
    if histogram is not None:
        count, ge = histogram

    # Toggle a suffix on each crossed chain, splitting at the other prefix end.
    def move(a, b):
        while a != b:
            shrink = a > b
            high, low = (a, b) if shrink else (b, a)
            h = first[high]
            l, r = max(h, low + 1), high + 1
            other = ends[h] ^ (r if shrink else l)
            mid = max(l, min(other, r))
            ends[h] ^= l ^ r
            if shrink:
                out_l, out_r, in_l, in_r = mid, r, l, mid
                a = above[h] if low < h else b
            else:
                out_l, out_r, in_l, in_r = l, mid, mid, r
                b = above[h] if low < h else a
            if histogram is None:
                for j in range(out_l, out_r):
                    remove(vertex[j])
                for j in range(in_l, in_r):
                    add(vertex[j])
            else:
                for j in range(out_l, out_r):
                    x = vertex[j]
                    f = count[x]
                    count[x] = f - 1
                    ge[f] -= 1
                for j in range(in_l, in_r):
                    x = vertex[j]
                    f = count[x] + 1
                    count[x] = f
                    ge[f] += 1

    a = b = lefts[ids[0]]
    extra = -1
    result = [None] * q
    for i in ids:
        lca = lcas[i]
        if extra != lca and extra >= 0:
            remove(vertex[extra])
        move(a, lefts[i])
        move(b, rights[i])
        if extra != lca:
            add(vertex[lca])
        a, b, extra = lefts[i], rights[i], lca
        result[i] = answer(i) if indexed else answer()
    remove(vertex[extra])
    move(a, b)
    return result
