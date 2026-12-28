"""Merge congruences in input order. Moduli must be positive integers."""

from math import gcd


class ExtendedCRT:
    # Given signed integers, return (x, y, g) with a*x + b*y = g = gcd(a, b).
    @staticmethod
    def exgcd(a: int, b: int) -> tuple:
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
        x, period = ExtendedCRT.excrt(moduli, residues)
        if period < 0:
            raise ValueError("Inconsistent congruences")
        return x

    # Solve x = r (mod m) for equal-length sequences. Return (x, period) or (-1, -1).
    @staticmethod
    def excrt(moduli, residues) -> tuple:
        return ExtendedCRT.excrt_weighted([1] * len(moduli), moduli, residues)

    # Solve w*x = r (mod m) for equal-length sequences. Return (x, period) or (-1, -1).
    # Each merge takes O(log m) arithmetic operations, with growing integer sizes.
    @staticmethod
    def excrt_weighted(weights, moduli, residues) -> tuple:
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


CRT = ExtendedCRT
