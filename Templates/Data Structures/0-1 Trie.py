"""Single-group binary multiset trie. Use the array version for shared groups."""


class XorTrieNode:
    __slots__ = ("count", "children")

    # Create an empty prefix with a subtree count and two optional child nodes.
    def __init__(self):
        self.count = 0
        self.children = [None, None]


TrieNode = XorTrieNode


class Trie:
    __slots__ = ("root", "MAX_BIT", "_tag")

    # Set the highest stored bit (inclusive) before inserting unsigned integers.
    def __init__(self, max_bit=30):
        if max_bit < 0:
            raise ValueError("max_bit must be nonnegative")
        self.root = XorTrieNode()
        self.MAX_BIT = max_bit
        self._tag = 0

    # Return the total multiplicity in O(1).
    def size(self):
        return self.root.count

    # XOR all existing keys with a mask fitting MAX_BIT + 1 bits in O(1).
    def xor_all(self, mask):
        if mask < 0 or mask.bit_length() > self.MAX_BIT + 1:
            raise ValueError("Mask outside the trie width")
        self._tag ^= mask

    # Add one copy of num in [0, 2**(MAX_BIT + 1)).
    def insert(self, num):
        if num < 0 or num.bit_length() > self.MAX_BIT + 1:
            raise ValueError("Number outside the trie width")
        num ^= self._tag
        node = self.root
        node.count += 1
        for bit in range(self.MAX_BIT, -1, -1):
            side = (num >> bit) & 1
            if node.children[side] is None:
                node.children[side] = XorTrieNode()
            node = node.children[side]
            node.count += 1

    # Return the number of copies of the current key num in O(width).
    def count(self, num):
        if num < 0 or num.bit_length() > self.MAX_BIT + 1:
            return 0
        num ^= self._tag
        node = self.root
        for bit in range(self.MAX_BIT, -1, -1):
            node = node.children[(num >> bit) & 1]
            if node is None:
                return 0
        return node.count

    # Remove one current copy if present and return success in O(width).
    def erase(self, num):
        if num < 0 or num.bit_length() > self.MAX_BIT + 1:
            return False
        num ^= self._tag
        node = self.root
        path = []
        for bit in range(self.MAX_BIT, -1, -1):
            side = (num >> bit) & 1
            path.append((node, side))
            node = node.children[side]
            if node is None:
                return False
        self.root.count -= 1
        for parent, side in path:
            node = parent.children[side]
            node.count -= 1
            if node.count == 0:
                parent.children[side] = None
                break
        return True

    # Remove one current copy if present, preserving the original no-result API.
    def delete(self, num):
        self.erase(num)

    # For x >= 0 return the zero-based kth smallest XOR in O(width).
    # Require 0 <= k < size(). Repeated keys occupy separate ranks.
    def kth_xor(self, x, k):
        if x < 0 or not self.root.count:
            raise ValueError("XOR queries need a nonnegative key and a nonempty trie")
        if not 0 <= k < self.root.count:
            raise IndexError("Invalid XOR rank")
        x ^= self._tag
        node = self.root
        result = x
        for bit in range(self.MAX_BIT, -1, -1):
            side = (x >> bit) & 1
            same = node.children[side]
            smaller = same.count if same is not None else 0
            if k >= smaller:
                k -= smaller
                side ^= 1
            result ^= side << bit
            node = node.children[side]
        return result

    # Return the current stored key producing kth_xor(x, k) in O(width).
    def kth_key(self, x, k):
        return x ^ self.kth_xor(x, k)

    # Return max(num ^ x) over stored x. Require num >= 0 and at least one key.
    def maxXor(self, num):
        return self.kth_xor(num, self.size() - 1)

    # Return min(num ^ x) over stored x. Require num >= 0 and at least one key.
    def minXor(self, num):
        return self.kth_xor(num, 0)

    # Return the current key maximizing XOR with x >= 0 in a nonempty trie.
    def max_key(self, x):
        return x ^ self.maxXor(x)

    # Return the current key minimizing XOR with x >= 0 in a nonempty trie.
    def min_key(self, x):
        return x ^ self.minXor(x)

    # Count copies with (num ^ x) < limit for any integer limit and num >= 0.
    def countXorLessThan(self, num, limit):
        if num < 0:
            raise ValueError("XOR key must be nonnegative")
        width = self.MAX_BIT + 1
        num ^= self._tag
        if num >> width != limit >> width:
            return self.root.count if num >> width < limit >> width else 0
        node = self.root
        count = 0
        for bit in range(self.MAX_BIT, -1, -1):
            side = (num >> bit) & 1
            if limit >> bit & 1:
                if node.children[side] is not None:
                    count += node.children[side].count
                side ^= 1
            node = node.children[side]
            if node is None:
                break
        return count

    # Count copies with (num ^ x) <= limit for num >= 0.
    def countXorLessThanEqual(self, num, limit):
        return self.countXorLessThan(num, limit + 1)

    # Count copies with (num ^ x) > limit for num >= 0.
    def countXorGreaterThan(self, num, limit):
        return self.root.count - self.countXorLessThanEqual(num, limit)

    # Count copies with (num ^ x) >= limit for num >= 0.
    def countXorGreaterThanEqual(self, num, limit):
        return self.root.count - self.countXorLessThan(num, limit)

    countXorGreatThanEqual = countXorGreaterThanEqual
