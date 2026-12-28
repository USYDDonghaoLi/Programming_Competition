"""Extract one coefficient of a rational series, or one term of a given recurrence."""


# Multiply normalized, nonempty polynomials and keep indices first:stop:step.
# For the built-in product (step 1 or 2), skip all discarded pairs.
def _bm_product(a, b, mod, convolution, first, stop, step):
    stop = min(stop, len(a) + len(b) - 1)
    if convolution is not None:
        product = convolution(a, b)
        if len(product) < stop:
            raise ValueError("Truncated convolution")
        return [x % mod for x in product[first:stop:step]]
    out = [0] * ((stop - first + step - 1) // step)
    for i in range(min(len(a), stop)):
        x = a[i]
        if not x:
            continue
        j0 = (first - i) & (step - 1)
        pos = (i + j0) // step
        for j in range(j0, min(len(b), stop-i), step):
            out[pos] = (out[pos] + x * b[j]) % mod
            pos += 1
    return out


# Share both forward transforms for one Bostan-Mori step on the repository's
# bit-reversed NTT engines. Adjacent frequencies evaluate at x and -x, so the
# denominator needs only a half-length inverse after collapsing each pair.
def _bm_step(p, q, k, mod, ntt):
    size = len(q) + max(len(p), len(q)) - 1
    # If deg Q is a power of two, only the leading product wraps around.
    # Recover that term instead of doubling both transforms for one coefficient.
    d = len(q) - 1
    fold = len(p) <= len(q) and d > 1 and not d & (d-1)
    z = 2*d if fold else 1 << (size - 1).bit_length()
    if not ntt.supports(z):
        return None
    left = p + [0] * (z - len(p))
    right = q + [0] * (z - len(q))
    ntt.butterfly(left)
    ntt.butterfly(right)
    for i in range(0, z, 2):
        x, y = right[i], right[i+1]
        left[i] = left[i] * y % mod
        left[i+1] = left[i+1] * x % mod
        right[i//2] = x * y % mod
    del right[z//2:]
    ntt.butterfly_inv(left)
    ntt.butterfly_inv(right)
    scale = mod - (mod-1) // z
    stop = min(k+1, len(p)+len(q)-1, z)
    numerator = [left[i] * scale % mod for i in range(k & 1, stop, 2)]
    scale = mod - (mod-1) // (z//2)
    denominator = [right[i] * scale % mod for i in range(min(k//2+1, len(q), z//2))]
    if fold:
        # d is even, so the leading coefficient of Q(-X) is q[d].
        high = q[d] * q[d] % mod
        denominator[0] = (denominator[0] - high) % mod
        if k >= z:
            denominator.append(high)
        if len(p) == len(q) and not k & 1:
            high = p[d] * q[d] % mod
            numerator[0] = (numerator[0] - high) % mod
            if k >= z:
                numerator.append(high)
    return numerator, denominator


# Return [X**k] P/Q for coefficients in ascending degree, k >= 0, mod >= 2.
# Require Q[0] invertible modulo mod. P may be empty or longer than Q.
# For d = max(len(P), len(Q)), use O(d) space and O(d**2 log(k+2)) time.
# Pass convolution=fps.convolution for O(M(d) log(k+2)) with the same modulus.
# Alternatively pass ntt=fps to share spectra on large balanced products.
def bostan_mori(P, Q, k, mod=998244353, convolution=None, *, ntt=None):
    if k < 0 or mod < 2 or not Q:
        raise ValueError("Expected k >= 0, mod >= 2 and a nonempty denominator")
    if ntt is not None:
        if ntt.mod != mod or convolution is not None:
            raise ValueError("Pass only one matching convolution engine")
        convolution = ntt.convolution
    scale = pow(Q[0], -1, mod)
    p = [x * scale % mod for x in P[:k+1]]
    q = [x * scale % mod for x in Q[:k+1]]
    while True:
        while p and not p[-1]:
            p.pop()
        while len(q) > 1 and not q[-1]:
            q.pop()
        if q[0] != 1:
            raise ValueError("Incompatible convolution")
        if not p or not k or len(q) == 1:
            return p[k] if k < len(p) else 0
        if ntt is not None and min(len(p), len(q)) >= 128 and len(p) <= 2*len(q):
            pair = _bm_step(p, q, k, mod, ntt)
            if pair is not None:
                p, q = pair
                del pair
                k >>= 1
                continue
        # Q(X)Q(-X) has only even powers and its constant remains one.
        # Select the matching parity of P(X)Q(-X), then halve the index.
        opposite = q.copy()
        for i in range(1, len(q), 2):
            opposite[i] = -q[i] % mod
        p = _bm_product(p, opposite, mod, convolution, k & 1, k+1, 2)
        if k == 1:
            return p[0] if p else 0
        q = _bm_product(q, opposite, mod, convolution, 0, k+1, 2)
        k >>= 1


# For d nonempty initial terms and d coefficients, return a[k] modulo mod.
# Starting at i=d, a[i] = sum(coeff[j] * a[i-1-j] for j in range(d)).
# The index is zero-based. linear_recurrence([0, 1], [1, 1], k) returns F_k.
# Supply convolution=fps.convolution to replace the O(d**2) polynomial products.
# Alternatively pass ntt=fps to enable the shared-transform step.
def linear_recurrence(initial, coeff, k, mod=998244353, convolution=None, *, ntt=None):
    d = len(coeff)
    if not d or len(initial) != d or k < 0 or mod < 2:
        raise ValueError("Expected equal positive lengths, k >= 0 and mod >= 2")
    if ntt is not None and (ntt.mod != mod or convolution is not None):
        raise ValueError("Pass only one matching convolution engine")
    if k < d:
        return initial[k] % mod
    q = [1] + [-x % mod for x in coeff]
    # The order stays d even when the last coefficients vanish.
    while not q[-1]:
        q.pop()
    if len(q) == 1:
        return 0
    multiply = ntt.convolution if ntt is not None else convolution
    p = _bm_product([x % mod for x in initial], q[:d], mod, multiply, 0, d, 1)
    return bostan_mori(p, q, k, mod, convolution, ntt=ntt)
