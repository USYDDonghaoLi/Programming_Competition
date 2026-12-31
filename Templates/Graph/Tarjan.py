"""Iterative Tarjan algorithms for zero-based adjacency lists, including multigraphs."""


class Tarjan:
    # For directed adjacency edge, return (count, sink-first SCC sets, zero-based IDs).
    # Handles loops, parallel edges and disconnected graphs in O(n+m).
    @staticmethod
    def get_scc(n: int, edge):
        order = [-1] * n
        low = [0] * n
        ids = [-1] * n
        active = []
        groups = []
        timer = 0
        for root in range(n):
            if order[root] >= 0:
                continue
            order[root] = low[root] = timer
            timer += 1
            active.append(root)
            stack = [(root, iter(edge[root]))]
            while stack:
                u, neighbors = stack[-1]
                for v in neighbors:
                    if order[v] < 0:
                        order[v] = low[v] = timer
                        timer += 1
                        active.append(v)
                        stack.append((v, iter(edge[v])))
                        break
                    if ids[v] < 0:
                        low[u] = min(low[u], order[v])
                else:
                    stack.pop()
                    if order[u] == low[u]:
                        component = set()
                        while True:
                            v = active.pop()
                            ids[v] = len(groups)
                            component.add(v)
                            if u == v:
                                break
                        groups.append(component)
                    if stack:
                        parent = stack[-1][0]
                        low[parent] = min(low[parent], low[u])
        return len(groups), groups, ids

    # For symmetric undirected adjacency, find cut vertices and bridges.
    # Set blocks=True to collect vertex-biconnected blocks on DFS backtracking.
    # Supply a length-n bridge_parent buffer initialized to -1 for edge blocks only.
    @staticmethod
    def _undirected(n, edge, blocks=False, bridge_parent=None):
        order = [-1] * n
        low = [0] * n
        parent = [-1] * n if bridge_parent is None else bridge_parent
        skipped_parent = bytearray(n)
        points, bridges = set(), []
        pending, groups = [], []
        timer = 0
        for root in range(n):
            if order[root] >= 0:
                continue
            order[root] = low[root] = timer
            timer += 1
            children = 0
            stack = [(root, iter(edge[root]))]
            while stack:
                u, neighbors = stack[-1]
                for v in neighbors:
                    # Only one copy is the reverse of the DFS tree edge.
                    if v == parent[u] and not skipped_parent[u]:
                        skipped_parent[u] = True
                        continue
                    if order[v] < 0:
                        if u == root:
                            children += 1
                        if blocks:
                            pending.append(v)
                        parent[v] = u
                        order[v] = low[v] = timer
                        timer += 1
                        stack.append((v, iter(edge[v])))
                        break
                    if order[v] < order[u]:
                        low[u] = min(low[u], order[v])
                else:
                    stack.pop()
                    if u == root:
                        if children > 1 and bridge_parent is None:
                            points.add(root)
                        if blocks and children == 0:
                            groups.append({root})
                        continue
                    p = parent[u]
                    low[p] = min(low[p], low[u])
                    if bridge_parent is not None:
                        # Once u leaves the DFS stack, keep only bridge parents.
                        if low[u] <= order[p]:
                            parent[u] = -1
                        continue
                    if low[u] > order[p]:
                        bridges.append((min(p, u), max(p, u)))
                    if low[u] >= order[p]:
                        if p != root:
                            points.add(p)
                        if blocks:
                            # Only child vertices enter the stack. The parent
                            # belongs to this block and can occur in later blocks.
                            group = {p}
                            while True:
                                v = pending.pop()
                                group.add(v)
                                if v == u:
                                    break
                            groups.append(group)
        return points, bridges, groups

    # Pass both directions of every undirected edge. Return (block count, vertex
    # sets, block IDs per vertex) in O(n+m), including isolated singleton blocks.
    @classmethod
    def get_pdcc(cls, n: int, edge):
        groups = cls._undirected(n, edge, blocks=True)[2]
        membership = [set() for _ in range(n)]
        for i, group in enumerate(groups):
            for u in group:
                membership[u].add(i)
        return len(groups), groups, membership

    # For reusable undirected adjacency lists or sets, return bridge-free components.
    # Runs in O(n+m) without modifying the caller's graph.
    @classmethod
    def get_edcc(cls, n: int, edge):
        blocked = [-1] * n
        cls._undirected(n, edge, bridge_parent=blocked)
        visited = bytearray(n)
        groups = []
        for root in range(n):
            if visited[root]:
                continue
            visited[root] = True
            group = [root]
            for u in group:
                for v in edge[u]:
                    if not visited[v] and blocked[u] != v and blocked[v] != u:
                        visited[v] = True
                        group.append(v)
            groups.append(group)
        return groups

    # Pass undirected adjacency. Return (articulation set, ordered endpoint
    # pairs for bridges) in O(n+m). Store each parallel edge in both directions.
    @classmethod
    def get_cut(cls, n: int, edge):
        points, bridges, _ = cls._undirected(n, edge)
        return points, bridges
