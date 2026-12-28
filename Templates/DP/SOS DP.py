"""Subset and superset transforms for arrays indexed by all b-bit masks."""

from sys import maxsize


# Pass a nonempty list of length 2**b. Apply the chosen zeta or inverse transform in place.
# Each stage combines masks differing only in the current bit, using O(1) extra space.
def _sos_transform(data, inverse, superset, mod):
    n = len(data)
    width = 1
    sign = -1 if inverse else 1
    while width < n:
        step = 2 * width
        # Subsets propagate from the low half to the high half, supersets in reverse.
        offset = width if superset else -width
        for start in range(0 if superset else width, n, step):
            for i in range(start, start + width):
                data[i] += sign * data[i + offset]
        width = step
    if mod is not None:
        for i in range(n):
            data[i] %= mod


# Given 2**b numbers, return sums over all submasks of each mask, including itself.
# Use superset=True for supermasks and inverse=True to undo the corresponding sums.
# Optional mod must be positive. O(b * 2**b) additions and O(2**b) space.
def sos_dp(values, *, inverse=False, superset=False, mod=None):
    data = list(values)
    n = len(data)
    if n == 0 or n & (n - 1):
        raise ValueError("The number of masks must be a positive power of two")
    if mod is not None and mod <= 0:
        raise ValueError("Expected a positive modulus")
    _sos_transform(data, inverse, superset, mod)
    return data


# Apply the in-place XOR Walsh-Hadamard transform to 2**b integer entries.
# Inversion requires an exact integer preimage or an odd positive modulus.
# O(n log n) additions and O(1) extra space, with normalization once per transform.
def fwht(data, inverse=False, mod=None):
    n = len(data)
    if not n or n & (n - 1):
        raise ValueError("Expected a positive power-of-two length")
    if mod is not None and (mod < 1 or mod % 2 == 0):
        raise ValueError("XOR transforms require an odd positive modulus")
    width = 1
    while width < n:
        for start in range(0, n, 2 * width):
            for i in range(start, start + width):
                x, y = data[i], data[i + width]
                data[i], data[i + width] = x + y, x - y
        width <<= 1
    if mod is not None:
        if inverse:
            # Reduce before scaling so ordinary contest moduli keep word-sized products.
            scale = pow(n, -1, mod)
            for i, x in enumerate(data):
                data[i] = (x % mod) * scale % mod
        else:
            for i, x in enumerate(data):
                data[i] = x % mod
    elif inverse:
        for i, x in enumerate(data):
            data[i], rem = divmod(x, n)
            if rem:
                raise ValueError("No integral inverse transform")


# Multiply transformed entries in place. Bound the following inverse sums by
# n times the largest product. Modular inputs have already been normalized.
def _multiply_transformed(left, right, mod):
    n = len(left)
    if mod is not None and (mod - 1) ** 2 > maxsize // n:
        if max(left) * max(right) > maxsize // n:
            for i in range(n):
                left[i] = left[i] * right[i] % mod
            return
    for i in range(n):
        left[i] *= right[i]


# Return sums of a[i]*b[j] grouped by i XOR j. Inputs have equal power-of-two
# length. Set mod to an odd positive integer for modular convolution.
def xor_convolution(a, b, mod=None):
    if len(a) != len(b):
        raise ValueError("Expected equal lengths")
    left = list(a)
    fwht(left, mod=mod)
    if a is b:
        right = left
    else:
        right = list(b)
        fwht(right, mod=mod)
    _multiply_transformed(left, right, mod)
    fwht(left, inverse=True, mod=mod)
    return left


# For equal arrays of length 2**b return sums of a[i]*b[j] grouped by i|j or i&j, or use XOR.
# XOR requires odd mod or exact mode. O(b * 2**b) time and O(2**b) space.
def bitwise_convolution(a, b, op="or", mod=None):
    if op == "xor":
        return xor_convolution(a, b, mod)
    if len(a) != len(b) or op not in ("or", "and"):
        raise ValueError("Expected equal lengths and an OR, AND or XOR operation")
    superset = op == "and"
    left = sos_dp(a, superset=superset, mod=mod)
    right = left if a is b else sos_dp(b, superset=superset, mod=mod)
    _multiply_transformed(left, right, mod)
    _sos_transform(left, True, superset, mod)
    return left


