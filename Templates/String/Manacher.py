"""Linear palindrome radii. All substring bounds are zero-based and half-open."""


# Use a single separator character. Return (maximum original lengths by center, expanded text).
def manacher(s: str, separator: str = "#") -> tuple:
    if len(separator) != 1:
        raise ValueError("Expected one separator character")
    expanded = separator + separator.join(s) + separator if s else separator
    n = len(expanded)
    radius = [0] * n
    center = right = 0
    for i in range(n):
        r = min(radius[2 * center - i], right - i) if i < right else 0
        while i > r and i + r + 1 < n and expanded[i - r - 1] == expanded[i + r + 1]:
            r += 1
        radius[i] = r
        if i + r > right:
            center, right = i, i + r
    return radius, expanded


# Yield (start, end) for each nonempty palindrome by center in O(n + matches) time.
def palindrome_ranges(s: str):
    for center, length in enumerate(manacher(s)[0]):
        for size in range(length, 0, -2):
            yield (center - size) // 2, (center + size) // 2


# Return (start, end, substring) triples. Copying costs O(n + total output characters).
def find_all_palindromes(s: str) -> list:
    return [(lo, hi, s[lo:hi]) for lo, hi in palindrome_ranges(s)]


# Return the leftmost longest palindrome as (substring, start, end) in O(n).
def longest_palindrome_substring(s: str) -> tuple:
    radii, _ = manacher(s)
    length = max(radii)
    start = (radii.index(length) - length) // 2
    return s[start : start + length], start, start + length


# Count nonempty occurrences, including even lengths and overlaps, in O(n).
def count_palindromic_substrings(s: str) -> int:
    return sum((r + 1) // 2 for r in manacher(s)[0])


# Return the longest odd palindrome length centered at each character in O(n).
def manacher_old_style(string: str) -> list:
    return manacher(string)[0][1::2]
