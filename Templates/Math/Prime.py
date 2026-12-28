"""Elementary prime sieve for small-integer contest queries."""

from math import isqrt


class Prime:
    # Given a nonnegative bound, mark composite 6k +/- 1 candidates below n in packed bits.
    def _prime_sieve(self, n: int) -> bytearray:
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

    # Return primes through the inclusive limit n in O(n log log n) time.
    def prime_list(self, n: int) -> list:
        result = []
        if n > 1:
            result.append(2)
        if n > 2:
            result.append(3)
        if n > 4:
            sieve = self._prime_sieve(n + 1)
            result.extend(
                3 * i + 1 | 1
                for i in range(1, (n + 1) // 3 + (n % 6 == 1))
                if not (sieve[i >> 3] >> (i & 7)) & 1
            )
        return result

    # Use a sieve bound n >= isqrt(largest query) for small-integer queries.
    def __init__(self, n: int) -> None:
        self.limit = n
        self.primes = self.prime_list(n)

    # For positive num within the sieve coverage, return [prime, exponent] pairs.
    def factorize(self, num: int) -> list:
        if num < 1 or isqrt(num) > self.limit and num > 1:
            raise ValueError("Expected a positive input within the sieve bound squared")
        factors = []
        for prime in self.primes:
            if prime * prime > num:
                break
            if num % prime == 0:
                count = 0
                while num % prime == 0:
                    count += 1
                    num //= prime
                factors.append([prime, count])

        if num != 1:
            factors.append([num, 1])

        return factors

    # Return the divisors of a covered positive num, optionally sorted.
    def get_all_factors(self, num: int, sort: bool = False) -> list:
        if num == 1:
            return [1]

        factors = [1]
        for prime, exponent in self.factorize(num):
            multiplier = prime
            prev_len = len(factors)
            for _ in range(exponent):
                for i in range(prev_len):
                    factors.append(factors[i] * multiplier)
                multiplier *= prime

        if sort:
            factors.sort()

        return factors

    # For prime num with num-1 covered by the sieve, return the smallest primitive root.
    def primitive_root(self, num: int) -> int:
        if num < 2:
            raise ValueError("Expected a prime modulus")
        factors = self.factorize(num - 1)

        g = 1
        while g < num:
            is_root = True
            for prime, _ in factors:
                if pow(g, (num - 1) // prime, num) == 1:
                    is_root = False
                    break
            if is_root:
                return g
            g += 1
        raise ValueError("Expected a prime modulus")
