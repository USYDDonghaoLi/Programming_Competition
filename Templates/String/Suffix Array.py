"""Standalone SA-IS, adapted from the adjacent ACL by shakayami string template."""

from array import array


# Pass integer symbols in [0, upper] with upper >= 0. Return sorted suffix
# indices using SA-IS in O(n + upper) time and space.
def _sa_is(s, upper):
    n = len(s)
    if n < 2:
        return list(range(n))
    if n == 2:
        return [0, 1] if s[0] < s[1] else [1, 0]

    is_s = bytearray(n)
    for i in range(n - 2, -1, -1):
        is_s[i] = is_s[i + 1] if s[i] == s[i + 1] else s[i] < s[i + 1]

    # Each bucket has an L-type prefix and an S-type suffix.
    start_l = [0] * (upper + 1)
    start_s = [0] * (upper + 1)
    for i, c in enumerate(s):
        if is_s[i]:
            start_l[c + 1] += 1
        else:
            start_s[c] += 1
    for c in range(upper + 1):
        start_s[c] += start_l[c]
        if c < upper:
            start_l[c + 1] += start_s[c]

    # Place LMS positions in the supplied order and induce both suffix types.
    def induce(positions):
        sa = [-1] * n
        cursor = start_s[:]
        for pos in positions:
            c = s[pos]
            sa[cursor[c]] = pos
            cursor[c] += 1
        cursor = start_l[:]
        sa[cursor[s[-1]]] = n - 1
        cursor[s[-1]] += 1
        for v in sa:
            if v > 0 and not is_s[v - 1]:
                c = s[v - 1]
                sa[cursor[c]] = v - 1
                cursor[c] += 1
        cursor = start_l[:]
        for v in reversed(sa):
            if v > 0 and is_s[v - 1]:
                c = s[v - 1] + 1
                cursor[c] -= 1
                sa[cursor[c]] = v - 1
        return sa

    lms_index = [-1] * n
    lms = []
    for i in range(1, n):
        if not is_s[i - 1] and is_s[i]:
            lms_index[i] = len(lms)
            lms.append(i)
    sa = induce(lms)
    m = len(lms)
    if m <= 1:
        return sa

    ordered = [v for v in sa if lms_index[v] >= 0]
    reduced = [0] * m
    rank = 0
    for i in range(1, m):
        left, right = ordered[i - 1], ordered[i]
        a, b = lms_index[left], lms_index[right]
        end_a = lms[a + 1] if a + 1 < m else n
        end_b = lms[b + 1] if b + 1 < m else n
        # Compare through the next LMS symbol, including the end sentinel.
        if end_a - left != end_b - right or end_a == n or end_b == n:
            rank += 1
        else:
            while left <= end_a and s[left] == s[right]:
                left += 1
                right += 1
            if left <= end_a:
                rank += 1
        reduced[b] = rank

    if rank + 1 < m:
        order = _sa_is(reduced, rank)
        ordered = [lms[i] for i in order]
    return induce(ordered)


# Validate integer symbols in [0, upper] and return suffix indices in O(n + upper).
def suffix_array_upper(s, upper):
    if upper < 0 or any(not 0 <= c <= upper for c in s):
        raise ValueError("Invalid alphabet bound")
    return _sa_is(s, upper)


# Return lexicographically sorted suffix indices for a string or comparable sequence.
# Dense text and bytes take O(n). Other alphabets use O(n log n) compression.
def suffix_array(s):
    n = len(s)
    if n == 0:
        return []
    if isinstance(s, (bytes, bytearray)):
        return _sa_is(s, 255)
    if isinstance(s, str):
        codes = list(map(ord, s))
        upper = max(codes)
        if upper <= max(255, n):
            return _sa_is(codes, upper)
        ranks = {c: i for i, c in enumerate(sorted(set(codes)))}
        return _sa_is([ranks[c] for c in codes], len(ranks) - 1)
    if isinstance(s[0], int) and all(isinstance(c, int) for c in s):
        low, high = min(s), max(s)
        if high - low <= max(n, 255):
            codes = [c - low for c in s] if low else s
            return _sa_is(codes, high - low)

    order = sorted(range(n), key=s.__getitem__)
    codes = [0] * n
    rank = 0
    for i, pos in enumerate(order):
        if i and s[order[i - 1]] != s[pos]:
            rank += 1
        codes[pos] = rank
    return _sa_is(codes, rank)