# Pack the forward ranks of a mask and its complement in one fixed-width block.
# Their population counts add up to bits. The inverse still requires a full row.
def _packed_subset_convolution(a, b, mod, rank):
    n = len(a)
    width = rank[-1] + 2
    half = n // 2
    slots = max(1, half * width)

    # Store the ranks 0..popcount(mask) contiguously for each mask.
    def start(mask):
        if mask <= (n - 1) // 2:
            return mask * width
        return (n - mask) * width - rank[mask] - 1

    # Build a single packed table and transform all ranks in the same pass.
    def ranked(values):
        data = [0] * slots
        for mask, value in enumerate(values):
            data[start(mask) + rank[mask]] = value if mod is None else value % mod
        w = 1
        while w < n:
            for first in range(0, n, 2 * w):
                for i in range(first, first + w):
                    src, dest = start(i), start(i + w)
                    for j in range(rank[i] + 1):
                        data[dest + j] += data[src + j]
            w *= 2
        if mod is not None:
            for i in range(slots):
                data[i] %= mod
        return data

    left = ranked(a)
    right = left if a is b else ranked(b)
    result = [0] * n
    block = width
    if mod is not None and mod > 1:
        block = max(1, (maxsize - (mod - 1)) // (mod - 1) ** 2)
    square = a is b and mod is not None
    for degree in range(width - 1):
        row = [0] * n
        for mask in range(n):
            r = rank[mask]
            if r > degree or 2 * r < degree:
                continue
            pos = start(mask)
            value = 0
            # In a square the off-diagonal products come in equal pairs.
            stop = (degree + 1) // 2 if square else r + 1
            for j in range(degree - r, stop):
                if mod is not None and j and j % block == 0:
                    value %= mod
                value += left[pos + j] * right[pos + degree - j]
            if square:
                value = 2 * (value % mod)
                if not degree & 1:
                    mid = left[pos + degree // 2]
                    value += mid * mid
            row[mask] = value if mod is None else value % mod
        _sos_transform(row, True, False, mod)
        for mask in range(n):
            if rank[mask] == degree:
                result[mask] = row[mask]
    return result


# For equal arrays of length 2**b return sum(a[t] * b[s ^ t] for t a submask of s).
# Only disjoint pairs contribute. Optional mod can be any positive integer.
# Ranked transforms take O(b**2 * 2**b) time and O(b * 2**b) space.
# low_memory=True uses n + b*n/2 entries per distinct input instead of (b+1)*n.
def subset_convolution(a, b, mod=None, *, low_memory=False):
    n = len(a)
    if n != len(b) or n == 0 or n & (n - 1):
        raise ValueError("Expected equal power-of-two lengths")
    if mod is not None and mod <= 0:
        raise ValueError("Expected a positive modulus")
    levels = n.bit_length()
    rank = bytearray(n)
    for mask in range(1, n):
        rank[mask] = rank[mask >> 1] + (mask & 1)
    if low_memory:
        return _packed_subset_convolution(a, b, mod, rank)

    # Split a mask array by population count and compute subset sums in each layer.
    def ranked(values):
        layers = [[0] * n for _ in range(levels)]
        for mask, value in enumerate(values):
            layers[rank[mask]][mask] = value
        for layer in layers:
            _sos_transform(layer, False, False, mod)
        return layers

    left = ranked(a)
    right = left if a is b else ranked(b)
    result = [0] * n
    # Keep each modular dot product bounded before the inverse subset transform.
    block = levels
    reduce_row = False
    if mod is not None and mod > 1:
        product = (mod - 1) ** 2
        block = max(1, (maxsize - (mod - 1)) // product)
        reduce_row = product * levels > maxsize // n
    square = a is b and mod is not None
    for degree in range(levels):
        row = [0] * n
        stop = (degree + 1) // 2 if square else degree + 1
        for k in range(stop):
            x, y = left[k], right[degree - k]
            for mask in range(n):
                row[mask] += x[mask] * y[mask]
            if reduce_row and (k + 1 == stop or (k + 1) % block == 0):
                for mask in range(n):
                    row[mask] %= mod
        if square:
            # Double once per mask. The middle rank contributes only once.
            if degree & 1:
                for mask in range(n):
                    row[mask] = 2 * row[mask] % mod
            else:
                middle = left[degree // 2]
                for mask in range(n):
                    x = middle[mask]
                    row[mask] = (2 * row[mask] + x * x) % mod
        _sos_transform(row, True, False, mod)
        # The union has full combined size exactly when the two masks are disjoint.
        for mask in range(n):
            if rank[mask] == degree:
                result[mask] = row[mask]
    return result
