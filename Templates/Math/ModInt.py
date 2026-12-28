"""Use Mint = ModInt(p), then Mint(x) for residue arithmetic with a fixed modulus."""

from functools import lru_cache


# Return a cached residue class for an integer modulus >= 2. Division requires a unit.
def ModInt(mod=998244353):
    if not isinstance(mod, int) or mod < 2:
        raise ValueError("Expected an integer modulus >= 2")
    return _residue_class(mod)


# Keep one class per modulus regardless of positional or keyword call syntax.
@lru_cache(maxsize=None)
def _residue_class(mod):
    class Residue:
        __slots__ = ("_value",)
        MOD = mod

        # Normalize an integer or copy another residue for this modulus.
        def __init__(self, value=0):
            if isinstance(value, Residue):
                self._value = value._value
            elif isinstance(value, int):
                self._value = value % mod
            else:
                raise TypeError("Expected an integer or a residue with the same modulus")

        # Reject mixed-modulus arithmetic instead of dropping the modulus silently.
        @staticmethod
        def _coerce(other):
            if isinstance(other, Residue):
                return other._value
            if isinstance(other, int):
                return other
            raise TypeError("Incompatible residue operand")

        # Return the normalized integer.
        def __int__(self):
            return self._value

        # Test whether the residue is nonzero.
        def __bool__(self):
            return bool(self._value)

        # Format the representative for printing and collections.
        def __repr__(self):
            return str(self._value)

        # Compare residues of the same class or reduce an integer before comparing.
        def __eq__(self, other):
            if isinstance(other, int):
                return self._value == other % mod
            return isinstance(other, Residue) and self._value == other._value

        # Return the additive inverse.
        def __neg__(self):
            return Residue(-self._value)

        # Return the sum, including when an integer is on the left.
        def __add__(self, other):
            return Residue(self._value + self._coerce(other))

        __radd__ = __add__

        # Subtract a compatible operand.
        def __sub__(self, other):
            return Residue(self._value - self._coerce(other))

        # Subtract this residue from an integer.
        def __rsub__(self, other):
            return Residue(self._coerce(other) - self._value)

        # Return the modular product.
        def __mul__(self, other):
            return Residue(self._value * self._coerce(other))

        __rmul__ = __mul__

        # Invert a unit, raising ValueError when no inverse exists.
        def inv(self):
            return Residue(pow(self._value, -1, mod))

        # Divide by an invertible integer or residue.
        def __truediv__(self, other):
            return Residue(self._value * pow(self._coerce(other), -1, mod))

        # Divide an integer by this residue, which must be a unit.
        def __rtruediv__(self, other):
            return self.inv() * other

        # Use an integer exponent. A negative exponent requires a unit.
        def __pow__(self, exponent):
            return Residue(pow(self._value, exponent, mod))

    return Residue