# Supply the suffix array of s or build it first at extra cost. Return adjacent longest common prefix lengths
# in suffix order, or [] for fewer than two suffixes, in O(n) time and space.
def lcp_array(s, sa=None):
    if sa is None:
        sa = suffix_array(s)
    return _kasai(s, sa, [0] * len(s))


# Fill the inverse permutation in a caller-supplied list and return adjacent LCPs.
def _kasai(s, sa, rank):
    n = len(s)
    if len(sa) != n:
        raise ValueError("Suffix array length mismatch")
    for i, pos in enumerate(sa):
        rank[pos] = i
    if n < 2:
        return []
    lcp = [0] * (n - 1)
    common = 0
    for i in range(n):
        if rank[i] == 0:
            common = 0
            continue
        j = sa[rank[i] - 1]
        while i + common < n and j + common < n and s[i + common] == s[j + common]:
            common += 1
        lcp[rank[i] - 1] = common
        if common:
            common -= 1
    return lcp


class SuffixIndex:
    # Index an ordered sequence in suffix_array time plus O(n). Optionally pass
    # its known suffix permutation. Set reuse_rank=True to keep Kasai's ranks,
    # skipping a second allocation and scan. Treat sa and adjacent_lcp as read-only.
    def __init__(self, s, sa=None, *, reuse_rank=False):
        self.n = n = len(s)
        self.sa = sa = suffix_array(s) if sa is None else list(sa)
        if reuse_rank:
            self._rank = [-1] * (n + 1)
            adjacent = _kasai(s, sa, self._rank)
        else:
            adjacent = lcp_array(s, sa)
            self._rank = [-1] * (n + 1)
            for i, pos in enumerate(sa):
                self._rank[pos] = i
        self.adjacent_lcp = adjacent
        self._distinct = n * (n + 1) // 2 - sum(adjacent)
        best = start = 0
        for i, length in enumerate(adjacent):
            if length >= best and length:
                first = min(sa[i], sa[i + 1])
                if length > best or first < start:
                    best, start = length, first
        self._repeat = start, start + best
        self._minima = []
        self._masks = None

    # Return the zero-based rank of s[i:] in O(1). The empty suffix at n ranks -1.
    def rank(self, i):
        if not 0 <= i <= self.n:
            raise IndexError("Invalid suffix start")
        return self._rank[i]

    # Optionally warm the lazy RMQ table of m = floor((n-1)/32) full blocks.
    # O(n + m log(m+1)) time and O(m log(m+1)) extra 32-bit entries, once.
    # For many queries, masks=True adds one 32-bit monotone-stack mask per LCP.
    def prepare_rmq(self, masks=False):
        values = self.adjacent_lcp
        if masks and self._masks is None:
            stack = array("I")
            live = 0
            for i, value in enumerate(values):
                offset = i & 31
                if not offset:
                    live = 0
                while live:
                    top = live.bit_length() - 1
                    if values[i - offset + top] <= value:
                        break
                    live ^= 1 << top
                live |= 1 << offset
                stack.append(live)
            self._masks = stack
        m = len(values) // 32
        if self._minima or not m:
            return
        table = [array("I", (min(values[i:i + 32]) for i in range(0, 32 * m, 32)))]
        half = 1
        while 2 * half <= m:
            prev = table[-1]
            table.append(array("I", (min(prev[i], prev[i + half]) for i in range(len(prev) - half))))
            half *= 2
        self._minima = table

    # Read the leftmost minimum of a nonempty interval within a single block.
    def _inside(self, lo, hi):
        live = self._masks[hi - 1] >> (lo & 31)
        return self.adjacent_lcp[lo + (live & -live).bit_length() - 1]

    # Return LCP(s[i:], s[j:]) for 0 <= i,j <= n in O(1) after lazy RMQ setup.
    def lcp(self, i, j):
        lo, hi = self.rank(i), self.rank(j)
        if i == j:
            return self.n - i
        if lo > hi:
            lo, hi = hi, lo
        if lo < 0:
            return 0
        a, b = (lo + 31) // 32, hi // 32
        values = self.adjacent_lcp
        if self._masks is not None:
            if lo // 32 == (hi - 1) // 32:
                return self._inside(lo, hi)
            best = self.n
            if lo < 32 * a:
                best = self._inside(lo, 32 * a)
            if 32 * b < hi:
                best = min(best, self._inside(32 * b, hi))
            if a < b:
                k = (b - a).bit_length() - 1
                row = self._minima[k]
                best = min(best, row[a], row[b - (1 << k)])
            return best
        if a >= b:
            return min(values[lo:hi])
        if not self._minima:
            self.prepare_rmq()
        k = (b - a).bit_length() - 1
        row = self._minima[k]
        best = min(row[a], row[b - (1 << k)])
        if lo < 32 * a:
            best = min(best, min(values[lo:32 * a]))
        if 32 * b < hi:
            best = min(best, min(values[32 * b:hi]))
        return best

    # Compare two half-open substrings in O(1) after lazy RMQ setup.
    # Return -1, 0 or 1 for smaller, equal or greater, including empty slices.
    def compare_substring(self, l1, r1, l2, r2):
        if not (0 <= l1 <= r1 <= self.n and 0 <= l2 <= r2 <= self.n):
            raise IndexError("Invalid half-open range")
        a, b = r1 - l1, r2 - l2
        if not a or not b or self.lcp(l1, l2) >= min(a, b):
            return (a > b) - (a < b)
        return -1 if self._rank[l1] < self._rank[l2] else 1

    # Compare two valid half-open slices exactly in O(1) after lazy RMQ setup.
    def equal_substring(self, l1, r1, l2, r2):
        return r1 - l1 == r2 - l2 and self.compare_substring(l1, r1, l2, r2) == 0

    # Return the number of distinct nonempty substrings in O(1).
    def count_distinct_substrings(self):
        return self._distinct

    # Return the leftmost longest repeat [l,r), allowing overlaps, or (0,0) in O(1).
    def longest_repeated_substring(self):
        return self._repeat


# For any indexable sequence, return LCP(s, s[i:]) for all i in O(n). Empty input gives [].
def z_algorithm(s) -> list:
    n = len(s)
    z = [0] * n
    left = right = 0
    for i in range(1, n):
        if i < right:
            z[i] = min(right - i, z[i - left])
        while i + z[i] < n and s[z[i]] == s[i + z[i]]:
            z[i] += 1
        if i + z[i] > right:
            left, right = i, i + z[i]
    if n:
        z[0] = n
    return z


# Return all zero-based starts, including overlaps and all gaps for an empty pattern.
# For text length n and pattern length m, use O(n + m) time and O(m) space plus output.
def find_all_occurrences(text: str, pattern: str) -> list:
    n, m = len(text), len(pattern)
    if not m:
        return list(range(n + 1))
    if m > n:
        return []
    z = z_algorithm(pattern)
    starts = []
    left = right = 0
    for i in range(n - m + 1):
        # text[left:right] matches the pattern prefix reaching farthest so far.
        matched = min(right - i, z[i - left]) if i < right else 0
        while matched < m and text[i + matched] == pattern[matched]:
            matched += 1
        if i + matched > right:
            left, right = i, i + matched
        if matched == m:
            starts.append(i)
    return starts
