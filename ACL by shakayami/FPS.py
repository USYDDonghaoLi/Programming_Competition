from sys import implementation as _python, maxsize as _maxsize


class FPS:
    # Fixed-modulus NTT for polynomial multiplication up to length 2**23.
    mod = 998244353
    g = 3
    sum_e = (
        911660635,
        509520358,
        369330050,
        332049552,
        983190778,
        123842337,
        238493703,
        975955924,
        603855026,
        856644456,
        131300601,
        842657263,
        730768835,
        942482514,
        806263778,
        151565301,
        510815449,
        503497456,
        743006876,
        741047443,
        56250497,
        867605899,
    )
    sum_ie = (
        86583718,
        372528824,
        373294451,
        645684063,
        112220581,
        692852209,
        155456985,
        797128860,
        90816748,
        860285882,
        927414960,
        354738543,
        109331171,
        293255632,
        535113200,
        308540755,
        121186627,
        608385704,
        438932459,
        359477183,
        824071951,
        103369235,
    )

    # Reuse one object across series operations. Set reuse=True to retain padded buffers.
    # Set cache_roots=True to retain the radix-4 rotations across calls.
    def __init__(self, *, direct_cutoff=None, reuse=False, cache_roots=False):
        if direct_cutoff is not None and direct_cutoff < 0:
            raise ValueError("The direct product cutoff must be nonnegative")
        self.direct_cutoff = direct_cutoff
        self._reciprocals = [0, 1]
        self._reuse = reuse
        self._work = [[], []]
        self._init_radix4(cache_roots)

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
        direct = n <= (40 if automatic else self.direct_cutoff)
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

    # Require precision n to include only invertible positive integration indices.
    def _check(self, n):
        if not 0 <= n <= self.mod:
            raise ValueError("Expected precision in [0, mod]")

    # Count the effective coefficients modulo X**n without copying a zero tail.
    def _length(self, a, n):
        end = min(n, len(a))
        mod = self.mod
        while end and not a[end-1] % mod:
            end -= 1
        return end

    # Return exactly n low-degree coefficients, reducing and padding with zeros.
    def trunc(self, a, n):
        self._check(n)
        mod = self.mod
        if len(a) >= n:
            return [a[i] % mod for i in range(n)]
        out = [0] * n
        for i, x in enumerate(a):
            out[i] = x % mod
        return out

    # Return the formal derivative. Constants and empty inputs produce an empty list.
    def derivative(self, a):
        mod = self.mod
        return [i * a[i] % mod for i in range(1, len(a))]

    # Extend the shared reciprocal table through index n < mod.
    def _inverses(self, n):
        mod, inv = self.mod, self._reciprocals
        if n >= mod:
            raise ValueError("Noninvertible integration index")
        for i in range(len(inv), n + 1):
            inv.append(mod - mod // i * inv[mod % i] % mod)
        return inv

    # Integrate with zero constant term. Cache inverses through len(a) < mod.
    def integral(self, a):
        mod, inv = self.mod, self._inverses(len(a))
        return [0] + [x * inv[i] % mod for i, x in enumerate(a, 1)]

    # Solve a short coefficient recurrence in place. Before step i, out[i]
    # is the forcing term. With integrate=True, also divide each sum by i.
    # With modulus 998244353, nine products fit in a signed word. For 10..31
    # weights, center both operands so even 31*(mod//2)**2 + mod fits.
    def _short_series(self, out, weights, integrate=False):
        mod = self.mod
        n, width = len(out), len(weights)
        half = mod // 2 if width > 9 else 0
        inv = self._inverses(n-1) if integrate else None
        weights = [(v + half) % mod - half for v in weights]
        out[0] = (out[0] + half) % mod - half
        for i in range(1, n):
            x = out[i]
            for j in range(min(i, width)):
                x += weights[j] * out[i-1-j]
            if integrate:
                x = x % mod * inv[i]
            out[i] = (x + half) % mod - half
        if half:
            for i in range(n):
                if out[i] < 0:
                    out[i] += mod
        return out

    # Return the inverse modulo X**n. Require a nonzero constant coefficient.
    # Each Newton step reuses the spectrum of b for two cyclic products of
    # length 2*k. Wraparound affects only the low k terms, which are discarded.
    def inv(self, a, n):
        self._check(n)
        if not n:
            return []
        if not a or not a[0] % self.mod:
            raise ValueError("Expected an invertible constant coefficient")
        mod = self.mod
        b = [pow(a[0], -1, mod)]
        cutoff = self.direct_cutoff
        size = self._length(a, n)
        if size == 1:
            return b + [0] * (n-1)
        if size <= (32 if cutoff is None else cutoff):
            # Solve a*b = 1 directly in O(n*size) for low-degree denominators.
            if size <= 32:
                weights = [-x * b[0] for x in a[1:size]]
                out = [0] * n
                out[0] = b[0]
                return self._short_series(out, weights)
            # An explicit larger cutoff can exceed the single-word budget.
            coeff = [-x * b[0] % mod for x in a[:size]]
            for i in range(1, n):
                x = 0
                for j in range(1, min(i + 1, size)):
                    x = (x + coeff[j] * b[i-j]) % mod
                b.append(x)
            return b
        if size < min(n, len(a)):
            a = a[:size]
        while len(b) < n:
            k = len(b)
            z = 2 * k
            m = min(z, n)
            legal = self.supports(z)
            if not legal and k > (40 if cutoff is None else cutoff) and k * m > 1 << 18:
                raise ValueError("Padded convolution length must divide mod - 1")
            # Direct recurrence for short series and small final extensions.
            direct = k <= cutoff if cutoff is not None else k <= 64 or m - k <= 8
            if direct or not legal:
                for i in range(k, m):
                    x = 0
                    for j in range(1, min(i + 1, len(a))):
                        x = (x + a[j] * b[i - j]) % mod
                    b.append(-x * b[0] % mod)
                continue
            error = self._padded(a[:m] if len(a) > m else a, z, 0)
            spectrum = self._padded(b, z, 1)
            self.butterfly(error)
            self.butterfly(spectrum)
            for i in range(z):
                error[i] = error[i] * spectrum[i] % mod
            self.butterfly_inv(error)
            error[:k] = [0] * k
            self.butterfly(error)
            for i in range(z):
                error[i] = error[i] * spectrum[i] % mod
            self.butterfly_inv(error)
            # Apply the sign and both inverse transform scale factors together.
            scale = -((mod-1) // z) ** 2 % mod
            b.extend([error[i] * scale % mod for i in range(k, m)])
            del error, spectrum
        return b

    # Return the formal logarithm modulo X**n for a series with constant one.
    def log(self, a, n):
        self._check(n)
        if not n:
            return []
        if not a or a[0] % self.mod != 1:
            raise ValueError("Expected constant term one")
        size = self._length(a, n)
        if size == 1:
            return [0] * n
        # Differentiate only actual terms. The inverse supplies the full precision.
        derivative = self.derivative(a if len(a) == size else a[:size])
        if self.direct_cutoff is None and size <= 32:
            # Divide a' directly by the short denominator, then integrate.
            weights = [-x for x in a[1:size]]
            derivative.extend([0] * (n - size))
            return self.integral(self._short_series(derivative, weights))
        product = self.convolution(derivative, self.inv(a, n-1))
        del derivative
        del product[n-1:]
        return self.integral(product)

    # Extend b = exp(a) mod X**k to m <= 2*k. Since b' = a'*b below
    # degree k-1, only the high terms of a'*b contribute to a - log(b).
    # A product modulo X**(2*k)-1 keeps those terms free of wraparound.
    def _extend_exp(self, a, b, m):
        k, mod = len(b), self.mod
        h, z = m - k, 2 * k
        slope = self._padded([], z, 0)
        for i in range(1, m):
            slope[i-1] = i * a[i] % mod
        spectrum = b + [0] * k
        self.butterfly(slope)
        self.butterfly(spectrum)
        for i in range(z):
            slope[i] = slope[i] * spectrum[i] % mod
        self.butterfly_inv(slope)
        high = slope[k-1:m-1]
        del slope
        # Divide by b to h terms, then integrate from degree k-1.
        correction = self.convolution(high, self.inv(b, h))
        del high, correction[h:]
        inv = self._inverses(m-1)
        iz = mod - (mod-1) // z
        for i in range(h):
            correction[i] = correction[i] * inv[k+i] % mod
        if 2*h <= k:
            # A partial last step can multiply shorter prefixes.
            fix = self.convolution(b[:h], correction)
            b.extend([fix[i] * iz % mod for i in range(h)])
        else:
            # Reuse the spectrum of b and normalize both inverse transforms.
            correction.extend([0] * (z-h))
            self.butterfly(correction)
            for i in range(z):
                correction[i] = correction[i] * spectrum[i] % mod
            self.butterfly_inv(correction)
            scale = iz * iz % mod
            b.extend([correction[i] * scale % mod for i in range(h)])

    # Return the formal exponential modulo X**n for a series with constant zero.
    def exp(self, a, n):
        self._check(n)
        if not n:
            return []
        if a and a[0] % self.mod:
            raise ValueError("Expected constant term zero")
        size = self._length(a, n)
        if not size:
            return [1] + [0] * (n-1)
        if size <= 32:
            out = [0] * n
            out[0] = 1
            return self._short_series(out, self.derivative(a[:size]), True)
        a = self.trunc(a, n)
        mod = self.mod
        b = [1]
        while len(b) < n:
            k = len(b)
            m = min(max(16, 2*k), n)
            if k == 1 or m-k <= 8:
                # From b' = a'*b, produce just the requested coefficients.
                inv = self._inverses(m-1)
                deriv = self.derivative(a[:min(m, size)])
                for i in range(k, m):
                    x = 0
                    for j in range(1, min(i+1, size)):
                        x = (x + deriv[j-1] * b[i-j]) % mod
                    b.append(x * inv[i] % mod)
                del deriv
                continue
            if k >= 512 and self.direct_cutoff is None and self.supports(2*k):
                self._extend_exp(a, b, m)
                continue
            log_b = self.log(b, m)
            fix = [a[i] - log_b[i] for i in range(k, m)]
            del log_b
            b.extend(self.convolution(b, fix)[:m-k])
            del fix
        return b

    # Raise a to a nonnegative integer power modulo X**n. Define the zeroth power as one.
    def power(self, a, exponent, n):
        self._check(n)
        if exponent < 0:
            raise ValueError("Negative polynomial exponent")
        if not n:
            return []
        if not exponent:
            return [1] + [0] * (n-1)
        if exponent == 1:
            return self.trunc(a, n)
        mod = self.mod
        first = next((i for i in range(min(n, len(a))) if a[i] % mod), n)
        offset = first * exponent
        if offset >= n:
            return [0] * n
        m = n - offset
        if exponent <= 8:
            # Truncated binary powering keeps the square operands identical.
            base = a[first:self._length(a, first+m)]
            result = None
            while exponent:
                if exponent & 1:
                    result = base if result is None else self.convolution(result, base)
                    if len(result) > m:
                        del result[m:]
                exponent >>= 1
                if exponent:
                    base = self.convolution(base, base)
                    del base[m:]
            if len(result) < m:
                result.extend([0] * (m-len(result)))
            return [0] * offset + result if offset else result
        lead = a[first] % mod
        inv = pow(lead, -1, mod)
        scaled = [x * inv % mod for x in a[first:first+m]]
        e = exponent % mod
        terms = self.exp([x * e % mod for x in self.log(scaled, m)], m)
        scale = pow(lead, exponent, mod)
        return [0] * offset + [x * scale % mod for x in terms]

    # Return the smaller square root of a nonzero leading coefficient in this field.
    def _scalar_sqrt(self, a):
        if a == 1:
            return 1
        mod = self.mod
        if pow(a, (mod-1)//2, mod) != 1:
            raise ValueError("No square root")
        odd = mod - 1
        k = (odd & -odd).bit_length() - 1
        odd >>= k
        x, v, w = pow(a, (odd+1)//2, mod), pow(a, odd, mod), pow(self.g, odd, mod)
        while v != 1:
            h, y = 0, v
            while y != 1:
                y = y * y % mod
                h += 1
            z = pow(w, 1 << (k-h-1), mod)
            x = x * z % mod
            w = z * z % mod
            v = v * w % mod
            k = h
        return min(x, mod-x)

    # Return a square root modulo X**n or raise ValueError. Use the smaller
    # leading root and zero for every undetermined high coefficient.
    def sqrt(self, a, n):
        self._check(n)
        mod = self.mod
        first = next((i for i in range(min(n, len(a))) if a[i] % mod), n)
        if first == n:
            return [0] * n
        if first & 1:
            raise ValueError("Odd leading degree")
        a = self.trunc(a[first:n] if first else a, n-first)
        b = [self._scalar_sqrt(a[0])]
        half = (mod+1)//2
        while len(b) < len(a):
            k = len(b)
            end = min(max(16, 2*k), len(a))
            if k == 1 or end-k <= 8:
                # Match [X**i] b**2 = a[i]. Pair symmetric cross terms once.
                inv = pow(2*b[0], -1, mod)
                for i in range(k, end):
                    x = 0
                    for j in range(1, (i+1)//2):
                        x = (x + b[j] * b[i-j]) % mod
                    x = a[i] - 2*x
                    if not i & 1:
                        x -= b[i//2] ** 2
                    b.append(x % mod * inv % mod)
                continue
            sq = self.convolution(b, b)
            sq.append(0)
            error = [a[i] - sq[i] for i in range(k, end)]
            del sq
            fix = self.convolution(error, self.inv(b, end-k))
            del error
            b.extend(x * half % mod for x in fix[:end-k])
            del fix
        if not first:
            return b
        pad = [0] * (first//2)
        return pad + b + pad

    # Normalize a polynomial and remove high zero terms, using [] for zero.
    def _trim(self, a):
        b = [x % self.mod for x in a]
        while b and not b[-1]:
            b.pop()
        return b

    # Return trimmed quotient and remainder of a divided by nonzero b.
    def divmod(self, a, b):
        a, b = self._trim(a), self._trim(b)
        if not b:
            raise ValueError("Zero polynomial divisor")
        if len(a) < len(b):
            return [], a
        return self._divide(a, b, True)

    # Divide trimmed residues for len(a) >= len(b) > 0. With keep_q=False,
    # preserve the shared dividend and avoid retaining a quotient during evaluation.
    def _divide(self, a, b, keep_q):
        mod, d = self.mod, len(b)-1
        n = len(a) - d
        if min(n, len(b)) <= 24:
            q = [0] * n if keep_q else None
            if not keep_q:
                a = a.copy()
            inv = pow(b[-1], -1, mod)
            for i in range(n-1, -1, -1):
                c = a[i+d] * inv % mod
                if keep_q:
                    q[i] = c
                # Skip the eliminated leading term. Keep every slot machine-sized.
                for j in range(d):
                    a[i+j] = (a[i+j] - c * b[j]) % mod
            del a[d:]
            rem = a
        else:
            rev = self.inv(b[:-n-1:-1], n)
            q = self.convolution(a[:-n-1:-1], rev)
            del rev, q[n:]
            q.reverse()
            rem = self._remainder(a, b, q)
            if not keep_q:
                q = None
        while rem and not rem[-1]:
            rem.pop()
        return q, rem

    # Recover the low d = deg(b) terms of a - b*q. Use a cyclic product
    # when it saves a transform level and both operands justify the NTT.
    def _remainder(self, a, b, q):
        mod = self.mod
        n, d = len(q), len(b)-1
        z = 1 << (max(n, d)-1).bit_length()
        cutoff = self.direct_cutoff
        use_ntt = min(n, d) > (64 if cutoff is None else cutoff)
        if use_ntt and 512 <= z < min(n+d, 2*d-1) and self.supports(z):
            left = self._padded(q, z, 0)
            right = self._padded(b[:z] if d == z else b, z, 1)
            if d == z:
                # The leading monomial wraps to the constant term modulo X**z-1.
                right[0] = (right[0] + b[d]) % mod
            self.butterfly(left)
            self.butterfly(right)
            for i in range(z):
                left[i] = left[i] * right[i] % mod
            del right
            self.butterfly_inv(left)
            scale = mod - (mod-1)//z
            # The remainder has degree below z, so all wrapped terms equal a's.
            rem = [(a[i] - left[i]*scale) % mod for i in range(d)]
            for i in range(len(a)-z):
                rem[i] = (rem[i] + a[i+z]) % mod
            return rem
        # Terms of degree >= d in either operand cannot affect the remainder.
        product = self.convolution(q[:d] if n > d else q, b[:d])
        return [(a[i] - product[i]) % mod for i in range(d)]

    _product_block = 32

    # Build a flat tree of monic products. Skip its root for low-degree evaluation.
    def _products(self, points, root=True):
        n, block, mod = len(points), self._product_block, self.mod
        leaves = (n + block - 1) // block
        tree = [None] * (2 * leaves)
        for i in range(leaves):
            first = i * block
            size = min(block, n - first)
            p = [1] + [0] * size
            for j in range(size):
                x = points[first + j] % mod
                for k in range(j + 1, 0, -1):
                    p[k] = (p[k - 1] - p[k] * x) % mod
                p[0] = -p[0] * x % mod
            tree[leaves + i] = p
        for i in range(leaves-1, 0 if root else 1, -1):
            tree[i] = self.convolution(tree[2*i], tree[2*i+1])
        return tree

    # Propagate normalized remainders and evaluate small blocks by Horner.
    # Keep the products for interpolation or release each one after its last use.
    def _evaluate(self, a, tree, points, keep=True):
        n, block, mod = len(points), self._product_block, self.mod
        leaves = len(tree) // 2
        values = [0] * n
        stack = [(1, a)]
        while stack:
            i, f = stack.pop()
            if tree[i] is not None and len(f) >= len(tree[i]):
                f = self._divide(f, tree[i], False)[1]
            if not keep:
                tree[i] = None
            if i >= leaves:
                first = (i - leaves) * block
                for j in range(first, min(first + block, n)):
                    x = points[j] % mod
                    y = 0
                    for c in reversed(f):
                        y = (y * x + c) % mod
                    values[j] = y
            else:
                stack.append((2*i, f))
                stack.append((2*i+1, f))
        return values

    # Evaluate a at all supplied points, allowing repeats. Use Horner for small inputs
    # and a product tree for larger ones, in O(M(N) log N) for total length N.
    def multipoint(self, a, points):
        if not points:
            return []
        if min(len(points), len(a)) <= 24:
            values = []
            for x in points:
                x %= self.mod
                value = 0
                for c in reversed(a):
                    value = (value*x + c) % self.mod
                values.append(value)
            return values
        a = self._trim(a)
        tree = self._products(points, root=len(a) > len(points))
        return self._evaluate(a, tree, points, keep=False)

    # Return n coefficients interpolating n samples at distinct points modulo mod.
    # One product tree and O(n) live interpolation coefficients suffice.
    def interpolate(self, points, values):
        n = len(points)
        if len(values) != n:
            raise ValueError("Mismatched samples")
        if not n:
            return []
        tree = self._products(points)
        weights = self._evaluate(self.derivative(tree[1]), tree, points)
        mod, block, leaves = self.mod, self._product_block, len(tree) // 2
        # Batch-invert slopes, reusing the root once its product is no longer needed.
        if leaves > 1:
            prefix, tree[1] = tree[1], None
        else:
            prefix = [0] * n
        total = 1
        for i in range(n):
            prefix[i] = total
            total = total * weights[i] % mod
        if not total:
            raise ValueError("Duplicate interpolation points")
        inv = pow(total, -1, mod)
        for i in range(n - 1, -1, -1):
            w = prefix[i] * inv % mod
            inv = inv * weights[i] % mod
            weights[i] = w * (values[i] % mod) % mod
        del prefix

        # A negative marker combines two completed children in postorder.
        stack, partial = [1], []
        while stack:
            node = stack.pop()
            if node < 0:
                right, left = partial.pop(), partial.pop()
                i = -2 * node
                left = self.convolution(left, tree[i+1])
                tree[i+1] = None
                right = self.convolution(right, tree[i])
                tree[i] = None
                for j in range(len(left)):
                    left[j] = (left[j] + right[j]) % mod
                partial.append(left)
                del left, right
            elif node < leaves:
                stack.extend((-node, 2*node+1, 2*node))
            else:
                # Compute each local Lagrange polynomial by synthetic division.
                first = (node - leaves) * block
                product = tree[node]
                size = len(product) - 1
                out = [0] * size
                for i in range(first, first + size):
                    x, w = points[i] % mod, weights[i]
                    q = 0
                    for j in range(size, 0, -1):
                        q = (q * x + product[j]) % mod
                        out[j-1] = (out[j-1] + q * w) % mod
                partial.append(out)
        return partial[0]

    # Return all coefficients of f(X + shift) in ascending order, retaining
    # trailing zeros. Require len(a) <= mod. One convolution of length-n factors.
    def taylor_shift(self, a, shift):
        n, mod = len(a), self.mod
        self._check(n)
        shift %= mod
        if n < 2 or not shift:
            return self.trunc(a, n)
        inv = self._inverses(n-1)
        left, right = [0] * n, [1] * n
        fact = 1
        for i in range(n):
            if i:
                fact = fact * i % mod
                right[i] = right[i-1] * shift % mod * inv[i] % mod
            left[n-1-i] = a[i] * fact % mod
        # [X**k] f(X+c) = sum_{j >= k} a[j] * j! * c**(j-k) / ((j-k)! k!).
        product = self.convolution(left, right)
        del left, right
        out, scale = [0] * n, 1
        for i in range(n):
            if i:
                scale = scale * inv[i] % mod
            out[i] = product[n-1-i] * scale % mod
        return out

    # Evaluate f(start * ratio**i) for 0 <= i < count, including repeated points.
    # Use Horner for short problems. Otherwise the chirp transform takes O(z log z)
    # for z = bit_ceil(len(a) + count - 1), with O(z) temporary space.
    def geometric_eval(self, a, start, ratio, count):
        if count < 0:
            raise ValueError("Negative sample count")
        if not count:
            return []
        n, mod = len(a), self.mod
        start %= mod
        ratio %= mod
        if not start or n <= 1:
            return [a[0] % mod if n else 0] * count
        if ratio <= 1 or count == 1:
            value = 0
            for c in reversed(a):
                value = (value * start + c) % mod
            if not ratio:
                return [value] + [a[0] % mod] * (count-1)
            return [value] * count
        length = n + count - 1
        z = 1 << (length-1).bit_length()
        short = min(n, count) <= (32 if self.direct_cutoff is None else self.direct_cutoff)
        if short or not self.supports(z):
            if not short and n * count > 1 << 18:
                raise ValueError("Unsupported geometric evaluation length")
            out = []
            for _ in range(count):
                y = 0
                for c in reversed(a):
                    y = (y * start + c) % mod
                out.append(y)
                start = start * ratio % mod
            return out
        # For T(i) = i*(i-1)/2, i*j = T(i+j) - T(i) - T(j).
        # Only coefficients n-1..length-1 are needed. Wraparound stops at n-2.
        left, right = self._padded([], z, 0), self._padded([], z, 1)
        inverse = pow(ratio, -1, mod)
        weight, step = 1, start
        for j in range(n):
            left[n-1-j] = a[j] * weight % mod
            weight = weight * step % mod
            step = step * inverse % mod
        weight = step = 1
        for j in range(length):
            right[j] = weight
            weight = weight * step % mod
            step = step * ratio % mod
        self.butterfly(left)
        self.butterfly(right)
        for j in range(z):
            left[j] = left[j] * right[j] % mod
        del right
        self.butterfly_inv(left)
        weight, step = mod - (mod-1) // z, 1
        out = [0] * count
        for i in range(count):
            out[i] = left[n-1+i] * weight % mod
            weight = weight * step % mod
            step = step * inverse % mod
        return out
