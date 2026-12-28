"""Sliding window aggregation with a FIFO queue and a noncommutative monoid."""


class SWAG:
    __slots__ = ("op", "identity", "_in", "_out", "_tail")

    # Supply an associative pure operation and its identity. Keep elements immutable.
    def __init__(self, op, identity):
        self.op, self.identity = op, identity
        self._in, self._out = [], []
        self._tail = identity

    # Return the number of items in O(1).
    def __len__(self):
        return len(self._in) + len(self._out)

    # Append one value to the back in amortized O(1).
    def push(self, x):
        self._tail = self.op(self._tail, x)
        self._in.append(x)

    # Transfer each element once. Suffixes must preserve the original order.
    def _prepare(self):
        if self._out:
            return
        if not self._in:
            raise IndexError("Empty queue")
        suffix = self.identity
        while self._in:
            x = self._in.pop()
            suffix = self.op(x, suffix)
            self._out.append((x, suffix))
        self._tail = self.identity

    # Peek at the oldest item in O(1) without forcing a transfer.
    def front(self):
        if self._out:
            return self._out[-1][0]
        if self._in:
            return self._in[0]
        raise IndexError("Empty queue")

    # Remove and return the oldest item of a nonempty queue in amortized O(1).
    def pop(self):
        self._prepare()
        return self._out.pop()[0]

    # Fold all elements from front to back in O(1), or return the identity if empty.
    def prod(self):
        return self.op(self._out[-1][1], self._tail) if self._out else self._tail
