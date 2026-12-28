"""Versioned integer sums over [0, n). Version 0 contains only zeros.

Each point edit copies O(log n) nodes and can branch from any existing version.
Node IDs are packed unsigned integers. Sums use signed 64-bit storage by default.
For prefix frequencies, from_prefixes(values) creates version i for values[:i].
"""

from array import array


class PersistentSegmentTree:
    __slots__ = ("n", "coords", "roots", "_left", "_right", "_sum")

    # Create an empty version for n >= 0 positions. Set bigints=True for unbounded sums.
    def __init__(self, n, bigints=False):
        if n < 0:
            raise ValueError("Size must be nonnegative")
        self.n = n
        self.coords = None
        self.roots = array("I", [0])
        # Node zero represents an all-zero subtree of any size.
        self._left = array("I", [0])
        self._right = array("I", [0])
        self._sum = [0] if bigints else array("q", [0])

    # Compress m comparable, hashable keys and build their prefixes in O(m log(d+1))
    # expected time for d distinct keys. Each version increments exactly one frequency.
    # For [l, r) in the original sequence, use kth_value(l, r, k) with zero-based k.
    @classmethod
    def from_prefixes(cls, values):
        if not isinstance(values, (list, tuple)):
            values = list(values)
        coords = sorted(set(values))
        ranks = {value: i for i, value in enumerate(coords)}
        tree = cls(len(coords))
        tree.coords = coords
        n = tree.n
        if not n:
            return tree
        # One sentinel and at most ceil(log2(n))+1 nodes per insertion.
        # Write each path directly, keeping the untouched child shared.
        capacity = 1 + len(values) * ((n - 1).bit_length() + 1)
        roots = tree.roots = array("I", [0]) * (len(values) + 1)
        left = tree._left = array("I", [0]) * capacity
        right = tree._right = array("I", [0]) * capacity
        sums = tree._sum = array("q", [0]) * capacity
        end = 1
        for i, value in enumerate(values):
            node, index = roots[i], ranks[value]
            roots[i + 1] = end
            lo, hi = 0, n
            while hi - lo > 1:
                mid = (lo + hi) // 2
                sums[end] = sums[node] + 1
                if index < mid:
                    left[end], right[end] = end + 1, right[node]
                    node, hi = left[node], mid
                else:
                    left[end], right[end] = left[node], end + 1
                    node, lo = right[node], mid
                end += 1
            sums[end] = sums[node] + 1
            end += 1
        # Trim unused slots so subsequent add/set calls extend all arrays together.
        del left[end:], right[end:], sums[end:]
        return tree

    # Resolve an existing nonnegative version ID to its root in O(1).
    def _root(self, version):
        if not 0 <= version < len(self.roots):
            raise IndexError("Unknown version")
        return self.roots[version]

    # Copy one path top-down for a known nonzero increment at lo <= index < hi.
    # The updated child occupies the next slot. The untouched child stays shared.
    def _append_delta(self, node, lo, hi, index, delta):
        left, right, sums = self._left, self._right, self._sum
        new_root = len(sums)
        while hi - lo > 1:
            mid = (lo + hi) // 2
            sums.append(sums[node] + delta)
            if index < mid:
                left.append(len(sums))
                right.append(right[node])
                node, hi = left[node], mid
            else:
                left.append(left[node])
                right.append(len(sums))
                node, lo = right[node], mid
        sums.append(sums[node] + delta)
        left.append(0)
        right.append(0)
        return new_root

    # Convert an assignment to a delta if necessary. Return the old root on a no-op.
    def _write(self, node, lo, hi, index, value, assign):
        if assign:
            current, l, r = node, lo, hi
            while current and r - l > 1:
                mid = (l + r) // 2
                if index < mid:
                    current, r = self._left[current], mid
                else:
                    current, l = self._right[current], mid
            value -= self._sum[current]
        if not value:
            return node
        return self._append_delta(node, lo, hi, index, value)

    # Publish one edit at 0 <= index < n. Roll back copied nodes on packed integer overflow.
    def _edit(self, version, index, value, assign):
        root = self._root(version)
        if not 0 <= index < self.n:
            raise IndexError("Position outside [0, n)")
        start = len(self._sum)
        try:
            root = self._write(root, 0, self.n, index, value, assign)
            self.roots.append(root)
        except OverflowError:
            del self._sum[start:]
            del self._left[start:]
            del self._right[start:]
            raise
        return len(self.roots) - 1

    # Add integer delta at index in version. Return a new version ID in O(log n).
    def add(self, version, index, delta=1):
        return self._edit(version, index, delta, False)

    # Assign integer value at index in version. Return a new version ID in O(log n).
    def set(self, version, index, value):
        return self._edit(version, index, value, True)

    # Sum the first end positions at root for 0 <= end <= n in O(log n).
    def _prefix(self, root, end):
        lo, hi = 0, self.n
        total = 0
        while root and lo < end < hi:
            mid = (lo + hi) // 2
            if end <= mid:
                root = self._left[root]
                hi = mid
            else:
                total += self._sum[self._left[root]]
                root = self._right[root]
                lo = mid
        if end == hi:
            total += self._sum[root]
        return total

    # Return the sum at version over 0 <= left <= right <= n, excluding right, in O(log n).
    def range_sum(self, version, left, right):
        root = self._root(version)
        if not 0 <= left <= right <= self.n:
            raise IndexError("Invalid half-open range")
        return self._prefix(root, right) - self._prefix(root, left)

    # Return the index of the zero-based kth item in right_version minus left_version.
    # Every index difference must be a nonnegative count, and k must be below their sum.
    def kth(self, left_version, right_version, k):
        a, b = self._root(left_version), self._root(right_version)
        if not 0 <= k < self._sum[b] - self._sum[a]:
            raise IndexError("Rank outside the frequency difference")
        lo, hi = 0, self.n
        while hi - lo > 1:
            mid = (lo + hi) // 2
            la, lb = self._left[a], self._left[b]
            count = self._sum[lb] - self._sum[la]
            if k < count:
                a, b, hi = la, lb, mid
            else:
                k -= count
                a, b, lo = self._right[a], self._right[b], mid
        return lo

    # For from_prefixes trees, return the zero-based kth smallest key in [left, right).
    def kth_value(self, left, right, k):
        if self.coords is None:
            raise ValueError("Build with from_prefixes() to recover original keys")
        return self.coords[self.kth(left, right, k)]
