"""Count decimal integers accepted by a finite-state digit rule without recursion."""


class DigitDP:
    # Use a hashable initial state and pure callbacks. step(state, digit) returns
    # the next hashable state or None to reject a prefix. accept(state) decides
    # whether a complete number counts. Use a positive mod for modular counts.
    # Padding zeroes are skipped. The number zero is read as a single digit 0.
    # Set states=S for dense integer states 0..S-1. The rule must cover every state.
    def __init__(self, initial, step, accept, mod=None, *, states=None):
        if initial is None or (mod is not None and mod <= 0):
            raise ValueError("None is reserved for rejection and mod must be positive")
        self.initial = initial
        self.step = step
        self.accept = accept
        self.mod = mod
        self._empty = object()
        self._transitions = {}
        self._dense = None if states is None else self._build_dense(states)
        self._suffix = []
        self._prefix_sums = []

    # Precompute digit transitions once. Reserve S for padding and -1 for rejection.
    def _build_dense(self, states):
        if not isinstance(states, int) or states < 1:
            raise ValueError("Expected a positive number of states")
        if not isinstance(self.initial, int) or not 0 <= self.initial < states:
            raise ValueError("Initial state outside the dense state range")
        rows = []
        for state in range(states):
            row = []
            for digit in range(10):
                target = self.step(state, digit)
                if target is None:
                    target = -1
                elif not isinstance(target, int) or not 0 <= target < states:
                    raise ValueError("Transition outside the dense state range")
                row.append(target)
            rows.append(row)
        rows.append([states] + rows[self.initial][1:])
        return rows

    # Normalize a nonnegative integer or decimal string without parsing long strings as integers.
    @staticmethod
    def _digits(bound):
        if isinstance(bound, int):
            if bound < 0:
                raise ValueError("Expected a nonnegative decimal bound")
            try:
                bound = str(bound)
            except ValueError:
                # Some interpreters cap decimal conversion. Leave global limits alone.
                chunks = []
                base = 10**512
                while bound:
                    bound, part = divmod(bound, base)
                    chunks.append(str(part).zfill(512))
                bound = "".join(reversed(chunks))
        if not isinstance(bound, str) or not bound.isascii() or not bound.isdecimal():
            raise ValueError("Expected a nonnegative decimal bound")
        return bound.lstrip("0") or "0"

    # For a live state, cache all ten successors, keeping leading padding separate.
    def _row(self, state):
        row = self._transitions.get(state)
        if row is None:
            if state is self._empty:
                row = [self._empty] + [self.step(self.initial, d) for d in range(1, 10)]
            else:
                row = [self.step(state, d) for d in range(10)]
            self._transitions[state] = row
        return row

    # Decide whether a complete path counts. Convert the all-padding path to digit zero.
    def _accepted(self, state):
        if state is self._empty:
            state = self.step(self.initial, 0)
        return state is not None and self.accept(state)

    # For repeated dense queries, cache counts by remaining length and state.
    # O(10*S*max_digits) operations and O(S*max_digits) counts. Pass 0 to free.
    # With exact counts, the integers themselves can grow with the digit limit.
    # With prefix_sums=True, store ten counts per state and remaining length.
    # Each cached query then uses one addition per input digit. False drops the extra table.
    def prepare_suffix(self, max_digits, *, prefix_sums=False):
        if not isinstance(max_digits, int) or max_digits < 0:
            raise ValueError("Expected a nonnegative digit limit")
        if not max_digits:
            self._suffix.clear()
            self._prefix_sums.clear()
            return
        rows = self._dense
        if rows is None:
            raise ValueError("Suffix caching requires states=S")
        table, mod = self._suffix, self.mod
        if not table:
            one = 0 if mod == 1 else 1
            base = [one if self.accept(s) else 0 for s in range(len(rows) - 1)]
            zero = rows[self.initial][0]
            base.append(base[zero] if zero >= 0 else 0)
            table.append(base)
        while len(table) < max_digits:
            prev = table[-1]
            counts = [0] * len(rows)
            for s, edges in enumerate(rows):
                total = 0
                for to in edges:
                    if to >= 0:
                        total += prev[to]
                counts[s] = total if mod is None else total % mod
            table.append(counts)
        prefix = self._prefix_sums
        if not prefix_sums:
            prefix.clear()
            return
        while len(prefix) < len(table):
            counts = table[len(prefix)]
            sums = [0] * (10 * len(rows))
            for s, edges in enumerate(rows):
                total = 0
                for d in range(1, 10):
                    to = edges[d - 1]
                    if to >= 0:
                        total += counts[to]
                    sums[10*s + d] = total if mod is None else total % mod
            prefix.append(sums)

    # Add completions at each first smaller digit, then follow the tight prefix.
    def _cached_prefix(self, digits, inclusive):
        rows, table, mod = self._dense, self._suffix, self.mod
        prefix = self._prefix_sums
        state = len(rows) - 1
        remaining = len(digits)
        total = 0
        for ch in digits:
            remaining -= 1
            counts = table[remaining]
            edges = rows[state]
            limit = ord(ch) - 48
            if prefix:
                total += prefix[remaining][10*state + limit]
            else:
                for digit in range(limit):
                    target = edges[digit]
                    if target >= 0:
                        total += counts[target]
            state = edges[limit]
            if state < 0:
                break
        if inclusive and state >= 0:
            total += table[0][state]
        return total if mod is None else total % mod

    # For normalized decimal digits, count smaller numbers, optionally including the bound.
    # Track the unique equal prefix separately from all strictly smaller prefixes.
    def _prefix(self, digits, inclusive):
        if len(digits) <= len(self._suffix):
            return self._cached_prefix(digits, inclusive)
        if self._dense is not None:
            return self._dense_prefix(digits, inclusive)
        tight = self._empty
        loose = {}
        mod = self.mod
        for ch in digits:
            limit = ord(ch) - 48
            following = {}
            for state, count in loose.items():
                for target in self._row(state):
                    if target is not None:
                        following[target] = following.get(target, 0) + count
            if tight is not None:
                row = self._row(tight)
                for digit in range(limit):
                    target = row[digit]
                    if target is not None:
                        following[target] = following.get(target, 0) + 1
                tight = row[limit]
            if mod is not None:
                for state in following:
                    following[state] %= mod
            loose = following

        total = sum(count for state, count in loose.items() if self._accepted(state))
        if inclusive and self._accepted(tight):
            total += 1
        return total if mod is None else total % mod

    # Count with two rolling arrays in O(10*D*S) time. No recursion on digit positions.
    def _dense_prefix(self, digits, inclusive):
        rows, mod = self._dense, self.mod
        size = len(rows)
        padding = tight = size - 1
        loose = [0] * size
        for ch in digits:
            limit = ord(ch) - 48
            following = [0] * size
            for state, count in enumerate(loose):
                if count:
                    for target in rows[state]:
                        if target >= 0:
                            following[target] += count
            if tight >= 0:
                row = rows[tight]
                for digit in range(limit):
                    target = row[digit]
                    if target >= 0:
                        following[target] += 1
                tight = row[limit]
            if mod is not None:
                for state in range(size):
                    following[state] %= mod
            loose = following

        if inclusive and tight >= 0:
            loose[tight] += 1
        # A path consisting entirely of padding represents one real digit zero.
        zero = rows[self.initial][0]
        if zero >= 0:
            loose[zero] += loose[padding]
        total = sum(loose[s] for s in range(padding) if loose[s] and self.accept(s))
        return total if mod is None else total % mod

    # Count accepted numbers in [0, bound]. Prefer decimal strings for huge bounds.
    # Cached lengths cost O(10*D). Otherwise use O(10*D*S) operations and O(10*S) space.
    def count_up_to(self, bound):
        return self._prefix(self._digits(bound), True)

    # Count accepted numbers in the inclusive interval [low, high]. Use strings for huge bounds.
    # Two linear passes avoid converting or decrementing the lower bound. Empty ranges return 0.
    def count_range(self, low, high):
        low = self._digits(low)
        high = self._digits(high)
        if (len(low), low) > (len(high), high):
            return 0
        count = self._prefix(high, True) - self._prefix(low, False)
        return count if self.mod is None else count % self.mod
