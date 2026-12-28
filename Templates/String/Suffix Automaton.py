"""Online suffix automaton for sequences of hashable symbols.

For alternating edits and counts of known lowercase patterns, the optional
ACOccurrenceCounter in AC Automation.py avoids rebuilding all suffix counts.
"""


class SuffixAutomaton:
    # Build from an optional iterable of symbols, e.g. a string or integer array.
    # Expected O(n) time and O(n) space with constant-time hashing and equality.
    def __init__(self, text=""):
        self._next = [{}]
        self._link = [-1]
        self._length = [0]
        self._last = 0
        self._distinct = 0
        self._seeds = [0]
        self._counts = None
        for symbol in text:
            self.extend(symbol)

    # Append one hashable symbol and invalidate cached occurrence counts.
    # Construction takes expected amortized O(1) per symbol, excluding count rebuilds.
    def extend(self, symbol):
        hash(symbol)
        transitions = self._next
        link = self._link
        length = self._length
        p = self._last
        cur = len(transitions)
        transitions.append({})
        length.append(length[p] + 1)
        link.append(0)
        self._seeds.append(1)
        self._counts = None

        while p != -1 and symbol not in transitions[p]:
            transitions[p][symbol] = cur
            p = link[p]
        if p != -1:
            q = transitions[p][symbol]
            if length[p] + 1 == length[q]:
                link[cur] = q
            else:
                clone = len(transitions)
                transitions.append(transitions[q].copy())
                length.append(length[p] + 1)
                link.append(link[q])
                self._seeds.append(0)
                while p != -1 and transitions[p].get(symbol) == q:
                    transitions[p][symbol] = clone
                    p = link[p]
                link[q] = link[cur] = clone

        self._last = cur
        self._distinct += length[cur] - length[link[cur]]

    # Return the number of distinct nonempty substrings of the current text in O(1).
    def count_distinct_substrings(self):
        return self._distinct

    # Follow a pattern iterable from the root. Return its state or -1 if absent.
    def _walk(self, pattern):
        state = 0
        for symbol in pattern:
            state = self._next[state].get(symbol, -1)
            if state == -1:
                break
        return state

    # Return whether the text contains the pattern, including empty, in expected O(m).
    def contains(self, pattern):
        return self._walk(pattern) != -1

    # After edits, sum fresh prefix counts up the suffix-link tree in O(n).
    # Clones have no prefix of their own. Process children before their parent.
    def _rebuild_counts(self):
        link = self._link
        counts = self._seeds[:]
        children = [0] * len(link)
        for v in range(1, len(link)):
            children[link[v]] += 1
        leaves = [v for v in range(1, len(link)) if children[v] == 0]
        for v in leaves:
            parent = link[v]
            counts[parent] += counts[v]
            children[parent] -= 1
            if parent and children[parent] == 0:
                leaves.append(parent)
        self._counts = counts

    # Count overlapping occurrences of a pattern of length m. Empty matches n + 1 times.
    # Expected O(m), plus O(n) once after edits for the first nonempty match.
    def occurrences(self, pattern):
        state = self._walk(pattern)
        if state == -1:
            return 0
        if state == 0:
            return self._length[self._last] + 1
        if self._counts is None:
            self._rebuild_counts()
        return self._counts[state]

    # Pass a sliceable sequence of length m. Return its earliest longest slice
    # also present in the text, or an empty slice, in expected O(m) time.
    def longest_common_substring(self, other):
        transitions = self._next
        state = matched = best = end = 0
        for i, symbol in enumerate(other):
            while state and symbol not in transitions[state]:
                state = self._link[state]
                matched = self._length[state]
            if symbol in transitions[state]:
                state = transitions[state][symbol]
                matched += 1
                if matched > best:
                    best = matched
                    end = i + 1
        return other[end - best : end]
