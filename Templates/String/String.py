"""String hashing, lowercase tries and unsigned 32-bit XOR tries."""


class StringHash:
    # Supply a string, a base and a positive modulus. Build prefix tables in O(n).
    def __init__(self, string: str, base: int = 131, mod: int = 10**9 + 7):
        if mod <= 0:
            raise ValueError("Expected a positive modulus")
        self.n = len(string)
        self.base = base
        self.mod = mod
        self.power = [1]
        self.hash_val = [0]
        for ch in string:
            self.power.append(self.power[-1] * base % mod)
            self.hash_val.append((self.hash_val[-1] * base + ord(ch) - 96) % mod)

    # Return the hash of the inclusive zero-based range [left, right] in O(1).
    def get_hash(self, left: int, right: int) -> int:
        if not 0 <= left <= right < self.n:
            raise IndexError("Invalid substring")
        return (
            self.hash_val[right + 1] - self.hash_val[left] * self.power[right - left + 1]
        ) % self.mod

    # Compare inclusive ranges by length and hash in O(1). Collisions are possible.
    def is_substring_equal(self, l1: int, r1: int, l2: int, r2: int) -> bool:
        return r1 - l1 == r2 - l2 and self.get_hash(l1, r1) == self.get_hash(l2, r2)


# Validate a new suffix before any of its nodes become reachable.
def _check_trie_suffix(word, start):
    for i in range(start, len(word)):
        if not "a" <= word[i] <= "z":
            raise ValueError("Expected only a-z")


class TrieArray:
    # Start with the root. Optionally cap the number of nodes, including the root.
    def __init__(self, max_nodes: int = None):
        if max_nodes is not None and max_nodes < 1:
            raise ValueError("The root needs one node")
        self.max_nodes = max_nodes
        self.node_count = 1
        self.children = [[0] * 26]
        self.is_end = [False]

    # Walk a-z characters in O(length). Return a node index or -1, creating nodes on request.
    def _walk(self, word, create=False):
        node = 0
        growing = False
        for i, ch in enumerate(word):
            c = ord(ch) - 97
            if not 0 <= c < 26:
                raise ValueError("Expected only a-z")
            if not self.children[node][c]:
                if not create:
                    return -1
                if not growing:
                    if self.max_nodes is not None and self.node_count + len(word) - i > self.max_nodes:
                        raise ValueError("Node budget exceeded")
                    _check_trie_suffix(word, i + 1)
                    growing = True
                self.children[node][c] = self.node_count
                self.children.append([0] * 26)
                self.is_end.append(False)
                self.node_count += 1
            node = self.children[node][c]
        return node

    # Insert a lowercase word, including the empty string, in O(length).
    def insert(self, word: str) -> None:
        self.is_end[self._walk(word, True)] = True

    # Return whether this complete lowercase word was inserted, in O(length).
    def search(self, word: str) -> bool:
        node = self._walk(word)
        return node != -1 and self.is_end[node]

    # Return whether a path for this lowercase prefix exists in O(length).
    def starts_with(self, prefix: str) -> bool:
        return self._walk(prefix) != -1


class TrieNode:
    __slots__ = ("children", "is_end")

    # Use a fresh node as the root of an initially empty lowercase trie.
    def __init__(self):
        self.children = [None] * 26
        self.is_end = False

    # Follow a-z characters from this node. Return the last node or None, optionally inserting.
    def _walk(self, word, create=False):
        node = self
        growing = False
        for i, ch in enumerate(word):
            c = ord(ch) - 97
            if not 0 <= c < 26:
                raise ValueError("Expected only a-z")
            if node.children[c] is None:
                if not create:
                    return None
                if not growing:
                    _check_trie_suffix(word, i + 1)
                    growing = True
                node.children[c] = type(self)()
            node = node.children[c]
        return node

    # Insert a lowercase word from this node in O(length).
    def insert(self, word: str) -> None:
        self._walk(word, True).is_end = True

    # Return whether the full lowercase word exists from here in O(length).
    def search(self, word: str) -> bool:
        node = self._walk(word)
        return node is not None and node.is_end

    # Return whether the lowercase prefix has a path from here in O(length).
    def starts_with(self, prefix: str) -> bool:
        return self._walk(prefix) is not None


class BinaryTrieNode:
    __slots__ = ("children",)

    # Create an empty node. Use the same root for all unsigned 32-bit inputs.
    def __init__(self):
        self.children = [None, None]

    # Insert an unsigned 32-bit number from this root in 32 steps.
    def insert(self, num: int) -> None:
        if not 0 <= num < 1 << 32:
            raise ValueError("Expected an unsigned 32-bit integer")
        node = self
        for bit in range(31, -1, -1):
            b = (num >> bit) & 1
            if node.children[b] is None:
                node.children[b] = BinaryTrieNode()
            node = node.children[b]

    # Follow preferred XOR bits from a nonempty root. Pass 1 for maximum or 0 for minimum.
    def _xor(self, num, prefer):
        if not 0 <= num < 1 << 32 or not any(self.children):
            raise ValueError("Expected a nonempty trie and an unsigned 32-bit integer")
        result = 0
        node = self
        for bit in range(31, -1, -1):
            b = (num >> bit) & 1
            take = b ^ prefer
            if node.children[take] is None:
                take ^= 1
            result |= (take ^ b) << bit
            node = node.children[take]
        return result

    # Given a nonempty trie and uint32 num, return the maximum XOR value in 32 steps.
    def find_max_xor(self, num: int) -> int:
        return self._xor(num, 1)

    # Given a nonempty trie and uint32 num, return the minimum XOR value in 32 steps.
    def find_min_xor(self, num: int) -> int:
        return self._xor(num, 0)


class BinaryTrie:
    # Optionally cap nodes including the root. At most 1 + 32*n are needed for n numbers.
    def __init__(self, max_nodes: int = None):
        if max_nodes is not None and max_nodes < 1:
            raise ValueError("The root needs one node")
        self.max_nodes = max_nodes
        self.node_count = 1
        self.children = [[0, 0]]

    # Insert an unsigned 32-bit number. Check the budget before creating a missing suffix.
    def insert(self, num: int) -> None:
        if not 0 <= num < 1 << 32:
            raise ValueError("Expected an unsigned 32-bit integer")
        node = 0
        for bit in range(31, -1, -1):
            b = (num >> bit) & 1
            if not self.children[node][b]:
                if self.max_nodes is not None and self.node_count + bit + 1 > self.max_nodes:
                    raise ValueError("Node budget exceeded")
                self.children[node][b] = self.node_count
                self.children.append([0, 0])
                self.node_count += 1
            node = self.children[node][b]

    # Greedily prefer XOR bits of 1 for maximum or 0 for minimum in a nonempty trie.
    def _xor(self, num, prefer):
        if self.node_count == 1 or not 0 <= num < 1 << 32:
            raise ValueError("Expected a nonempty trie and an unsigned 32-bit integer")
        result = node = 0
        for bit in range(31, -1, -1):
            b = (num >> bit) & 1
            take = b ^ prefer
            if not self.children[node][take]:
                take ^= 1
            result |= (take ^ b) << bit
            node = self.children[node][take]
        return result

    # Given a nonempty trie and uint32 num, return the maximum XOR value in 32 steps.
    def find_max_xor(self, num: int) -> int:
        return self._xor(num, 1)

    # Given a nonempty trie and uint32 num, return the minimum XOR value in 32 steps.
    def find_min_xor(self, num: int) -> int:
        return self._xor(num, 0)
