"""Euler-tour RMQ and virtual trees for repeated subsets of a fixed rooted tree."""

from array import array as _aux_array
from typing import List


class AuxiliaryTree:
    # Pass a connected, zero-based tree. The default sparse table takes O(n log n)
    # time and space. Use compact=True for O(n) preprocessing and larger LCA constants.
    # narrow=True packs Euler positions and RMQ rows into 32-bit arrays.
    def __init__(self, n: int, edges: List[List[int]], root: int = 0, *, compact=False, narrow=False):
        if narrow and 2 * n - 1 > 0x7fffffff:
            raise OverflowError("Tour indices exceed signed 32 bits")
        self._narrow = narrow
        self.n = n
        self.edges = edges
        self.root = root
        missing = _aux_array("i", [-1]) if narrow else [-1]
        self.euler = missing * 0
        self.first = missing * n
        self.depth = missing * n
        self.st = []
        self._compact = compact
        self.virtual_edges = [[] for _ in range(n)]
        self._used = []
        self._dfs(root)
        self._build_sparse_table()

    # Starting at the root, record first visits, depths and the full Euler tour.
    def _dfs(self, node: int) -> None:
        offsets = getattr(self.edges, "offset", None) if hasattr(self.edges, "to") else None
        stack = [node]
        self.depth[node] = 0
        while stack:
            v = stack.pop()
            if v < 0:
                self.euler.append(~v)
                continue
            self.first[v] = len(self.euler)
            self.euler.append(v)
            row = (reversed(self.edges[v]) if offsets is None else
                   range(offsets[v + 1] - 1, offsets[v] - 1, -1))
            for item in row:
                u = item if offsets is None else self.edges.to[item]
                if self.depth[u] == -1:
                    self.depth[u] = self.depth[v] + 1
                    stack.append(~v)
                    stack.append(u)

    # Discard the original tree after preprocessing. LCA and virtual trees
    # only use the Euler data, retained tables and virtual edge lists.
    def release_adjacency(self):
        self.edges = None

    # Split the Euler tour into blocks of logarithmic width. Each endpoint mask
    # holds the monotone stack of candidate minima since the start of its block.
    def _block_minima(self):
        tour, depth = self.euler, self.depth
        n = len(tour)
        width = self._width = n.bit_length()
        masks = self._masks = (_aux_array("I", [0]) if self._narrow else [0]) * n
        winners = _aux_array("i") if self._narrow else []
        for start in range(0, n, width):
            live = 0
            for i in range(start, min(n, start + width)):
                while live:
                    top = live.bit_length() - 1
                    if depth[tour[start + top]] <= depth[tour[i]]:
                        break
                    live ^= 1 << top
                live |= 1 << (i - start)
                masks[i] = live
            winners.append(tour[start + (live & -live).bit_length() - 1])
        return winners

    # Build minimum-depth tables over the tour or just the block winners.
    def _build_sparse_table(self) -> None:
        row = self._block_minima() if self._compact else self.euler
        self.st = [row]
        depth = self.depth
        k = 1
        while 2 * k <= len(row):
            prev = self.st[-1]
            if self._narrow:
                level = _aux_array("i", [0]) * (len(prev) - k)
                for i in range(len(level)):
                    a, b = prev[i], prev[i + k]
                    level[i] = a if depth[a] <= depth[b] else b
                self.st.append(level)
            else:
                self.st.append([a if depth[a] <= depth[b] else b for a, b in zip(prev, prev[k:])])
            k *= 2

    # Find the shallowest node of an inclusive interval inside one block in O(1).
    def _inside(self, left, right):
        live = self._masks[right] >> (left % self._width)
        return self.euler[left + (live & -live).bit_length() - 1]

    # Read the minimum of a nonempty inclusive range in the sparse table.
    def _range_min(self, x, y):
        k = (y - x + 1).bit_length() - 1
        row = self.st[k]
        a, b = row[x], row[y - (1 << k) + 1]
        return a if self.depth[a] <= self.depth[b] else b

    # Return the lowest common ancestor of u and v in O(1) in either mode.
    def lca(self, u: int, v: int) -> int:
        x, y = self.first[u], self.first[v]
        if x > y:
            x, y = y, x
        if not self._compact:
            return self._range_min(x, y)
        width = self._width
        first, last = x // width, y // width
        if first == last:
            return self._inside(x, y)
        left = self._inside(x, (first + 1) * width - 1)
        right = self._inside(last * width, y)
        best = left if self.depth[left] <= self.depth[right] else right
        if first + 1 < last:
            mid = self._range_min(first + 1, last - 1)
            if self.depth[mid] < self.depth[best]:
                best = mid
        return best

    # Replace virtual_edges with parent-to-child links for nodes and their LCAs.
    # Return the root or -1 if empty. O(k log(k+1)) plus clearing the previous tree.
    def build_virtual_tree(self, nodes: List[int]) -> int:
        for u in self._used:
            self.virtual_edges[u].clear()
        self._used.clear()
        ordered = sorted(set(nodes), key=self.first.__getitem__)
        if not ordered:
            return -1
        stack = [ordered[0]]
        for v in ordered[1:]:
            w = self.lca(stack[-1], v)
            while len(stack) > 1 and self.depth[stack[-2]] >= self.depth[w]:
                child = stack.pop()
                self.virtual_edges[stack[-1]].append(child)
                self._used.append(stack[-1])
            if stack[-1] != w:
                self.virtual_edges[w].append(stack.pop())
                self._used.append(w)
                stack.append(w)
            stack.append(v)
        for parent, child in zip(stack, stack[1:]):
            self.virtual_edges[parent].append(child)
            self._used.append(parent)
        return stack[0]
