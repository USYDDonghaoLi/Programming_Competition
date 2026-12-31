"""Linear-time 0-1 BFS and cyclic buckets for bounded integer weights."""

from collections import deque


# Initialize zero-based sources. Parent of each source is itself, -1 means unreachable.
def _small_weight_sources(n, sources):
    dist = [-1] * n
    parent = [-1] * n
    initial = []
    for s in ([sources] if isinstance(sources, int) else sources):
        if not 0 <= s < n:
            raise IndexError("Invalid source")
        if parent[s] < 0:
            dist[s] = 0
            parent[s] = s
            initial.append(s)
    return dist, parent, initial


# Pass adj[u] of (v,0/1) arcs and one source or an iterable of sources.
# Return (distance,parent) with -1 for unreachable vertices in O(n+m).
def zero_one_bfs(adj, sources):
    offsets = getattr(adj, "offset", None) if hasattr(adj, "to") else None
    dist, parent, initial = _small_weight_sources(len(adj), sources)
    settled = bytearray(len(adj))
    queue = deque(initial)
    while queue:
        u = queue.popleft()
        if settled[u]:
            continue
        settled[u] = 1
        d = dist[u]
        arcs = adj[u] if offsets is None else range(offsets[u], offsets[u + 1])
        for item in arcs:
            if offsets is None:
                v, w = item
            else:
                v = adj.to[item]
                w = 1 if adj.weights is None else adj.weights[item]
            if w != 0 and w != 1:
                raise ValueError("Expected binary weights")
            if dist[v] < 0 or d + w < dist[v]:
                dist[v] = d + w
                parent[v] = u
                if w:
                    queue.append(v)
                else:
                    queue.appendleft(v)
    return dist, parent


# Pass adj[u] of (v,w) arcs with integer weights in [0,C], C=max_weight,
# and one source or an iterable of sources. Return (distance,parent), -1 for
# unreachable vertices. O(n*(C+1)+m) time and O(n+m+C) working storage.
def dial(adj, sources, max_weight):
    offsets = getattr(adj, "offset", None) if hasattr(adj, "to") else None
    if not isinstance(max_weight, int) or max_weight < 0:
        raise ValueError("Expected a nonnegative integer weight bound")
    dist, parent, initial = _small_weight_sources(len(adj), sources)
    width = max_weight + 1
    buckets = [[] for _ in range(width)]
    buckets[0] = initial
    if width <= 63:
        # Bit w represents a nonempty bucket at distance d+w. Drain zero-cost
        # relaxations before clearing bit zero, then skip all empty distances.
        active = int(bool(initial))
        d = slot = 0
        while active:
            if not active & 1:
                gap = (active & -active).bit_length() - 1
                active >>= gap
                d += gap
                slot += gap
                if slot >= width:
                    slot -= width
            row = buckets[slot]
            while row:
                u = row.pop()
                if dist[u] != d:
                    continue
                arcs = adj[u] if offsets is None else range(offsets[u], offsets[u + 1])
                for item in arcs:
                    if offsets is None:
                        v, w = item
                    else:
                        v = adj.to[item]
                        w = 1 if adj.weights is None else adj.weights[item]
                    if not isinstance(w, int) or not 0 <= w <= max_weight:
                        raise ValueError("Weight outside the specified bound")
                    candidate = d + w
                    if dist[v] < 0 or candidate < dist[v]:
                        dist[v], parent[v] = candidate, u
                        j = slot + w
                        if j >= width:
                            j -= width
                        buckets[j].append(v)
                        active |= 1 << w
            active ^= 1
        return dist, parent
    count = len(initial)
    d = 0
    while count:
        row = buckets[d % width]
        if not row:
            d += 1
            continue
        u = row.pop()
        count -= 1
        if dist[u] != d:
            continue
        arcs = adj[u] if offsets is None else range(offsets[u], offsets[u + 1])
        for item in arcs:
            if offsets is None:
                v, w = item
            else:
                v = adj.to[item]
                w = 1 if adj.weights is None else adj.weights[item]
            if not isinstance(w, int) or not 0 <= w <= max_weight:
                raise ValueError("Weight outside the specified bound")
            candidate = d + w
            if dist[v] < 0 or candidate < dist[v]:
                dist[v] = candidate
                parent[v] = u
                buckets[candidate % width].append(v)
                count += 1
    return dist, parent
