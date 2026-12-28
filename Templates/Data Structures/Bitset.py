"""Bitset uses 63-bit words for random access. IntBitset favors bulk operations."""

from sys import implementation as _runtime, maxsize as _maxsize
from typing import Optional


# Count set bits of a nonnegative word, also on Python 3.9.
def popcount(n: int) -> int:
    return n.bit_count() if hasattr(int, "bit_count") else bin(n).count("1")


# Count a 63-bit word by summing independent bit fields, then bytes.
# Every intermediate fits a positive signed machine integer on 64-bit PyPy.
def _word_count(x: int) -> int:
    x -= (x >> 1) & 0x5555555555555555
    x = (x & 0x3333333333333333) + ((x >> 2) & 0x3333333333333333)
    x = (x + (x >> 4)) & 0x0F0F0F0F0F0F0F0F
    x += x >> 8
    x += x >> 16
    x += x >> 32
    return x & 127


if _runtime.name != "pypy" or _maxsize < 0x7FFFFFFFFFFFFFFF:
    _word_count = getattr(int, "bit_count", popcount)


class Bitset:
    BITS_PER_WORD = 63
    # A literal keeps this a machine integer even when 1 << 63 would promote.
    _MASK = 0x7FFFFFFFFFFFFFFF

    # Create n >= 0 zero bits. Index 0 denotes the least significant bit.
    def __init__(self, n: int):
        if n < 0:
            raise ValueError("Size must be nonnegative")
        self.n = n
        self.m = (n + self.BITS_PER_WORD - 1) // self.BITS_PER_WORD
        self.data = [0] * self.m

    # Return the logical bit length, including zero bits.
    def __len__(self) -> int:
        return self.n

    # Read the logical bit length as a property.
    @property
    def size(self) -> int:
        return self.n

    # Return n binary digits, most significant first.
    def __str__(self) -> str:
        return "".join(f"{word:063b}" for word in reversed(self.data))[-self.n :]

    # Return a summary of the logical size and population count.
    def __repr__(self) -> str:
        return f"Bitset({self.n}, {self.count()} ones)"

    # Validate a zero-based position and return its (word, offset) pair.
    def _location(self, index):
        if not 0 <= index < self.n:
            raise IndexError(f"Bitset index out of range: {index}")
        return divmod(index, self.BITS_PER_WORD)

    # Read the bit at 0 <= index < n as an integer.
    def __getitem__(self, index: int) -> int:
        word, bit = self._location(index)
        return (self.data[word] >> bit) & 1

    # Assign 0 or 1 at 0 <= index < n.
    def __setitem__(self, index: int, value: int) -> None:
        word, bit = self._location(index)
        if value:
            self.data[word] |= 1 << bit
        else:
            self.data[word] &= ~(1 << bit)

    # Toggle the bit at 0 <= index < n.
    def flip(self, index: int) -> None:
        word, bit = self._location(index)
        self.data[word] ^= 1 << bit

    # Return the total number of set bits.
    def count(self) -> int:
        total = 0
        for word in self.data:
            total += _word_count(word)
        return total

    # Return True in a Boolean context if any bit is set.
    def __bool__(self) -> bool:
        return any(self.data)

    # Return whether at least one bit is set.
    def any(self) -> bool:
        return any(self.data)

    # Return whether every logical bit is set, including True for the empty bitset.
    def all(self) -> bool:
        if not self.m:
            return True
        last_width = self.n - (self.m - 1) * self.BITS_PER_WORD
        return self.data[-1] == self._MASK >> (self.BITS_PER_WORD - last_width) and all(
            self.data[i] == self._MASK for i in range(self.m - 1)
        )

    # Clear all bits without changing length.
    def reset(self) -> None:
        self.data = [0] * self.m

    # Clear unused high bits after any operation that can write padding.
    def _trim(self):
        tail = self.n % self.BITS_PER_WORD
        if tail:
            self.data[-1] &= (1 << tail) - 1

    # Set all n logical bits to 1.
    def set_all(self) -> None:
        self.data = [self._MASK] * self.m
        self._trim()

    # Resize to a nonnegative length. Keep low bits and zero-fill new positions.
    def resize(self, new_size: int) -> None:
        if new_size < 0:
            raise ValueError("Size must be nonnegative")
        new_m = (new_size + self.BITS_PER_WORD - 1) // self.BITS_PER_WORD
        if new_m > self.m:
            self.data.extend([0] * (new_m - self.m))
        elif new_m < self.m:
            del self.data[new_m:]
        self.n, self.m = new_size, new_m
        self._trim()

    # Return the lowest set index, or None if all bits are zero.
    def find_first(self) -> Optional[int]:
        for i, word in enumerate(self.data):
            if word:
                return i * self.BITS_PER_WORD + (word & -word).bit_length() - 1
        return None

    # Return the highest set index, or None if all bits are zero.
    def find_last(self) -> Optional[int]:
        for i in range(self.m - 1, -1, -1):
            if self.data[i]:
                return i * self.BITS_PER_WORD + self.data[i].bit_length() - 1
        return None

    # Return the intersection truncated to the shorter bitset's length.
    def __and__(self, other: "Bitset") -> "Bitset":
        result = Bitset(min(self.n, other.n))
        for i in range(result.m):
            result.data[i] = self.data[i] & other.data[i]
        return result

    # Intersect in place, retaining the original length and zeroing unmatched bits.
    def __iand__(self, other: "Bitset") -> "Bitset":
        for i in range(min(self.m, other.m)):
            self.data[i] &= other.data[i]
        for i in range(other.m, self.m):
            self.data[i] = 0
        return self

    # Return the union with zero extension to the longer length.
    def __or__(self, other: "Bitset") -> "Bitset":
        result = self._copy()
        result |= other
        return result

    # Union in place and extend to the other bitset's length if larger.
    def __ior__(self, other: "Bitset") -> "Bitset":
        if other.n > self.n:
            self.resize(other.n)
        for i in range(other.m):
            self.data[i] |= other.data[i]
        return self

    # Return the symmetric difference with zero extension to the longer length.
    def __xor__(self, other: "Bitset") -> "Bitset":
        result = self._copy()
        result ^= other
        return result

    # XOR in place and extend to the other bitset's length if larger.
    def __ixor__(self, other: "Bitset") -> "Bitset":
        if other.n > self.n:
            self.resize(other.n)
        for i in range(other.m):
            self.data[i] ^= other.data[i]
        return self

    # Return the complement within the current width.
    def __invert__(self) -> "Bitset":
        result = Bitset(self.n)
        for i in range(self.m):
            result.data[i] = self._MASK ^ self.data[i]
        result._trim()
        return result

    # Count shared set bits without materializing a second bitset.
    def and_count(self, other: "Bitset") -> int:
        a, b = self.data, other.data
        total = 0
        for i in range(min(self.m, other.m)):
            total += _word_count(a[i] & b[i])
        return total

    # Count set bits in either bitset, using zeros beyond the shorter end.
    def or_count(self, other: "Bitset") -> int:
        a, b = self.data, other.data
        if len(a) > len(b):
            a, b = b, a
        total = 0
        for i in range(len(a)):
            total += _word_count(a[i] | b[i])
        for i in range(len(a), len(b)):
            total += _word_count(b[i])
        return total

    # Count differing positions, using zeros beyond the shorter end.
    def xor_count(self, other: "Bitset") -> int:
        a, b = self.data, other.data
        if len(a) > len(b):
            a, b = b, a
        total = 0
        for i in range(len(a)):
            total += _word_count(a[i] ^ b[i])
        for i in range(len(a), len(b)):
            total += _word_count(b[i])
        return total

    # Return an independent copy for nonmutating operations.
    def _copy(self):
        result = Bitset(0)
        result.n, result.m, result.data = self.n, self.m, self.data.copy()
        return result

    # Shift right by shift >= 0, returning a zero-filled result of the same length.
    def __rshift__(self, shift: int) -> "Bitset":
        result = self._copy()
        result >>= shift
        return result

    # Shift right in place by shift >= 0, discarding bits below index 0.
    def __irshift__(self, shift: int) -> "Bitset":
        if shift < 0:
            raise ValueError("Negative shift count")
        if shift >= self.n:
            self.reset()
            return self
        words, bits = divmod(shift, self.BITS_PER_WORD)
        carry = self.BITS_PER_WORD - bits
        mask = (1 << bits) - 1
        data = self.data
        for i in range(self.m - words):
            src = i + words
            value = data[src] >> bits
            if bits and src + 1 < self.m:
                value |= (data[src + 1] & mask) << carry
            data[i] = value
        for i in range(self.m - words, self.m):
            data[i] = 0
        return self

    # Shift left by shift >= 0, returning a result truncated to the current length.
    def __lshift__(self, shift: int) -> "Bitset":
        result = self._copy()
        result <<= shift
        return result

    # Shift left in place by shift >= 0, discarding bits at indices n and above.
    def __ilshift__(self, shift: int) -> "Bitset":
        if shift < 0:
            raise ValueError("Negative shift count")
        if shift >= self.n:
            self.reset()
            return self
        words, bits = divmod(shift, self.BITS_PER_WORD)
        carry = self.BITS_PER_WORD - bits
        mask = self._MASK >> bits
        data = self.data
        for i in range(self.m - 1, words - 1, -1):
            src = i - words
            value = (data[src] & mask) << bits
            if bits and src:
                value |= data[src - 1] >> carry
            data[i] = value
        for i in range(words):
            data[i] = 0
        self._trim()
        return self


    # Apply b |= b >> shift in place with O(1) extra words.
    def shift_or_right(self, shift):
        if shift < 0:
            raise ValueError("Negative shift count")
        if not shift or shift >= self.n:
            return self
        words, bits = divmod(shift, self.BITS_PER_WORD)
        mask, carry = (1 << bits) - 1, self.BITS_PER_WORD - bits
        data = self.data
        for i in range(self.m - words):
            src = i + words
            value = data[src] >> bits
            if bits and src + 1 < self.m:
                value |= (data[src + 1] & mask) << carry
            data[i] |= value
        return self

    # Combine with the original left shift, visiting high words first.
    def _combine_left(self, shift, intersect):
        if shift < 0:
            raise ValueError("Negative shift count")
        data = self.data
        if not shift:
            return self
        if shift >= self.n:
            if intersect:
                for i in range(self.m):
                    data[i] = 0
            return self
        words, bits = divmod(shift, self.BITS_PER_WORD)
        mask, carry = self._MASK >> bits, self.BITS_PER_WORD - bits
        for i in range(self.m - 1, words - 1, -1):
            src = i - words
            value = (data[src] & mask) << bits
            if bits and src:
                value |= data[src - 1] >> carry
            data[i] = data[i] & value if intersect else data[i] | value
        if intersect:
            for i in range(words):
                data[i] = 0
        else:
            self._trim()
        return self

    # Apply b |= b << shift in place, e.g. for subset-sum DP.
    def shift_or(self, shift):
        return self._combine_left(shift, False)

    # Apply b &= b << shift in place with O(1) extra words.
    def shift_and(self, shift):
        return self._combine_left(shift, True)


