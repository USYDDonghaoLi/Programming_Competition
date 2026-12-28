"""Set MOD to a small prime before querying. Cached tables occupy O(MOD) space."""

from functools import lru_cache
from math import factorial as _factorial

MOD = 131


# Return the exact factorial of a nonnegative integer, independent of MOD.
def factorial(n):
    return _factorial(n)


# Given a small prime, cache factorials and inverse factorials for digits in O(p).
@lru_cache(maxsize=1)
def _tables(p):
    if p < 2:
        raise ValueError("MOD must be prime")
    fac = [1] * p
    rev = [1] * p
    for i in range(1, p):
        fac[i] = fac[i - 1] * i % p
    rev[-1] = pow(fac[-1], -1, p)
    for i in range(p - 1, 0, -1):
        rev[i - 1] = rev[i] * i % p
    return fac, rev


# For 0 <= n < MOD, return the modular inverse of n! in O(1) after setup.
def inv(n):
    if not 0 <= n < MOD:
        raise ValueError("Expected a digit below MOD")
    return _tables(MOD)[1][n]


# Return C(n, m) modulo MOD. Single-digit arguments take O(1) after setup.
def binom(n, m):
    return lucas(n, m)


# For n >= 0, return C(n, m) modulo a small prime in O(1 + log_MOD(n)) after setup.
def lucas(n, m):
    if not 0 <= m <= n:
        return 0
    fac, rev = _tables(MOD)
    result = 1
    while m:
        n, a = divmod(n, MOD)
        m, b = divmod(m, MOD)
        if b > a:
            return 0
        result = result * fac[a] * rev[b] * rev[a - b] % MOD
    return result
