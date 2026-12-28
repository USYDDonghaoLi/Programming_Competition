class KMP:
    # Supply text and pattern strings. Precompute pattern borders in O(m).
    def __init__(self, text: str, pattern: str):
        self.text = text
        self.pattern = pattern
        self.n = len(text)
        self.m = len(pattern)
        self.failure = [0] * (self.m + 1)
        self._matched_len = None
        self._searched = False
        self._build_failure_function()

    # Fill failure[k] with the longest proper border length of pattern[:k].
    def _build_failure_function(self) -> None:
        j = 0
        for i in range(1, self.m):
            while j and self.pattern[j] != self.pattern[i]:
                j = self.failure[j]
            if self.pattern[j] == self.pattern[i]:
                j += 1
            self.failure[i + 1] = j

    # Keep the legacy leading zero. After search(), materialize lengths on first access.
    @property
    def matched_len(self):
        if self._matched_len is None:
            if self._searched:
                self._scan()
            else:
                self._matched_len = [0]
        return self._matched_len

    # Cache the longest prefix ending at each text position in O(n) time and space.
    def _scan(self):
        lengths = self._matched_len
        if lengths is not None and len(lengths) == self.n + 1:
            return
        if lengths is None:
            lengths = self._matched_len = [0]
        if not self.m:
            lengths.extend([0] * self.n)
            return
        j = 0
        for ch in self.text:
            while j and self.pattern[j] != ch:
                j = self.failure[j]
            if self.pattern[j] == ch:
                j += 1
            lengths.append(j)
            if j == self.m:
                j = self.failure[j]

    # Return overlapping 1-based starts in O(n). Unless lengths were requested,
    # use only O(hits) additional space. An empty pattern matches all n+1 gaps.
    def search(self) -> list:
        self._searched = True
        m = self.m
        if self._matched_len is not None:
            self._scan()
            return [i - m + 1 for i, k in enumerate(self._matched_len) if k == m]
        if m == 0:
            return list(range(1, self.n + 2))
        if m > self.n:
            return []
        pattern, failure = self.pattern, self.failure
        starts = []
        j = 0
        for start, ch in enumerate(self.text, 2 - m):
            while j and pattern[j] != ch:
                j = failure[j]
            if pattern[j] == ch:
                j += 1
                if j == m:
                    starts.append(start)
                    j = failure[j]
        return starts

    # Return a copy of the border lengths for pattern prefixes of lengths 1..m.
    def get_failure_function(self) -> list:
        return self.failure[1:]

    # Return one matched prefix length per character, including full matches, in O(n).
    def get_matched_lengths(self) -> list:
        self._scan()
        return self._matched_len[1:]
