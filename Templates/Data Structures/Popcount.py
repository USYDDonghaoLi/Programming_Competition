"""Bit utilities for nonnegative Python integers of arbitrary width."""


# Count set bits of n >= 0 in O(bit length), using the native method on Python 3.10+.
def popcount(n: int) -> int:
    return n.bit_count() if hasattr(int, "bit_count") else bin(n).count("1")


# Count set bits of n >= 0 with a fallback for Python 3.9.
def popcount_builtin(n: int) -> int:
    return popcount(n)


# List all nonzero submasks of mask >= 0 in descending order, O(2**popcount(mask)) entries.
def enumerate_subsets(mask: int) -> list:
    if mask < 0:
        raise ValueError("Mask must be nonnegative")
    subsets = []
    sub = mask
    while sub:
        subsets.append(sub)
        sub = (sub - 1) & mask
    return subsets


# List all submasks of mask >= 0 in descending order, ending with zero.
def enumerate_subsets_including_empty(mask: int) -> list:
    subsets = enumerate_subsets(mask)
    subsets.append(0)
    return subsets


# Return whether integer n is a positive power of two.
def is_power_of_two(n: int) -> bool:
    return n > 0 and (n & (n - 1)) == 0


# Return the low set bit's zero-based position for n > 0, or 0 for n == 0.
def count_trailing_zeros(n: int) -> int:
    return (n & -n).bit_length() - 1 if n else 0


# For n > 0, return the largest power of two at most n.
def highest_power_of_two(n: int) -> int:
    if n <= 0:
        raise ValueError("Expected a positive integer")
    return 1 << (n.bit_length() - 1)
