"""One-based arithmetic functions. Index zero is unused and set to zero."""


from math import isqrt


# Return the primes through n without building mu. Keep only odd sieve entries.
# Pass this list to both transforms for repeated calls on arrays of length <= n+1.
def divisor_primes(n):
    if n < 0:
        raise ValueError("Expected a nonnegative bound")
    if n < 2:
        return []
    size = (n + 1) // 2
    composite = bytearray(size)
    for p in range(3, isqrt(n) + 1, 2):
        if not composite[p // 2]:
            start = p * p // 2
            composite[start::p] = b"\x01" * ((size - 1 - start) // p + 1)
    primes = [2]
    for i in range(1, size):
        if not composite[i]:
            primes.append(2 * i + 1)
    return primes


# For n >= 0 return mu[0..n] in O(n) time and space.
def sieve_mobius(n: int) -> list:
    return sieve_mobius_and_primes(n)[0]


# Return (mu, primes up to n) for n >= 0 with a linear sieve.
def sieve_mobius_and_primes(n: int) -> tuple:
    if n < 0:
        raise ValueError("Expected a nonnegative bound")
    mu = [0] * (n + 1)
    composite = bytearray(n + 1)
    primes = []
    if n:
        mu[1] = 1
    for i in range(2, n + 1):
        if not composite[i]:
            primes.append(i)
            mu[i] = -1
        for p in primes:
            j = i * p
            if j > n:
                break
            composite[j] = 1
            if i % p == 0:
                break
            mu[j] = -mu[i]
    return mu, primes


# Count pairs 1 <= i <= j <= n with gcd(i, j) == 1 in O(n), including (1, 1).
def count_coprime_pairs(n: int) -> int:
    return sum(compute_euler_totient(n))


# Invert g[i] = sum(f[d] for d dividing i) for a 1-based array in O(n log log n).
# Optional primes must be sorted and include every prime through n exactly once.
def invert_with_mobius(g: list, *, primes=None) -> list:
    if not g:
        return []
    n = len(g) - 1
    f = list(g)
    f[0] = 0
    if primes is None:
        primes = divisor_primes(n)
    for p in primes:
        if p > n:
            break
        # Descending order keeps the smaller divisor unchanged during this pass.
        for i in range(n // p, 0, -1):
            f[i * p] -= f[i]
    return f


# Return divisor sums of a 1-based array f in O(n log log n) time and O(n) space.
# Optional primes must be sorted and include every prime through n exactly once.
def mobius_transform(f: list, *, primes=None) -> list:
    if not f:
        return []
    n = len(f) - 1
    g = list(f)
    g[0] = 0
    if primes is None:
        primes = divisor_primes(n)
    for p in primes:
        if p > n:
            break
        for i in range(1, n // p + 1):
            g[i * p] += g[i]
    return g


# Return Euler's totients through a nonnegative bound n in O(n) time and space.
def compute_euler_totient(n: int) -> list:
    if n < 0:
        raise ValueError("Expected a nonnegative bound")
    phi = [0] * (n + 1)
    if n:
        phi[1] = 1
    primes = []
    for i in range(2, n + 1):
        if phi[i] == 0:
            primes.append(i)
            phi[i] = i - 1
        for p in primes:
            j = i * p
            if j > n:
                break
            if i % p == 0:
                phi[j] = phi[i] * p
                break
            phi[j] = phi[i] * (p - 1)
    return phi
