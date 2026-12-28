"""Aho-Corasick matching over a-z. Insert all patterns before the first search."""

from array import array
from collections import deque


class _ACRows:
    # Allocate one block per 1024 states. Each row has 26 unsigned node IDs.
    def __init__(self):
        self.blocks = []
        self.size = 0
        self.add_row()

    # Append a zero-initialized row without reallocating earlier blocks.
    def add_row(self):
        if not self.size & 1023:
            self.blocks.append(array("I", [0]) * (1024 * 26))
        self.size += 1

    # Return the number of states, excluding padding in the last block.
    def __len__(self):
        return self.size

    # Expose children[state][symbol] without permanently storing per-row views.
    def __getitem__(self, state):
        if state < 0:
            state += self.size
        if not 0 <= state < self.size:
            raise IndexError("Invalid automaton state")
        start = (state & 1023) * 26
        return memoryview(self.blocks[state >> 10])[start:start + 26]


class ACAutomaton:
    # Set an optional node budget including the root. With compact=True use
    # blocks of 1024 rows, with node IDs fitting unsigned array("I") entries.
    def __init__(self, max_nodes=None, *, compact=False):
        if max_nodes is not None and max_nodes < 1:
            raise ValueError("The root needs one node")
        self.max_nodes = max_nodes
        self.children = _ACRows() if compact else [[0] * 26]
        self._blocks = self.children.blocks if compact else None
        self.fail = [0]
        self.cnt = [0]
        self._depth = [0]
        self._weight = [0]
        self._integer_weights = True
        self.sorted_nodes = []
        self.root = 0
        self.node_count = 1
        self._built = False
        self._output = [0]
        self._ids = {}
        self._terminals = {}

    # Insert a nonempty lowercase pattern in O(length). Return its node for search().
    # IDs (default node index) label find_all_occurrences(). Every insertion
    # adds its signed weight, including repeated registrations of one ID.
    def insert_string(self, pattern: str, pattern_id: int = None, weight=1) -> int:
        if self._built:
            raise ValueError("Insert all patterns before building the automaton")
        if not pattern or any(not "a" <= ch <= "z" for ch in pattern):
            raise ValueError("Patterns must be nonempty and contain only a-z")
        node = 0
        growing = False
        blocks = self._blocks
        for i, ch in enumerate(pattern):
            c = ord(ch) - 97
            if blocks is None:
                row = self.children[node]
            else:
                row = blocks[node >> 10]
                c += (node & 1023) * 26
            child = row[c]
            if not child:
                if not growing:
                    end = self.node_count + len(pattern) - i - 1
                    if self.max_nodes is not None and end >= self.max_nodes:
                        raise ValueError("Node budget exceeded")
                    if blocks is not None and end.bit_length() > 8 * blocks[0].itemsize:
                        raise OverflowError("Compact node ID out of range")
                    if (end if pattern_id is None else pattern_id) in self._terminals:
                        raise ValueError("Different patterns must have different IDs")
                    growing = True
                child = self.node_count
                if blocks is None:
                    self.children.append([0] * 26)
                else:
                    self.children.add_row()
                row[c] = child
                self.fail.append(0)
                self.cnt.append(0)
                self._depth.append(i + 1)
                self._weight.append(0)
                self._output.append(0)
                self.node_count += 1
            node = child
        key = node if pattern_id is None else pattern_id
        if self._terminals.setdefault(key, node) != node:
            raise ValueError("Different patterns must have different IDs")
        if node not in self._ids:
            self._ids[node] = set()
        self._ids[node].add(key)
        self.cnt[node] += 1
        self._weight[node] += weight
        if not isinstance(weight, int):
            self._integer_weights = False
        return node

    # After insertion, complete transitions and terminal suffix links in O(26 * nodes).
    def build(self) -> None:
        if self._built:
            return
        blocks = self._blocks
        queue = deque(child for child in self.children[0] if child)
        while queue:
            node = queue.popleft()
            self.sorted_nodes.append(node)
            suffix = self.fail[node]
            self._output[node] = suffix if self.cnt[suffix] else self._output[suffix]
            self._weight[node] += self._weight[suffix]
            if blocks is None:
                row, fallback = self.children[node], self.children[suffix]
                start = base = 0
            else:
                row, fallback = blocks[node >> 10], blocks[suffix >> 10]
                start, base = (node & 1023) * 26, (suffix & 1023) * 26
            for c in range(26):
                child = row[start + c]
                if child:
                    self.fail[child] = fallback[base + c]
                    queue.append(child)
                else:
                    row[start + c] = fallback[base + c]
        self._built = True

    # Return the number of states including root 0, without finalizing insertion.
    def size(self):
        return self.node_count

    # Return the trie prefix length of a valid state in O(1).
    def length(self, state):
        if not 0 <= state < self.node_count:
            raise IndexError("Invalid automaton state")
        return self._depth[state]

    # Finish insertion first. Follow an a-z letter or a symbol in [0, 26) in O(1) after build.
    def next(self, state, symbol):
        self.build()
        if not 0 <= state < self.node_count:
            raise IndexError("Invalid automaton state")
        c = symbol if isinstance(symbol, int) else ord(symbol) - 97
        if not 0 <= c < 26:
            raise ValueError("Expected a lowercase symbol")
        if self._blocks is None:
            return self.children[state][c]
        return self._blocks[state >> 10][(state & 1023) * 26 + c]

    # Return the failure parent in O(1) after build. Root 0 links to itself.
    def link(self, state):
        self.build()
        if not 0 <= state < self.node_count:
            raise IndexError("Invalid automaton state")
        return self.fail[state]

    # Return BFS order including root 0 in O(states). Failure parents precede children.
    def bfs_order(self):
        self.build()
        return [0] + self.sorted_nodes

    # Materialize the failure tree as parent-to-children lists in O(states).
    def fail_tree(self):
        self.build()
        tree = [[] for _ in range(self.node_count)]
        for v in range(1, self.node_count):
            tree[self.fail[v]].append(v)
        return tree

    # Check for any ending pattern, including suffix matches with zero weight.
    def is_terminal(self, state):
        self.build()
        if not 0 <= state < self.node_count:
            raise IndexError("Invalid automaton state")
        return bool(self.cnt[state] or self._output[state])

    # Sum all weights ending at state, including suffix matches, in O(1) after build.
    def state_weight(self, state):
        self.build()
        if not 0 <= state < self.node_count:
            raise IndexError("Invalid automaton state")
        return self._weight[state]

    # Map a lowercase text character to its transition column in O(1).
    @staticmethod
    def _letter(ch):
        c = ord(ch) - 97
        if not 0 <= c < 26:
            raise ValueError("Text must contain only a-z")
        return c

    # Sum overlapping pattern weights across lowercase text in O(length) after build.
    def weighted_sum(self, text):
        if not self._integer_weights:
            # Preserve sum's floating-point accuracy and behavior for other numeric types.
            return sum(self._weight[state] for state in self._scan(text))
        self.build()
        children, blocks = self.children, self._blocks
        weights = self._weight
        letter = self._letter
        node = total = 0
        if blocks is None:
            for ch in text:
                node = children[node][letter(ch)]
                total += weights[node]
        else:
            for ch in text:
                node = blocks[node >> 10][(node & 1023) * 26 + letter(ch)]
                total += weights[node]
        return total

    match_weight = weighted_sum

    # Scan lowercase text and yield the reached node at each character in O(length).
    def _scan(self, text):
        self.build()
        children, blocks = self.children, self._blocks
        letter = self._letter
        node = 0
        if blocks is None:
            for ch in text:
                node = children[node][letter(ch)]
                yield node
        else:
            for ch in text:
                node = blocks[node >> 10][(node & 1023) * 26 + letter(ch)]
                yield node

    # Return counts indexed by trie node, including overlapping matches, in O(text + nodes).
    def search(self, text: str) -> list:
        self.build()
        children, blocks = self.children, self._blocks
        letter = self._letter
        counts = [0] * self.node_count
        node = 0
        if blocks is None:
            for ch in text:
                node = children[node][letter(ch)]
                counts[node] += 1
        else:
            for ch in text:
                node = blocks[node >> 10][(node & 1023) * 26 + letter(ch)]
                counts[node] += 1
        fail = self.fail
        for node in reversed(self.sorted_nodes):
            counts[fail[node]] += counts[node]
        return counts

    # Stream (pattern_id, zero-based inclusive end) in O(text + hits).
    # No hit list is kept. The iterator can be stopped at any position.
    def iter_occurrences(self, text):
        for pos, node in enumerate(self._scan(text)):
            if not self.cnt[node]:
                node = self._output[node]
            while node:
                for key in self._ids[node]:
                    yield key, pos
                node = self._output[node]

    # Return matched IDs mapped to zero-based inclusive end positions, O(text + hits) after build.
    def find_all_occurrences(self, text: str) -> dict:
        occurrences = {}
        for key, pos in self.iter_occurrences(text):
            if key not in occurrences:
                occurrences[key] = []
            occurrences[key].append(pos)
        return occurrences


