"""Array-backed binary multiset trie with shared nodes and one lazy XOR mask."""

from array import array


class Trie:
    # Pass expected key count n, largest key mx and a positive group count.
    # Node IDs and total multiplicities must fit signed array("i") entries.
    def __init__(self, n, mx, groups=1) -> None:
        if n < 0 or mx < 0 or groups < 1:
            raise ValueError("Use nonnegative n, mx and positive groups")
        self.n = n
        self.mx = mx + 1
        self.k = max(1, mx.bit_length())
        self.LEN = self.n * self.k + 1
        self.zero_side = array("i", [-1])
        self.one_side = array("i", [-1])
        self._children = (self.zero_side, self.one_side)
        self._groups = [array("i", [0]) for _ in range(groups)]
        self.counts = self._groups[0]
        self._total = self.counts if groups == 1 else array("i", [0])
        self.nxt_node = 1
        self._free = array("i")
        self._tag = 0

    # Return one counter column for a valid zero-based group index.
    def _column(self, group):
        if not 0 <= group < len(self._groups):
            raise IndexError("Invalid trie group")
        return self._groups[group]

    # Return the number of copies in one group in O(1).
    def size(self, group=0):
        return self._column(group)[0]

    # Return the total number of copies across groups in O(1).
    def total_size(self):
        return self._total[0]

    # Apply a k-bit mask to all current keys in every group in O(1).
    def xor_all(self, mask):
        if mask < 0 or mask.bit_length() > self.k:
            raise ValueError("Mask outside the trie width")
        self._tag ^= mask

    # Add one current k-bit key in amortized O(k) for a fixed number of groups.
    def insert(self, num, group=0):
        if num < 0 or num.bit_length() > self.k:
            raise ValueError("Number outside the trie width")
        counts = self._column(group)
        total = self._total
        num ^= self._tag
        node = 0
        counts[node] += 1
        if counts is not total:
            total[node] += 1
        for bit in range(self.k - 1, -1, -1):
            side = self._children[(num >> bit) & 1]
            if side[node] == -1:
                if self._free:
                    side[node] = self._free.pop()
                else:
                    side[node] = self.nxt_node
                    self.nxt_node += 1
                    self.zero_side.append(-1)
                    self.one_side.append(-1)
                    for column in self._groups:
                        column.append(0)
                    if counts is not total:
                        total.append(0)
            node = side[node]
            counts[node] += 1
            if counts is not total:
                total[node] += 1

    # Return the multiplicity of the current key num in group in O(k).
    def count(self, num, group=0):
        counts = self._column(group)
        if num < 0 or num.bit_length() > self.k:
            return 0
        num ^= self._tag
        node = 0
        for bit in range(self.k - 1, -1, -1):
            node = self._children[(num >> bit) & 1][node]
            if node == -1:
                return 0
        return counts[node]

    # Remove one current copy from group if present. Return success in O(k).
    def erase(self, num, group=0):
        counts = self._column(group)
        if num < 0 or num.bit_length() > self.k:
            return False
        num ^= self._tag
        path = []
        node = 0
        for bit in range(self.k - 1, -1, -1):
            side = self._children[(num >> bit) & 1]
            path.append((node, side))
            node = side[node]
            if node == -1:
                return False
        if not counts[node]:
            return False
        total = self._total
        counts[0] -= 1
        if counts is not total:
            total[0] -= 1
        for parent, side in reversed(path):
            node = side[parent]
            counts[node] -= 1
            if counts is not total:
                total[node] -= 1
            if total[node] == 0:
                side[parent] = -1
                self._free.append(node)
        return True

    # Remove one current copy if present, preserving the original no-result API.
    def delete(self, num, group=0):
        self.erase(num, group)

    # For x >= 0 return the zero-based kth smallest XOR in group in O(width).
    # Require 0 <= k < size(group). Repeated keys occupy separate ranks.
    def kth_xor(self, x, k, group=0):
        counts = self._column(group)
        if x < 0 or not counts[0]:
            raise ValueError("XOR queries need a nonnegative key and a nonempty group")
        if not 0 <= k < counts[0]:
            raise IndexError("Invalid XOR rank")
        x ^= self._tag
        result = x
        node = 0
        for bit in range(self.k - 1, -1, -1):
            b = (x >> bit) & 1
            same = self._children[b][node]
            smaller = counts[same] if same != -1 else 0
            if k >= smaller:
                k -= smaller
                b ^= 1
            node = self._children[b][node]
            result ^= b << bit
        return result

    # Return the current stored key producing kth_xor(x, k, group) in O(width).
    def kth_key(self, x, k, group=0):
        return x ^ self.kth_xor(x, k, group)

    # For v >= 0 return the maximum XOR in a nonempty group in O(k).
    def findMaxXor(self, v, group=0):
        return self.kth_xor(v, self.size(group) - 1, group)

    # For v >= 0 return the minimum XOR in a nonempty group in O(k).
    def findMinXor(self, v, group=0):
        return self.kth_xor(v, 0, group)

    # Return the current key maximizing XOR with x >= 0 in a nonempty group.
    def max_key(self, x, group=0):
        return x ^ self.findMaxXor(x, group)

    # Return the current key minimizing XOR with x >= 0 in a nonempty group.
    def min_key(self, x, group=0):
        return x ^ self.findMinXor(x, group)

    # Count group copies with (num ^ key) < limit for any integer limit and num >= 0.
    def countXorLessThan(self, num, limit, group=0):
        if num < 0:
            raise ValueError("XOR key must be nonnegative")
        counts = self._column(group)
        num ^= self._tag
        if num >> self.k != limit >> self.k:
            return counts[0] if num >> self.k < limit >> self.k else 0
        node = result = 0
        for bit in range(self.k - 1, -1, -1):
            side = (num >> bit) & 1
            if limit >> bit & 1:
                same = self._children[side][node]
                if same != -1:
                    result += counts[same]
                side ^= 1
            node = self._children[side][node]
            if node == -1:
                break
        return result

    # Count group copies with (num ^ key) <= limit for num >= 0.
    def countXorLessThanEqual(self, num, limit, group=0):
        return self.countXorLessThan(num, limit + 1, group)

    # Count group copies with (num ^ key) > limit for num >= 0.
    def countXorGreaterThan(self, num, limit, group=0):
        return self.size(group) - self.countXorLessThanEqual(num, limit, group)

    # Count group copies with (num ^ key) >= limit for num >= 0.
    def countXorGreaterThanEqual(self, num, limit, group=0):
        return self.size(group) - self.countXorLessThan(num, limit, group)


BinaryTrie = Trie
