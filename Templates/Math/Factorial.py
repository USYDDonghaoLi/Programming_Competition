"""Binomial coefficients modulo primes and small composite moduli."""

from math import gcd, isqrt


class Factorial:
    # Start with tables through n < prime mod. Reuse one instance across cases.
    def __init__(self, n: int = 0, mod: int = 1_000_000_007):
        if not 0 <= n < mod or mod < 2:
            raise ValueError("Expected 0 <= n < a prime modulus")
        self.n = 0
        self.mod = mod
        self.factorial = [1]
        self.inv_factorial = [1]
        self.inv = [0]
        self.ensure(n)

    # Grow all three tables geometrically, never beyond mod-1. Call this before
    # indexing the lists directly. Each expansion costs O(new slots + log mod).
    def ensure(self, n: int) -> None:
        mod, old = self.mod, self.n
        if not 0 <= n < mod:
            raise ValueError("Expected an index in [0, mod)")
        if n <= old:
            return
        end = min(mod - 1, max(n, 2 * old))
        fact, rev, inv = self.factorial, self.inv_factorial, self.inv
        zeros = [0] * (end - old)
        fact.extend(zeros)
        rev.extend(zeros)
        inv.extend(zeros)
        for i in range(old + 1, end + 1):
            fact[i] = fact[i - 1] * i % mod
        rev[end] = pow(fact[end], -1, mod)
        for i in range(end, old, -1):
            rev[i - 1] = rev[i] * i % mod
            inv[i] = rev[i] * fact[i - 1] % mod
        self.n = end

    # Return C(n,m) for n < mod, growing on demand. Invalid m gives zero.
    def combination(self, n: int, m: int) -> int:
        if not 0 <= m <= n:
            return 0
        if n > self.n:
            self.ensure(n)
        return self.factorial[n] * self.inv_factorial[m] % self.mod * self.inv_factorial[n-m] % self.mod

    # Return n!/(n-m)! for n < mod, growing on demand. Invalid m gives zero.
    def permutation(self, n: int, m: int) -> int:
        if not 0 <= m <= n:
            return 0
        if n > self.n:
            self.ensure(n)
        return self.factorial[n] * self.inv_factorial[n-m] % self.mod

    # Return Catalan(n) with automatic growth. Require 0 <= 2*n < mod.
    def catalan(self, n: int) -> int:
        if not 0 <= 2*n < self.mod:
            raise ValueError("Expected 0 <= 2*n < mod")
        return (self.combination(2*n, n) - self.combination(2*n, n-1)) % self.mod


class Lucas:
    # Use a small prime p. Allocate digit factorial tables in O(p) time and space.
    def __init__(self, p: int):
        if p < 2:
            raise ValueError("Expected a prime modulus")
        self.p = p
        self.factorial = [1] * p
        self.inv_factorial = [1] * p
        for i in range(1, p):
            self.factorial[i] = self.factorial[i - 1] * i % p
        self.inv_factorial[-1] = pow(self.factorial[-1], -1, p)
        for i in range(p - 1, 0, -1):
            self.inv_factorial[i - 1] = self.inv_factorial[i] * i % p

    # For 0 <= n < p return C(n, m) modulo p in O(1), or 0 when m is invalid.
    def combination_small(self, n: int, m: int) -> int:
        if not 0 <= m <= n:
            return 0
        return self.factorial[n] * self.inv_factorial[m] * self.inv_factorial[n - m] % self.p

    # Return C(n, m) modulo p for nonnegative n in O(1 + log_p(n)) digit operations.
    def lucas(self, n: int, m: int) -> int:
        if not 0 <= m <= n:
            return 0
        result = 1
        while m and result:
            n, a = divmod(n, self.p)
            m, b = divmod(m, self.p)
            result = result * self.combination_small(a, b) % self.p
        return result


