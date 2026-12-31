"""Reusable zero-based integer counters with O(1) logical resets."""


class EpochArray:
    # Allocate n zero counters. A stamp per slot trades memory for cheap clears.
    def __init__(self, n):
        if n < 0:
            raise ValueError("Negative size")
        self._data = [0] * n
        self._version = [0] * n
        self._epoch = 1

    # Return the fixed counter capacity.
    def __len__(self):
        return len(self._data)

    # Read one counter, returning zero for a slot from a previous round.
    def __getitem__(self, i):
        if not 0 <= i < len(self._data):
            raise IndexError("Invalid counter index")
        return self._data[i] if self._version[i] == self._epoch else 0

    # Set a counter. Negative values and zero are valid data.
    def __setitem__(self, i, value):
        if not 0 <= i < len(self._data):
            raise IndexError("Invalid counter index")
        self._data[i] = value
        self._version[i] = self._epoch

    # Apply a delta and return the new value.
    def add(self, i, delta=1):
        if not 0 <= i < len(self._data):
            raise IndexError("Invalid counter index")
        if self._version[i] == self._epoch:
            delta += self._data[i]
        self._version[i] = self._epoch
        self._data[i] = delta
        return delta

    # Reuse the arrays. Python integers do not wrap.
    def clear(self):
        self._epoch += 1
