"""Sorted multiset in blocks, with a Fenwick index over block lengths.

For B blocks of up to 2*load items, ordinary edits cost O(log n + load).
Splitting/removing blocks and the next rank-index rebuild can cost O(B) extra.
Repacking after enough deletions to halve average occupancy takes O(n).
"""

from bisect import bisect_left, bisect_right


class SortedList:
    # Sort comparable values into blocks of positive target size in O(n log n).
    def __init__(self, iterable=(), _load=200):
        if _load <= 0:
            raise ValueError("Block size must be positive")
        values = sorted(iterable)
        self._len = len(values)
        self._load = _load
        self._lists = [values[i : i + _load] for i in range(0, self._len, _load)]
        self._list_lens = [len(block) for block in self._lists]
        self._mins = [block[0] for block in self._lists]
        self._fen_tree = []
        self._rebuild = True

    # Rebuild the size index in O(B) after a block is created or removed.
    def _fen_build(self):
        tree = self._fen_tree = self._list_lens.copy()
        for i in range(len(tree)):
            parent = i | (i + 1)
            if parent < len(tree):
                tree[parent] += tree[i]
        self._rebuild = False

    # Apply a size delta at a zero-based block index when the index is current.
    def _fen_update(self, index, value):
        if not self._rebuild:
            tree = self._fen_tree
            while index < len(tree):
                tree[index] += value
                index |= index + 1

    # Count entries before block end, where 0 <= end <= B.
    def _fen_query(self, end):
        if self._rebuild:
            self._fen_build()
        total = 0
        while end:
            total += self._fen_tree[end - 1]
            end &= end - 1
        return total

    # Map a zero-based rank to (block, offset), raising IndexError if invalid.
    def _fen_findkth(self, k):
        if not 0 <= k < self._len:
            raise IndexError("SortedList index out of range")
        sizes = self._list_lens
        if k < sizes[0]:
            return 0, k
        if k >= self._len - sizes[-1]:
            return len(sizes) - 1, k + sizes[-1] - self._len
        if self._rebuild:
            self._fen_build()
        tree = self._fen_tree
        idx = -1
        for bit in range(len(tree).bit_length() - 1, -1, -1):
            nxt = idx + (1 << bit)
            if nxt < len(tree) and k >= tree[nxt]:
                idx = nxt
                k -= tree[nxt]
        return idx + 1, k

    # Remove an entry. Merge sparse neighbors only up to 1.5*load, well
    # below the split threshold. Repack a fragmented index after many deletions.
    def _delete(self, pos, idx):
        self._len -= 1
        self._fen_update(pos, -1)
        block = self._lists[pos]
        del block[idx]
        if block:
            self._list_lens[pos] -= 1
            self._mins[pos] = block[0]
            if 3 * len(block) < self._load and len(self._lists) > 1:
                neighbor = pos - 1
                if pos == 0 or (pos + 1 < len(self._lists)
                                and self._list_lens[pos+1] < self._list_lens[pos-1]):
                    neighbor = pos + 1
                if 2 * (len(block) + self._list_lens[neighbor]) <= 3 * self._load:
                    i = min(pos, neighbor)
                    self._lists[i].extend(self._lists.pop(i+1))
                    self._list_lens[i] += self._list_lens.pop(i+1)
                    del self._mins[i+1]
                    self._rebuild = True
        else:
            del self._lists[pos]
            del self._list_lens[pos]
            del self._mins[pos]
            self._rebuild = True
        if (len(self._lists) - 1) * self._load > 2 * self._len:
            values = list(self)
            load = self._load
            self._lists = [values[i:i+load] for i in range(0, self._len, load)]
            self._mins = [b[0] for b in self._lists]
            self._list_lens = [len(b) for b in self._lists]
            self._rebuild = True

    # Locate the first insertion position for a comparable value as (block, offset).
    def _loc_left(self, value):
        if not self._lists:
            return 0, 0
        pos = bisect_left(self._mins, value)
        if pos and (pos == len(self._lists) or not self._lists[pos - 1][-1] < value):
            pos -= 1
        return pos, bisect_left(self._lists[pos], value)

    # Locate the insertion position after all equal values as (block, offset).
    def _loc_right(self, value):
        if not self._lists:
            return 0, 0
        pos = max(0, bisect_right(self._mins, value) - 1)
        return pos, bisect_right(self._lists[pos], value)

    # Insert a comparable value after existing copies, splitting an oversized block.
    def add(self, value):
        if not self._lists:
            self._lists.append([value])
            self._mins.append(value)
            self._list_lens.append(1)
            self._len = 1
            self._rebuild = True
            return
        pos, idx = self._loc_right(value)
        self._len += 1
        self._fen_update(pos, 1)
        block = self._lists[pos]
        block.insert(idx, value)
        self._list_lens[pos] += 1
        self._mins[pos] = block[0]
        load = self._load
        if len(block) > 2 * load:
            self._lists.insert(pos + 1, block[load:])
            self._list_lens.insert(pos + 1, len(block) - load)
            self._mins.insert(pos + 1, block[load])
            self._list_lens[pos] = load
            del block[load:]
            self._rebuild = True

    # Remove one copy of value if present.
    def discard(self, value):
        pos, idx = self._loc_right(value)
        if idx and self._lists[pos][idx - 1] == value:
            self._delete(pos, idx - 1)

    # Remove one copy of value or raise ValueError if absent.
    def remove(self, value):
        length = self._len
        self.discard(value)
        if length == self._len:
            raise ValueError(f"{value!r} not in list")

    # Remove and return the entry at a valid Python index, defaulting to the largest.
    def pop(self, index=-1):
        pos, idx = self._fen_findkth(self._len + index if index < 0 else index)
        value = self._lists[pos][idx]
        self._delete(pos, idx)
        return value

    # Count entries strictly less than value. Return a zero-based insertion rank.
    def bisect_left(self, value):
        pos, idx = self._loc_left(value)
        return self._fen_query(pos) + idx

    # Count entries less than or equal to value. Return a zero-based insertion rank.
    def bisect_right(self, value):
        pos, idx = self._loc_right(value)
        return self._fen_query(pos) + idx

    # Return the multiplicity of a comparable value.
    def count(self, value):
        return self.bisect_right(value) - self.bisect_left(value)

    # Return the first zero-based rank of an existing value or raise ValueError.
    def index(self, value):
        pos, idx = self._loc_left(value)
        if not self._len or idx == len(self._lists[pos]) or self._lists[pos][idx] != value:
            raise ValueError(f"{value!r} not in list")
        return self._fen_query(pos) + idx

    # Return the number of entries including duplicates in O(1).
    def __len__(self):
        return self._len

    # Read the entry at an integer index, counting from the end for negative indices.
    def __getitem__(self, index):
        pos, idx = self._fen_findkth(self._len + index if index < 0 else index)
        return self._lists[pos][idx]

    # Remove the entry at a valid positive, zero or negative Python index.
    def __delitem__(self, index):
        pos, idx = self._fen_findkth(self._len + index if index < 0 else index)
        self._delete(pos, idx)

    # Check whether value occurs at least once in O(log n).
    def __contains__(self, value):
        pos, idx = self._loc_left(value)
        return bool(self._len and idx < len(self._lists[pos]) and self._lists[pos][idx] == value)

    # Iterate over all entries in ascending order without modifying the collection.
    def __iter__(self):
        return (value for block in self._lists for value in block)

    # Iterate over all entries in descending order without modifying the collection.
    def __reversed__(self):
        return (value for block in reversed(self._lists) for value in reversed(block))

    # Return the sorted contents as a constructor-style string in O(n).
    def __repr__(self):
        return f"SortedList({list(self)!r})"