class ChineseRemainderTheorem:
    # Given signed integers, return (x, y, g) with a*x + b*y = g = gcd(a, b).
    @staticmethod
    def extended_gcd(a: int, b: int) -> tuple:
        x, y, u, v = 1, 0, 0, 1
        while b:
            q, r = divmod(a, b)
            a, b = b, r
            x, u = u, x - q * u
            y, v = v, y - q * v
        return (x, y, a) if a >= 0 else (-x, -y, -a)

    # Return the nonnegative least common multiple of two integers, including zero.
    @staticmethod
    def lcm(a: int, b: int) -> int:
        return abs(a // gcd(a, b) * b) if a and b else 0

    # For pairwise coprime moduli, return the least nonnegative simultaneous residue.
    @staticmethod
    def crt(moduli, residues) -> int:
        x, period = ChineseRemainderTheorem.excrt(moduli, residues)
        if period < 0:
            raise ValueError("Inconsistent congruences")
        return x

    # Solve x = r (mod m) for equal-length sequences. Return (x, period) or (-1, -1).
    @staticmethod
    def excrt(A, B) -> tuple:
        return ChineseRemainderTheorem.excrt_with_weight([1] * len(A), A, B)

    # Solve w*x = r (mod m) for equal-length sequences. Return (x, period) or (-1, -1).
    # Each merge takes O(log m) arithmetic operations, with growing integer sizes.
    @staticmethod
    def excrt_with_weight(W, A, B) -> tuple:
        weights, moduli, residues = W, A, B
        if not len(weights) == len(moduli) == len(residues):
            raise ValueError("Mismatched equation counts")
        x, period = 0, 1
        for w, m, r in zip(weights, moduli, residues):
            if m <= 0:
                raise ValueError("Moduli must be positive")
            coeff = w * period % m
            rhs = (r - w * x) % m
            g = gcd(coeff, m)
            if rhs % g:
                return -1, -1
            step = m // g
            if step > 1:
                k = (rhs // g) * pow(coeff // g, -1, step) % step
                x += period * k
                period *= step
        return x, period

    # Solve non-coprime congruences as in excrt, using (None, None) for no solution.
    @staticmethod
    def crt_non_coprime(moduli, residues) -> tuple:
        x, period = ChineseRemainderTheorem.excrt(moduli, residues)
        return (None, None) if period < 0 else (x, period)


class Prime:
    # For n >= 0 mark composite 6k +/- 1 candidates below n in packed bits.
    def prime_sieve(self, n):
        flag = n % 6 == 2
        sieve = bytearray((n // 3 + flag >> 3) + 1)
        for i in range(1, isqrt(n) // 3 + 1):
            if not (sieve[i >> 3] >> (i & 7)) & 1:
                k = (3 * i + 1) | 1
                for j in range(k * k // 3, n // 3 + flag, 2 * k):
                    sieve[j >> 3] |= 1 << (j & 7)
                for j in range(k * (k - 2 * (i & 1) + 4) // 3, n // 3 + flag, 2 * k):
                    sieve[j >> 3] |= 1 << (j & 7)
        return sieve

    # Return sorted primes through the inclusive bound n in O(n log log n).
    def prime_list(self, n):
        res = []
        if n > 1:
            res.append(2)
        if n > 2:
            res.append(3)
        if n > 4:
            sieve = self.prime_sieve(n + 1)
            res.extend(
                3 * i + 1 | 1
                for i in range(1, (n + 1) // 3 + (n % 6 == 1))
                if not (sieve[i >> 3] >> (i & 7)) & 1
            )
        return res

    # Supply a nonnegative upper bound to build a reusable list of small primes.
    def __init__(self, n) -> None:
        self.primes = self.prime_list(n)

    # Supply a positive small modulus covered through its square root. Return [prime, exponent] pairs.
    def dissolve(self, num):
        if num <= 0:
            raise ValueError("Expected a positive integer")
        lst = []
        idx = -1
        for prime in self.primes:
            if prime > num:
                break

            if num % prime == 0:
                lst.append([prime, 0])
                idx += 1

            while num % prime == 0:
                lst[idx][1] += 1
                num //= prime

        if num != 1:
            lst.append([num, 1])

        return lst


_LucasPrimes = Prime


class Ex_Lucas:
    # For a small positive modulus p, prepare its prime powers. Each power needs a
    # prefix table of that size on first use. Use Factorial for large primes and small n.
    def __init__(self, p) -> None:
        if p < 1:
            raise ValueError("Expected a positive modulus")
        self.p = p
        self.CRT = ChineseRemainderTheorem()
        self.PRIME = _LucasPrimes(isqrt(p))
        self.dissolved = self.PRIME.dissolve(p)
        self.piset = [prime for prime, _ in self.dissolved]
        self.m = [prime**exp for prime, exp in self.dissolved]
        self.num = len(self.m)
        self._prefix = {}

    # For n >= 0 and pk a power of prime pi, return n! stripped of pi factors modulo pk.
    # Cache products in O(pk) once, then use O(1 + log_pi(n)) operations per query.
    def multi(self, n, pi, pk):
        if n < 0 or pi < 2 or pk < 2:
            raise ValueError("Expected n >= 0 and a prime power")
        if pk not in self._prefix:
            prefix = [1] * (pk + 1)
            for i in range(1, pk + 1):
                prefix[i] = prefix[i - 1] * i % pk if i % pi else prefix[i - 1]
            self._prefix[pk] = prefix
        prefix = self._prefix[pk]
        result = 1
        while n:
            blocks, tail = divmod(n, pk)
            # The product of all units squares to one by pairing inverse elements.
            if blocks & 1:
                result = result * prefix[-1] % pk
            result = result * prefix[tail] % pk
            n //= pi
        return result

    # For num >= 0 and prime p return the exponent of p in num! by repeated division.
    def count(self, num, p):
        if num < 0 or p < 2:
            raise ValueError("Expected num >= 0 and prime p")
        total = 0
        while num:
            num //= p
            total += num
        return total

    # Given gcd(num, p) == 1, return the modular inverse in [0, p).
    def inv(self, num, p):
        return pow(num, -1, p)

    # Given a prime pi and its power pk, return C(n, m) modulo pk for n >= 0.
    def exlucas(self, n, m, pi, pk):
        if not 0 <= m <= n:
            return 0
        k = self.count(n, pi) - self.count(m, pi) - self.count(n - m, pi)
        scale = pow(pi, k, pk)
        if not scale:
            return 0
        top = self.multi(n, pi, pk)
        bottom = self.multi(m, pi, pk) * self.multi(n - m, pi, pk) % pk
        return top * self.inv(bottom, pk) * scale % pk

    # Return C(n, m) modulo the configured modulus by merging prime-power residues.
    def comb(self, n, m):
        self.r = [self.exlucas(n, m, pi, pk) for pi, pk in zip(self.piset, self.m)]
        return self.CRT.crt(self.m, self.r)
