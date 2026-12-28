"""Static wavelet matrix over compressed values, with optional point weights.

All ranges are zero-based and half-open. With d distinct keys, construction
takes O(n log(d+1)) expected time. Range queries take O(log(d+1)) time.
"""

from bisect import bisect_left
from itertools import accumulate


class BitVector:
    # Reference: https://tiramister.net/blog/posts/bitvector/
    TABLE = bytes(bin(i).count("1") for i in range(256))
    __slots__ = ("N", "cnum", "bit", "chunk", "built", "blocks")

    # Create N >= 0 zero bits. Set positions, then call build() before rank or select.
    def __init__(self, N):
        if N < 0:
            raise ValueError("Bit length must be nonnegative")
        self.N = N
        self.cnum = (N + 255) >> 8
        self.bit = bytearray(self.cnum << 5)
        self.chunk = [0] * (self.cnum + 1)
        self.blocks = bytearray(self.cnum << 5)
        self.built = False

    # Set bit 0 <= pos < N. Rebuild before the next prefix query.
    def set(self, pos):
        if not 0 <= pos < self.N:
            raise IndexError("Invalid bit position")
        self.bit[pos >> 3] |= 1 << (pos & 7)
        self.built = False

    # Read the bit at 0 <= pos < N in O(1).
    def access(self, pos):
        if not 0 <= pos < self.N:
            raise IndexError("Invalid bit position")
        return self.bit[pos >> 3] >> (pos & 7) & 1

    # Return the number of ones in an unsigned byte.
    def popcount(self, num):
        return self.TABLE[num]

    # Build prefix counts per 256-bit chunk and per byte within each chunk.
    def build(self):
        for i in range(self.cnum):
            count = 0
            for j in range(i << 5, (i + 1) << 5):
                self.blocks[j] = count
                count += self.TABLE[self.bit[j]]
            self.chunk[i + 1] = self.chunk[i] + count
        self.built = True

    # After build(), count ones in [0, pos) for 0 <= pos <= N in O(1).
    def rank(self, pos):
        if not self.built:
            raise ValueError("Call build() after setting bits")
        if not 0 <= pos <= self.N:
            raise IndexError("Invalid prefix length")
        i = pos >> 3
        if i == len(self.bit):
            return self.chunk[-1]
        rest = self.bit[i] & ((1 << (pos & 7)) - 1)
        return self.chunk[pos >> 8] + self.blocks[i] + self.TABLE[rest]

    # After build(), return the shortest prefix containing num ones, or -1 if impossible.
    def select(self, num):
        if not self.built:
            raise ValueError("Call build() after setting bits")
        if num == 0:
            return 0
        if not 1 <= num <= self.chunk[-1]:
            return -1
        chunk = bisect_left(self.chunk, num) - 1
        num -= self.chunk[chunk]
        i = chunk << 5
        while self.TABLE[self.bit[i]] < num:
            num -= self.TABLE[self.bit[i]]
            i += 1
        word = self.bit[i]
        for _ in range(num - 1):
            word &= word - 1
        return (i << 3) + (word & -word).bit_length()


