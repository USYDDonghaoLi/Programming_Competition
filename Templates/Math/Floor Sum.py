# For n >= 0, m > 0 and signed a, b, return sum((a*i+b)//m for i in range(n)) in O(log m).
def floor_sum(a: int, b: int, m: int, n: int) -> int:
    if m <= 0 or n < 0:
        raise ValueError("Expected m > 0 and n >= 0")
    total = 0
    while True:
        q, a = divmod(a, m)
        total += q * n * (n - 1) // 2
        q, b = divmod(b, m)
        total += q * n
        n, b = divmod(a * n + b, m)
        if not n:
            return total
        a, m = m, a
