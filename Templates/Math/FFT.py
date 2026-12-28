"""Modular polynomial convolution by NTT."""

from typing import List
from sys import implementation as _python, maxsize as _maxsize


class NTT:
    MOD = 998244353  # 2^23 * 119 + 1

    # Choose a prime modulus admitting the desired power-of-two transform length.
    # Set cache_roots=True to retain the radix-4 rotations across calls.
    def __init__(self, mod: int = 998244353, *, direct_cutoff=None, reuse=False, cache_roots=False):
        if direct_cutoff is not None and direct_cutoff < 0:
            raise ValueError("The direct product cutoff must be nonnegative")
        self.direct_cutoff = direct_cutoff
        self._reuse = reuse
        self._work = [[], []]
        if mod < 2 or (mod > 2 and mod % 2 == 0):
            raise ValueError("Expected a prime modulus")
        self.MOD = self.mod = mod
        if mod == 2:
            self.g = 1
        elif mod == 998244353:
            self.g = 3  # primitive root
        elif mod == 469762049:
            self.g = 3
        elif mod == 167772161:
            self.g = 3
        elif mod == 754974721:
            self.g = 11
        else:
            # Find primitive root for arbitrary prime
            self.g = self._find_primitive_root()
        rank = ((mod - 1) & -(mod - 1)).bit_length() - 1
        root = pow(self.g, (mod - 1) >> rank, mod)
        inverse = pow(root, -1, mod)
        roots, inverse_roots = [], []
        for _ in range(rank - 1):
            roots.append(root)
            inverse_roots.append(inverse)
            root = root * root % mod
            inverse = inverse * inverse % mod
        self.sum_e, self.sum_ie = [], []
        forward = backward = 1
        for root, inverse in zip(reversed(roots), reversed(inverse_roots)):
            self.sum_e.append(root * forward % mod)
            self.sum_ie.append(inverse * backward % mod)
            forward = forward * inverse % mod
            backward = backward * root % mod
        self._init_radix4(cache_roots)

    # For a prime modulus, return a generator for the NTT.
    def _find_primitive_root(self) -> int:
        divs = []
        x = self.MOD - 1
        d = 2
        while d * d <= x:
            if x % d == 0:
                divs.append(d)
                while x % d == 0:
                    x //= d
            d += 1
        if x > 1:
            divs.append(x)

        for g in range(2, self.MOD):
            ok = True
            for d in divs:
                if pow(g, (self.MOD - 1) // d, self.MOD) == 1:
                    ok = False
                    break
            if ok and pow(g, self.MOD - 1, self.MOD) == 1:
                return g
        raise ValueError("Expected a prime modulus")

    # Reorder a power-of-two list between natural and bit-reversed order.
    @staticmethod
    def _permute(a):
        n = len(a)
        i = 0
        for j in range(1, n):
            k = n >> 1
            while i & k:
                i ^= k
                k >>= 1
            i ^= k
            if i > j:
                a[i], a[j] = a[j], a[i]

    # Transform a nonempty list in natural order in O(n log n). The inverse
    # includes division by n. Require a power of two dividing mod - 1.
    def ntt(self, a: List[int], inverse: bool = False) -> None:
        n = len(a)
        if not self.supports(n):
            raise ValueError("Unsupported NTT length")
        if inverse:
            self._permute(a)
            self.butterfly_inv(a)
            mod = self.mod
            scale = mod - (mod - 1) // n
            for i in range(n):
                a[i] = a[i] * scale % mod
        else:
            self.butterfly(a)
            self._permute(a)

    # Prepare the rotation increments for pairs of stages. Full block tables
    # are optional and grow only when a larger transform first needs them.
    def _init_radix4(self, cache_roots):
        self._rates = [[x * row[0] % self.mod for x in row[1:]]
                       for row in (self.sum_e, self.sum_ie)]
        self._roots = [[], []] if cache_roots else None

    # Release both optional rotation tables without changing the caching policy.
    def release_roots(self):
        if self._roots is not None:
            self._roots = [[], []]

    # Each radix-4 stage reuses a prefix of the same (s*s, s, s*w) triples.
    # The index of the lowest set bit gives the rotation to the next block.
    def _twiddles(self, direction, count, w):
        table = self._roots[direction]
        rates, mod = self._rates[direction], self.mod
        for block in range(len(table) // 3, count):
            s = table[-2] * rates[(block & -block).bit_length() - 1] % mod if block else 1
            table.append(s * s % mod)
            table.append(s)
            table.append(s * w % mod)
        return table

    # Forward transform to bit-reversed order. Require a power-of-two length
    # dividing mod-1. One radix-2 stage handles an odd number of binary levels.
    def butterfly(self, a):
        n, mod = len(a), self.mod
        if not self.supports(n):
            raise ValueError("NTT length must be a power of two dividing mod - 1")
        if n == 1:
            a[0] %= mod
            return
        width = n
        if n.bit_length() % 2 == 0:
            width >>= 1
            for i in range(width):
                x, y = a[i], a[i + width]
                a[i] = (x + y) % mod
                a[i + width] = (x - y) % mod
            if width == 1:
                return
        w, rates = self.sum_e[0], self._rates[0]
        table = None if self._roots is None else self._twiddles(0, n >> 2, w)
        while width > 1:
            k = width >> 2
            s = 1
            for block, start in enumerate(range(0, n, width)):
                if table is None:
                    if block:
                        s = s * rates[(block & -block).bit_length() - 1] % mod
                    r, t = s * s % mod, s * w % mod
                else:
                    j = 3 * block
                    r, s, t = table[j], table[j + 1], table[j + 2]
                # Fuse the two levels. Reduce the first pair before multiplying
                # again so products for the usual 30-bit moduli stay in a word.
                for i in range(start, start + k):
                    x, y = a[i], a[i + k]
                    u = a[i + 2*k] * r % mod
                    v = a[i + 3*k] * r % mod
                    p, q = (y + v) * s, (y - v) * t
                    a[i] = (x + u + p) % mod
                    a[i + k] = (x + u - p) % mod
                    a[i + 2*k] = (x - u + q) % mod
                    a[i + 3*k] = (x - u - q) % mod
            width = k

    # Invert a bit-reversed spectrum in place. The output is scaled by len(a).
    # Require a nonempty power-of-two length dividing mod-1.
    def butterfly_inv(self, a):
        n, mod = len(a), self.mod
        if not self.supports(n):
            raise ValueError("NTT length must be a power of two dividing mod - 1")
        if n == 1:
            a[0] %= mod
            return
        odd = n.bit_length() % 2 == 0
        w, rates = self.sum_ie[0] if n >= 4 else 1, self._rates[1]
        table = None if self._roots is None else self._twiddles(1, n >> 2, w)
        width = 4
        while width <= n:
            k = width >> 2
            s = 1
            for block, start in enumerate(range(0, n, width)):
                if table is None:
                    if block:
                        s = s * rates[(block & -block).bit_length() - 1] % mod
                    r, t = s * s % mod, s * w % mod
                else:
                    j = 3 * block
                    r, s, t = table[j], table[j + 1], table[j + 2]
                for i in range(start, start + k):
                    x, y = a[i], a[i + k]
                    u, v = a[i + 2*k], a[i + 3*k]
                    p = (x - y) * s % mod
                    q = (u - v) * t % mod
                    a[i] = (x + y + u + v) % mod
                    a[i + k] = (p + q) % mod
                    a[i + 2*k] = (x + y - u - v) * r % mod
                    a[i + 3*k] = (p - q) * r % mod
            width <<= 2
        if odd:
            k = n >> 1
            for i in range(k):
                x, y = a[i], a[i + k]
                a[i] = (x + y) % mod
                a[i + k] = (x - y) % mod

    # Return whether n is a legal transform length for this instance.
    def supports(self, n):
        return n > 0 and not n & (n - 1) and (self.mod - 1) % n == 0

    # Drop both optional transformation buffers after a batch of products.
    def release_workspace(self):
        self._work = [[], []]

    # Copy a into a zero-padded workspace. On PyPy reduce before storing so
    # one huge input cannot turn a reusable integer list into an object list.
    def _padded(self, a, n, slot):
        data = self._work[slot] if self._reuse else None
        if data is None or len(data) != n:
            data = [0] * n
            if self._reuse:
                self._work[slot] = data
        elif _python.name == "pypy":
            for i in range(len(a), n):
                data[i] = 0
        else:
            data[len(a):] = [0] * (n - len(a))
        if _python.name == "pypy":
            mod = self.mod
            for i, x in enumerate(a):
                data[i] = x % mod
        else:
            data[:len(a)] = a
        return data

    # Normalize only the requested prefix of a nonempty inverse transform.
    # Since n divides mod-1, -(mod-1)//n is the inverse of n modulo mod.
    def _finish(self, data, length):
        mod = self.mod
        scale = mod - (mod - 1) // len(data)
        if self._reuse:
            return [data[i] * scale % mod for i in range(length)]
        del data[length:]
        for i in range(length):
            data[i] = data[i] * scale % mod
        return data

    class _Kernel:
        __slots__ = ("_owner", "_size", "_limit", "_spectrum")

        # Snapshot the fixed factor at the transform length for the largest b.
        def __init__(self, owner, a, max_length):
            if not isinstance(max_length, int) or max_length < 0:
                raise ValueError("Expected a nonnegative maximum input length")
            self._owner, self._size, self._limit = owner, len(a), max_length
            self._spectrum = []
            if not a or not max_length:
                return
            z = 1 << (len(a) + max_length - 2).bit_length()
            if not owner.supports(z):
                raise ValueError("Unsupported fixed convolution length")
            # Keep this spectrum independent of both reusable work buffers.
            mod = owner.mod
            spectrum = [x % mod for x in a]
            spectrum.extend([0] * (z - len(a)))
            owner.butterfly(spectrum)
            # Pay for normalization once, before any variable factors arrive.
            scale = mod - (mod - 1) // z
            for i in range(z):
                spectrum[i] = spectrum[i] * scale % mod
            self._spectrum = spectrum

        # Multiply by a new factor of at most max_length terms in O(z log z).
        # Return a fresh coefficient list, independent of later calls.
        def convolve(self, b):
            if len(b) > self._limit:
                raise ValueError("Input exceeds the prepared maximum length")
            if not b or not self._size:
                return []
            owner, spectrum = self._owner, self._spectrum
            mod, z = owner.mod, len(spectrum)
            work = owner._padded(b, z, 1)
            owner.butterfly(work)
            for i in range(z):
                work[i] = work[i] * spectrum[i] % mod
            owner.butterfly_inv(work)
            length = self._size + len(b) - 1
            if owner._reuse:
                return work[:length]
            del work[length:]
            return work

        convolution = convolve

    # For repeated products with fixed a, call kernel.convolve(b) with
    # len(b) <= max_length. The snapshot occupies O(z) space for padded length z.
    def prepare_kernel(self, a, max_length):
        return self._Kernel(self, a, max_length)

    # Multiply a shorter factor a by b with low coefficients first. The batch
    # width reserves one normalized residue in every overlapping output cell.
    def _direct(self, a, b, bound):
        mod = self.mod
        n, m = len(a), len(b)
        if n == 1:
            x = a[0] % mod
            return [x * y % mod for y in b] if x else [0] * m
        result = [0] * (n + m - 1)
        # Long dense rows pay for unrolling. Leave sparse inputs on the skip-zero path.
        packed = bound and n >= 8 and m >= 256 and sum(1 for x in a if not x) * 2 <= n
        if packed or bound > _maxsize // n:
            if bound > (mod - 1) ** 2:
                # Very large inputs need only one reduction per coefficient.
                a = [x % mod for x in a]
                b = [y % mod for y in b]
                bound = (mod - 1) ** 2
            width = n if bound <= _maxsize // n else (_maxsize - (mod - 1)) // bound
            if width <= 1:
                for i, x in enumerate(a):
                    if x:
                        for j, y in enumerate(b):
                            result[i + j] = (result[i + j] + x * y) % mod
                return result
            # Round down to stay within the signed accumulation budget.
            if packed and 4 <= width < n:
                width -= width % 4
            for start in range(0, n, width):
                stop = min(start + width, n)
                # Combine four shifted rows per write without padding b.
                i = start
                while packed and i + 4 <= stop:
                    u, v, w, s = a[i], a[i + 1], a[i + 2], a[i + 3]
                    x, y, z = b[0], b[1], b[2]
                    result[i] += u * x
                    result[i + 1] += u * y + v * x
                    result[i + 2] += u * z + v * y + w * x
                    for j in range(3, m):
                        result[i + j] += u * b[j] + v * b[j - 1] + w * b[j - 2] + s * b[j - 3]
                    x, y, z = b[-3], b[-2], b[-1]
                    result[i + m] += v * z + w * y + s * x
                    result[i + m + 1] += w * z + s * y
                    result[i + m + 2] += s * z
                    i += 4
                # Finish each batch with pairs and at most one single row.
                while i + 2 <= stop:
                    u, v = a[i], a[i + 1]
                    if not u and not v:
                        i += 2
                        continue
                    result[i] += u * b[0]
                    for j in range(1, m):
                        result[i + j] += u * b[j] + v * b[j - 1]
                    result[i + m] += v * b[-1]
                    i += 2
                if i < stop:
                    x = a[i]
                    if x:
                        for j in range(m):
                            result[i + j] += x * b[j]
                # Normalize only the touched span, reserving one residue for overlap.
                for k in range(start, stop + m - 1):
                    result[k] %= mod
            return result
        for i, x in enumerate(a):
            if x:
                for j, y in enumerate(b):
                    result[i + j] += x * y
        for i, value in enumerate(result):
            result[i] = value % mod
        return result

    # Multiply low-degree-first coefficients in O(z log z) using padded length z.
    # A manual cutoff overrides the automatic choice. For unsupported lengths,
    # allow a short factor or at most 2**18 pairs, otherwise raise ValueError.
    def convolution(self, a, b):
        if not a or not b:
            return []
        if len(a) > len(b):
            a, b = b, a
        mod = self.mod
        n, m = len(a), len(b)
        length = n + m - 1
        z = 1 << (length - 1).bit_length()
        valid = self.supports(z)
        pairs = n * m
        automatic = self.direct_cutoff is None
        direct = n <= (32 if automatic else self.direct_cutoff)
        if not valid:
            if not direct and pairs > 1 << 18:
                raise ValueError("Padded convolution length must divide mod - 1")
            direct = True

        # If only a small tail would force the next doubling, compute a cyclic
        # product and recover that tail in O(tail**2). Both inputs must fit.
        half = z >> 1
        tail = length - half
        if valid and z >= 2048 and m <= half and tail <= 128 and tail * tail <= 2*z:
            z = half
        else:
            tail = 0

        # Radix-4 reduces the break-even point, especially for long factors.
        # Small products allow a higher budget for dispatch and padding costs.
        work = z * z.bit_length()
        if a is b:
            work = work * 2 // 3
        budget = 8 if z <= 256 else 6 if z <= 1024 else 5
        candidate = automatic and not direct and pairs <= (8 if _python.name == "pypy" else budget) * work
        bound = 0
        if _python.name == "pypy" and n > 1 and (direct or candidate):
            high_a = max(abs(min(a)), abs(max(a)))
            high_b = high_a if a is b else max(abs(min(b)), abs(max(b)))
            bound = high_a * high_b
            if not bound:
                return [0] * length
            if z > 1024 and bound <= _maxsize // n:
                budget = 8
        if direct or (candidate and pairs <= budget * work):
            return self._direct(a, b, bound)

        left = self._padded(a, z, 0)
        self.butterfly(left)
        if a is b:
            right = left
        else:
            right = self._padded(b, z, 1)
            self.butterfly(right)
        for i in range(z):
            left[i] = left[i] * right[i] % mod
        del right
        self.butterfly_inv(left)
        result = self._finish(left, length - tail)
        # The coefficient at z+i wrapped onto i. Subtract it and append it
        # exactly once. A one-term tail is common in balanced product trees.
        for i in range(tail):
            high = 0
            for j in range(tail - i):
                high = (high + a[n - 1 - j] * b[m - tail + i + j]) % mod
            result[i] = (result[i] - high) % mod
            result.append(high)
        return result

    convolve = convolution


class FFT(NTT):
    """Compatibility name for the modular NTT implementation."""
