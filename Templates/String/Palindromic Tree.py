"""Online palindromic tree (eertree) for hashable symbols, including overlaps."""


class PalindromicTree:
    # Build from a string or any iterable. Expected O(n) time and space.
    # Nodes 0 and 1 are the imaginary and empty roots. Real IDs start at 2.
    # For byte strings and ASCII text, pack transitions automatically. Set
    # compact=True to start in packed mode for a stream, False to force dicts.
    def __init__(self, text=(), *, compact=None):
        self._text = []
        self._length = [-1, 0]
        self._link = [0, 0]
        if compact is None:
            compact = isinstance(text, (bytes, bytearray)) or (type(text) is str and text.isascii())
        self._packed = {} if compact else None
        self._next = None if compact else [{}, {}]
        self._end = [0, 0]
        self._depth = [0, 0]
        self._seeds = [0, 0]
        self._last = self._best = 1
        self._total = 0
        for ch in text:
            self.extend(ch)

    # After appending ch at index i, follow suffix links until the palindrome
    # at node v can be wrapped in ch. The length -1 root always succeeds.
    def _base(self, v, i, ch):
        while True:
            j = i - self._length[v] - 1
            if j >= 0 and (j == i or self._text[j] == ch):
                return v
            v = self._link[v]

    # Unpack once if a later symbol is outside the byte/Latin-1 domain.
    # Tagged keys distinguish integer bytes from one-character strings.
    def _unpack(self):
        rows = [{} for _ in self._length]
        for key, child in self._packed.items():
            code = key & 511
            rows[key >> 9][chr(code) if code < 256 else code-256] = child
        self._next = rows
        self._packed = None

    # Append one symbol and return the longest palindromic suffix node.
    # At most one node is created. Expected amortized O(1) per append.
    def extend(self, ch):
        i = len(self._text)
        self._text.append(ch)
        v = self._base(self._last, i, ch)
        packed = self._packed
        if packed is not None:
            if type(ch) is str and len(ch) == 1 and ord(ch) < 256:
                code = ord(ch)
            elif type(ch) is int and 0 <= ch < 256:
                code = ch + 256
            else:
                self._unpack()
                packed = None
        if packed is None:
            node = self._next[v].get(ch)
        else:
            node = packed.get((v << 9) | code)
        if node is None:
            node = len(self._length)
            length = self._length[v] + 2
            link = 1
            if length != 1:
                base = self._base(self._link[v], i, ch)
                link = self._next[base][ch] if packed is None else packed[(base << 9) | code]
            if packed is None:
                self._next[v][ch] = node
                self._next.append({})
            else:
                packed[(v << 9) | code] = node
            self._length.append(length)
            self._link.append(link)
            self._depth.append(self._depth[link] + 1)
            self._end.append(i + 1)
            self._seeds.append(0)
            if length > self._length[self._best]:
                self._best = node
        self._last = node
        self._seeds[node] += 1
        self._total += self._depth[node]
        return node

    # Return the number of distinct nonempty palindromes in O(1).
    def distinct_count(self):
        return len(self._length) - 2

    # Return the number of nonempty palindromic substrings with multiplicity.
    def total_occurrences(self):
        return self._total

    # Return the longest palindromic suffix length, zero for empty input.
    def longest_suffix(self):
        return self._length[self._last]

    # Return the longest proper palindromic suffix node of a real palindrome.
    def link(self, node):
        if not 2 <= node < len(self._link):
            raise IndexError("Expected a palindrome node")
        return self._link[node]

    # Return the first occurrence as a zero-based half-open interval [l,r).
    def span(self, node):
        if not 2 <= node < len(self._length):
            raise IndexError("Expected a palindrome node")
        return self._end[node] - self._length[node], self._end[node]

    # Return the earliest longest palindrome interval or (0,0) for empty input.
    def longest(self):
        return self.span(self._best) if self._best > 1 else (0, 0)

    # Return a fresh list of occurrence counts by node in O(nodes), roots zero.
    # Suffix links always point to older nodes, so reverse creation order works.
    def frequencies(self):
        counts = self._seeds.copy()
        for v in range(len(counts)-1, 1, -1):
            counts[self._link[v]] += counts[v]
        counts[1] = 0
        return counts
