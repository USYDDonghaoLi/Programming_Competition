"""Polynomial rolling hash. Equal hashes can collide. Compare lengths as well."""


class Hash:
    # Precompute powers and prefix hashes for a string or integer sequence in O(n).
    def __init__(self, arr) -> None:
        self.arr = [ord(c) if isinstance(c, str) else c for c in arr]
        self.mul = 131
        self.mod = 10**9 + 7
        self.n = len(self.arr)
        self.mulpw = [1]
        self.HASH = [0]
        for c in self.arr:
            self.mulpw.append(self.mulpw[-1] * self.mul % self.mod)
            self.HASH.append((self.HASH[-1] * self.mul + c) % self.mod)

    # Return the hash of the zero-based slice [l, r) in O(1).
    def GetHash(self, l, r):
        return (self.HASH[r] - self.HASH[l] * self.mulpw[r - l]) % self.mod

    # Check that every complete size-sz block in [start, end] matches arr[:sz], in O(1).
    # A trailing incomplete block is ignored. Require 0 < sz <= n.
    def CheckEqual(self, start, end, sz):
        if not 0 < sz <= self.n:
            raise ValueError("Block size must be between 1 and n")
        stop = start + (end + 1 - start) // sz * sz
        if stop <= start:
            return True
        return self.Check(0, sz, start, start + sz) and self.Check(
            start, stop - sz, start + sz, stop
        )

    # Compare the lengths and hashes of [ls, le) and [rs, re) in O(1).
    def Check(self, ls, le, rs, re):
        return le - ls == re - rs and self.GetHash(ls, le) == self.GetHash(rs, re)

    # Return a whole-sequence hash compatible with GetHash in O(n) time and O(1) space.
    @staticmethod
    def calc(arr):
        result = 0
        for c in arr:
            result = (result * 131 + (ord(c) if isinstance(c, str) else c)) % 1_000_000_007
        return result