class ACOccurrenceCounter:
    # Optional for alternating appends and counts of known nonempty a-z patterns.
    # Pass patterns in ID order from zero. Duplicate strings have separate IDs.
    # Build in O(total length + 26*S) for S states. No text is stored.
    def __init__(self, patterns, *, compact=False):
        ac = self._ac = ACAutomaton(compact=compact)
        self._nodes = [ac.insert_string(p, i, 0) for i, p in enumerate(patterns)]
        ac.build()
        n = ac.size()
        size = self._size = [1] * n
        for v in reversed(ac.sorted_nodes):
            size[ac.fail[v]] += size[v]
        # Assign contiguous failure subtrees in parent-first order. Reserve
        # each parent's own entry and then place its child intervals after it.
        start = self._start = [0] * n
        cursor = [1] * n
        for v in ac.sorted_nodes:
            p = ac.fail[v]
            start[v] = cursor[p]
            cursor[v] = start[v] + 1
            cursor[p] += size[v]
        self.reset()

    # Forget the scanned text in O(S), retaining the pattern dictionary.
    def reset(self):
        self._state = 0
        self._tree = [0] * (self._ac.size() + 1)

    # Append one lowercase letter. One Fenwick update counts this text prefix.
    def extend(self, ch):
        self._state = self._ac.next(self._state, ch)
        i = self._start[self._state] + 1
        tree = self._tree
        while i < len(tree):
            tree[i] += 1
            i += i & -i

    # Count overlapping matches for a valid zero-based pattern ID in O(log S).
    def occurrences(self, pattern_id):
        if not 0 <= pattern_id < len(self._nodes):
            raise IndexError("Unknown pattern ID")
        v = self._nodes[pattern_id]
        l = self._start[v]
        r = l + self._size[v]
        tree = self._tree
        result = 0
        while r:
            result += tree[r]
            r &= r - 1
        while l:
            result -= tree[l]
            l &= l - 1
        return result
