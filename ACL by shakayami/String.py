class string:
    # Pass integer symbols in [0, upper] with upper >= 0. Return sorted suffix
    # indices using SA-IS in O(n + upper) time and space.
    @staticmethod
    def sa_is(s, upper):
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
            order = string.sa_is(reduced, rank)
            ordered = [lms[i] for i in order]
        return induce(ordered)

    # Validate integer symbols in [0, upper] and return suffix indices in O(n + upper).
    @staticmethod
    def suffix_array_upper(s, upper):
        assert upper >= 0 and all(0 <= c <= upper for c in s)
        return string.sa_is(s, upper)

    # Return lexicographically sorted suffix indices for a string or comparable sequence.
    # Dense integer alphabets, dense text and bytes take O(n). Other alphabets
    # use O(n log n) compression.
    @staticmethod
    def suffix_array(s):
        n = len(s)
        if n == 0:
            return []
        if isinstance(s, (bytes, bytearray)):
            return string.sa_is(s, 255)
        if isinstance(s, str):
            codes = list(map(ord, s))
            upper = max(codes)
            if upper <= max(255, n):
                return string.sa_is(codes, upper)
            ranks = {c: i for i, c in enumerate(sorted(set(codes)))}
            return string.sa_is([ranks[c] for c in codes], len(ranks) - 1)
        if isinstance(s[0], int) and all(isinstance(c, int) for c in s):
            low, high = min(s), max(s)
            if high - low <= max(255, n):
                codes = [c - low for c in s] if low else s
                return string.sa_is(codes, high - low)

        order = sorted(range(n), key=s.__getitem__)
        codes = [0] * n
        rank = 0
        for i, pos in enumerate(order):
            if i and s[order[i - 1]] != s[pos]:
                rank += 1
            codes[pos] = rank
        return string.sa_is(codes, rank)

    # Supply the suffix array of s. Return adjacent longest common prefix lengths
    # in suffix order, or [] for fewer than two suffixes, in O(n) time and space.
    @staticmethod
    def lcp_array(s, sa):
        n = len(s)
        assert len(sa) == n
        if n < 2:
            return []
        rank = [0] * n
        for i, pos in enumerate(sa):
            rank[pos] = i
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

    # For a sequence s, return the common prefix length of s and each suffix
    # (z[0] = len(s) when nonempty) in O(n) time and space.
    @staticmethod
    def z_algorithm(s):
        n = len(s)
        if n == 0:
            return []
        z = [n] + [0] * (n - 1)
        left = right = 0
        for i in range(1, n):
            if i < right:
                z[i] = min(right - i, z[i - left])
            while i + z[i] < n and s[z[i]] == s[i + z[i]]:
                z[i] += 1
            if i + z[i] > right:
                left, right = i, i + z[i]
        return z
