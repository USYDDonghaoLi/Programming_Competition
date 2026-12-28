# For b > 0 return (gcd(a, b), x) with a*x = gcd(a, b) mod b and 0 <= x < b/gcd.
def inv_gcd(a, b):
    assert b > 0
    s, t = b, a % b
    x, y = 0, 1
    while t:
        q, rem = divmod(s, t)
        s, t = t, rem
        x, y = y, x - q * y
    return s, x % (b // s)


# For m > 0 and gcd(x, m) = 1 return the least nonnegative inverse in O(log m).
def inv_mod(x, m):
    assert m > 0
    return pow(x, -1, m)


# For equal-length residues r and positive moduli m, solve x = r[i] mod m[i].
# Return (least nonnegative solution, lcm), or (0, 0) if inconsistent.
def crt(r, m):
    assert len(r) == len(m)
    r0, m0 = 0, 1
    for r1, m1 in zip(r, m):
        assert m1 >= 1
        r1 %= m1
        if m0 < m1:
            r0, r1 = r1, r0
            m0, m1 = m1, m0
        if m0 % m1 == 0:
            if r0 % m1 != r1:
                return 0, 0
            continue
        g, inverse = inv_gcd(m0, m1)
        delta = r1 - r0
        if delta % g:
            return 0, 0
        factor = m1 // g
        r0 += (delta // g * inverse % factor) * m0
        m0 *= factor
    return r0, m0


# For n >= 0, m > 0 and signed integers a, b, sum (a*i+b)//m over 0 <= i < n in O(log m).
def floor_sum(n, m, a, b):
    assert n >= 0 and m > 0
    total = 0
    while True:
        q, a = divmod(a, m)
        total += n * (n - 1) // 2 * q
        q, b = divmod(b, m)
        total += n * q
        n, b = divmod(a * n + b, m)
        if n == 0:
            return total
        m, a = a, m