class IntBitset:
    """Dense bits stored in one integer. Prefer Bitset for frequent point edits."""

    __slots__ = ("n", "_mask", "_bits")

    # Create n bits from the low n bits of a nonnegative integer. Bit 0 is the LSB.
    def __init__(self, n, value=0):
        if n < 0 or value < 0:
            raise ValueError("Size and value must be nonnegative")
        self.n = n
        self._mask = (1 << n) - 1
        self._bits = value & self._mask

    # Export the nonnegative packed value.
    def __int__(self):
        return self._bits

    # Return the logical bit width, including leading zeros.
    def __len__(self):
        return self.n

    # Read the logical width as a property.
    @property
    def size(self):
        return self.n

    # Return exactly n binary digits, most significant first.
    def __str__(self):
        return format(self._bits, f"0{self.n}b") if self.n else ""

    # Check a bit position before a point operation.
    def _check(self, i):
        if not 0 <= i < self.n:
            raise IndexError("Bit index out of range")

    # Return the bit at a valid zero-based position.
    def __getitem__(self, i):
        self._check(i)
        return (self._bits >> i) & 1

    # Set or clear a single bit. Point operations may copy the packed integer.
    def __setitem__(self, i, value):
        self._check(i)
        if value:
            self._bits |= 1 << i
        else:
            self._bits &= ~(1 << i)

    # Toggle the bit at a valid position.
    def flip(self, i):
        self._check(i)
        self._bits ^= 1 << i

    # Return the number of ones.
    def count(self):
        return popcount(self._bits)

    # Check for any set bit, including in a boolean context.
    def any(self):
        return bool(self._bits)

    __bool__ = any

    # Return true when all n bits are set, including at width zero.
    def all(self):
        return self._bits == self._mask

    # Clear every bit and retain the current width.
    def reset(self):
        self._bits = 0

    # Set all n bits without changing the width.
    def set_all(self):
        self._bits = self._mask

    # Keep low bits on shrink and extend with zeros on growth.
    def resize(self, n):
        if n < 0:
            raise ValueError("Size must be nonnegative")
        self.n = n
        self._mask = (1 << n) - 1
        self._bits &= self._mask

    # Find the least significant set bit, or None for zero.
    def find_first(self):
        x = self._bits
        return (x & -x).bit_length() - 1 if x else None

    # Find the most significant set bit, or None for zero.
    def find_last(self):
        return self._bits.bit_length() - 1 if self._bits else None

    # Count the common set bits of two IntBitsets.
    def and_count(self, other):
        return popcount(self._bits & other._bits)

    # Count the bits set in either IntBitset.
    def or_count(self, other):
        return popcount(self._bits | other._bits)

    # Count differing bits with zero extension.
    def xor_count(self, other):
        return popcount(self._bits ^ other._bits)

    # Return the intersection truncated to the shorter width.
    def __and__(self, other):
        return IntBitset(min(self.n, other.n), self._bits & other._bits)

    # Intersect in place while retaining this width.
    def __iand__(self, other):
        self._bits &= other._bits
        return self

    # Return the union at the longer width.
    def __or__(self, other):
        return IntBitset(max(self.n, other.n), self._bits | other._bits)

    # Union in place, growing when needed.
    def __ior__(self, other):
        if self.n < other.n:
            self.n, self._mask = other.n, other._mask
        self._bits |= other._bits
        return self

    # Return differing bits at the longer width.
    def __xor__(self, other):
        return IntBitset(max(self.n, other.n), self._bits ^ other._bits)

    # XOR in place, growing when needed.
    def __ixor__(self, other):
        if self.n < other.n:
            self.n, self._mask = other.n, other._mask
        self._bits ^= other._bits
        return self

    # Complement only the logical bits.
    def __invert__(self):
        return IntBitset(self.n, self._mask ^ self._bits)

    # Return a left shift, truncating at the current width.
    def __lshift__(self, shift):
        return IntBitset(self.n, 0 if shift >= self.n else self._bits << shift)

    # Shift left in place by a nonnegative amount.
    def __ilshift__(self, shift):
        self._bits = 0 if shift >= self.n else (self._bits << shift) & self._mask
        return self

    # Return a zero-filled right shift at the current width.
    def __rshift__(self, shift):
        return IntBitset(self.n, 0 if shift >= self.n else self._bits >> shift)

    # Shift right in place by a nonnegative amount.
    def __irshift__(self, shift):
        self._bits = 0 if shift >= self.n else self._bits >> shift
        return self

    # Apply bits |= bits << shift in place. Start subset sums with IntBitset(limit+1, 1).
    def shift_or(self, shift):
        if shift < 0:
            raise ValueError("Negative shift count")
        if 0 < shift < self.n:
            self._bits = (self._bits | (self._bits << shift)) & self._mask
        return self
