"""Cipolla's algorithm over a prime field."""

from random import randrange
from typing import Optional, Tuple


class GaussianInteger:
    # Represent a + b*i modulo a prime mod with i*i = i_squared. Supply both for arithmetic.
    def __init__(self, a: int = 0, b: int = 0, mod: int = None, i_squared: int = None):
        self.real = a % mod if mod else a
        self.imag = b % mod if mod else b
        self.mod = mod
        self.i_squared = i_squared

    # Multiply by a scalar or an element of the same quadratic extension.
    def __mul__(self, other):
        if self.mod is None or self.i_squared is None:
            raise ValueError("Set mod and i_squared before multiplication")
        if isinstance(other, GaussianInteger):
            if (self.mod, self.i_squared) != (other.mod, other.i_squared):
                raise ValueError("Incompatible fields")
            real = self.real * other.real + self.i_squared * self.imag * other.imag
            imag = self.imag * other.real + self.real * other.imag
        else:
            real, imag = self.real * other, self.imag * other
        return GaussianInteger(real, imag, self.mod, self.i_squared)

    # Compare coefficients and field parameters for equality.
    def __eq__(self, other):
        return (
            isinstance(other, GaussianInteger)
            and self.real == other.real
            and self.imag == other.imag
            and self.mod == other.mod
            and self.i_squared == other.i_squared
        )

    # Display both coefficients in a + b*i form.
    def __repr__(self):
        return f"({self.real} + {self.imag}i)"


# Raise an integer or field element to a nonnegative exponent modulo mod in O(log(exponent+1)).
def power_mod(base, exponent: int, mod: int):
    if exponent < 0:
        raise ValueError("Expected a nonnegative exponent")
    if not isinstance(base, GaussianInteger):
        return pow(base, exponent, mod)
    if base.mod != mod:
        raise ValueError("Mismatched modulus")
    result = GaussianInteger(1, 0, mod, base.i_squared)
    while exponent:
        if exponent & 1:
            result = result * base
        exponent >>= 1
        if exponent:
            base = base * base
    return result


# For odd prime p return 0 for zero, 1 for a nonzero square, or p-1 otherwise.
def legendre_symbol(a: int, p: int) -> int:
    return pow(a, (p - 1) // 2, p)


# Given a prime p, return both sorted roots of x*x = a mod p or None if absent.
# Repeated roots appear twice. Expected O(log p) field operations.
def cipolla(a: int, p: int) -> Optional[Tuple[int, int]]:
    if p < 2 or (p > 2 and p % 2 == 0):
        raise ValueError("Expected a prime modulus")
    a %= p
    if a == 0 or p == 2:
        return a, a
    if legendre_symbol(a, p) != 1:
        return None
    if p % 4 == 3:
        x = pow(a, (p + 1) // 4, p)
    else:
        while True:
            r = randrange(p)
            square = (r * r - a) % p
            if legendre_symbol(square, p) == p - 1:
                break
        element = GaussianInteger(r, 1, p, square)
        x = power_mod(element, (p + 1) // 2, p).real
    return min(x, p - x), max(x, p - x)