class WaveletMatrix:
    # Reference: https://miti-7.hatenablog.com/entry/2018/04/28/152259
    __slots__ = ("nums", "idx", "A", "digit", "B", "offset", "weight", "S")

    # Pass comparable hashable keys and optionally one numeric weight per key.
    # Use weight=A for value sums. Equal keys retain their input order.
    # Only the original and final orders need complete prefix sums. Intermediate
    # rows in S cover the zero partition queried by rank differences.
    def __init__(self, A, weight=None):
        A = list(A)
        self.nums = sorted(set(A))
        self.idx = {a: i for i, a in enumerate(self.nums)}
        self.A = [self.idx[a] for a in A]
        self.digit = max(0, len(self.nums) - 1).bit_length()
        self.B = [None] * self.digit
        self.offset = [0] * self.digit
        self.weight = None if weight is None else list(weight)
        self.S = None
        if self.weight is None:
            # Stable partition of codes directly. No original-order lookup
            # and no unused final permutation when there are no weight sums.
            codes = self.A
            for k in range(self.digit - 1, -1, -1):
                bits = self.B[k] = BitVector(len(A))
                if not k:
                    for pos, x in enumerate(codes):
                        if x & 1:
                            bits.set(pos)
                    bits.build()
                    self.offset[k] = len(A) - bits.rank(len(A))
                    break
                zeros, ones = [], []
                for pos, x in enumerate(codes):
                    if x >> k & 1:
                        bits.set(pos)
                        ones.append(x)
                    else:
                        zeros.append(x)
                bits.build()
                self.offset[k] = len(zeros)
                zeros.extend(ones)
                codes = zeros
            return
        if len(self.weight) != len(A):
            raise ValueError("Expected one weight per key")
        self.S = [None] * (self.digit + 1)
        self.S[self.digit] = list(accumulate(self.weight, initial=0))

        order = range(len(A))
        for k in range(self.digit - 1, -1, -1):
            bits = self.B[k] = BitVector(len(A))
            zeros, ones = [], []
            for pos, i in enumerate(order):
                if self.A[i] >> k & 1:
                    bits.set(pos)
                    ones.append(i)
                else:
                    zeros.append(i)
            bits.build()
            self.offset[k] = len(zeros)
            zeros.extend(ones)
            order = zeros
            end = self.offset[k] if k else len(order)
            prefix = self.S[k] = [0] * (end + 1)
            total = 0
            for j in range(end):
                total = total + self.weight[order[j]]
                prefix[j + 1] = total

    # Return the original key at 0 <= i < len(A) in O(1).
    def access(self, i: int):
        return self.nums[self.A[i]]

    # Count keys equal to x at positions [l, r).
    def rank(self, l: int, r: int, x: int):
        x = self.idx.get(x)
        if x is None:
            return 0
        for k in range(self.digit - 1, -1, -1):
            bits = self.B[k]
            if x >> k & 1:
                l = bits.rank(l) + self.offset[k]
                r = bits.rank(r) + self.offset[k]
            else:
                l -= bits.rank(l)
                r -= bits.rank(r)
        return r - l

    # Return the nth smallest key in [l, r), with 0 <= n < r-l.
    def quantile(self, l: int, r: int, n: int):
        if not 0 <= n < r - l:
            raise IndexError("Invalid quantile rank")
        result = 0
        for k in range(self.digit - 1, -1, -1):
            rank_l = self.B[k].rank(l)
            rank_r = self.B[k].rank(r)
            zeros = (r - rank_r) - (l - rank_l)
            if zeros <= n:
                result |= 1 << k
                l = rank_l + self.offset[k]
                r = rank_r + self.offset[k]
                n -= zeros
            else:
                l -= rank_l
                r -= rank_r
        return self.nums[result]

    # Return the nth largest key in [l, r), with 0 <= n < r-l.
    def rquantile(self, l: int, r: int, n: int):
        return self.quantile(l, r, r - l - 1 - n)

    # Count keys in [lower, upper) at positions [l, r).
    def range_freq(self, l: int, r: int, lower: int, upper: int):
        if lower >= upper:
            return 0
        return self._range_freq_upper(l, r, upper) - self._range_freq_upper(l, r, lower)

    # Return the greatest key below upper in [l, r), or None if absent.
    def prev_value(self, l: int, r: int, upper: int):
        count = self._range_freq_upper(l, r, upper)
        return self.quantile(l, r, count - 1) if count else None

    # Return the smallest key at least lower in [l, r), or None if absent.
    def next_value(self, l: int, r: int, lower: int):
        count = self._range_freq_upper(l, r, lower)
        return self.quantile(l, r, count) if count < r - l else None

    # With weights, sum those at positions [l, r) whose keys are in [lower, upper).
    def range_sum(self, l: int, r: int, lower: int, upper: int):
        if self.S is None:
            raise ValueError("Supply weights when constructing the matrix")
        if lower >= upper:
            return 0
        return self._range_sum_upper(l, r, upper) - self._range_sum_upper(l, r, lower)

    # With weights, sum the first n entries of [l, r) in stable ascending key order.
    def range_least_sum(self, l: int, r: int, n: int):
        if self.S is None:
            raise ValueError("Supply weights when constructing the matrix")
        if not 0 <= n <= r - l:
            raise IndexError("Invalid number of keys")
        if not n:
            return 0
        total = 0
        for k in range(self.digit - 1, -1, -1):
            rank_l = self.B[k].rank(l)
            rank_r = self.B[k].rank(r)
            zeros = (r - rank_r) - (l - rank_l)
            if zeros <= n:
                total += self.S[k][r - rank_r] - self.S[k][l - rank_l]
                n -= zeros
                if not n:
                    return total
                l = rank_l + self.offset[k]
                r = rank_r + self.offset[k]
            else:
                l -= rank_l
                r -= rank_r
        return total + self.S[0][l + n] - self.S[0][l]

    # Count keys strictly below upper in [l, r).
    def _range_freq_upper(self, l: int, r: int, upper: int):
        return self._below(l, r, upper, False)

    # With weights, sum entries with keys strictly below upper in [l, r).
    def _range_sum_upper(self, l: int, r: int, upper: int):
        return self._below(l, r, upper, True)

    # Accumulate counts or weights in zero branches skipped on the way to upper.
    def _below(self, l, r, upper, weighted):
        upper = bisect_left(self.nums, upper)
        if l >= r or not upper:
            return 0
        if upper == len(self.nums):
            return self.S[-1][r] - self.S[-1][l] if weighted else r - l
        total = 0
        for k in range(self.digit - 1, -1, -1):
            rank_l = self.B[k].rank(l)
            rank_r = self.B[k].rank(r)
            if upper >> k & 1:
                if weighted:
                    total += self.S[k][r - rank_r] - self.S[k][l - rank_l]
                else:
                    total += (r - rank_r) - (l - rank_l)
                l = rank_l + self.offset[k]
                r = rank_r + self.offset[k]
            else:
                l -= rank_l
                r -= rank_r
        return total
