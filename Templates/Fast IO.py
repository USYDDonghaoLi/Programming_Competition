"""Line-based contest input. Use the same binary reader for numbers and UTF-8 text."""

import sys

read = sys.stdin.buffer.readline
inf = float("inf")


# Read one UTF-8 line without its line ending. Return an empty string at EOF.
def input():
    return read().decode().rstrip("\r\n")


I = input


# Read a single integer on its own line.
def II():
    return int(read())


# Unpack integers from one line using a single-pass iterator.
def MI():
    return map(int, read().split())


# Read one line of whitespace-separated UTF-8 strings.
def LI():
    return read().decode().split()


# Read one line of integers as a list.
def LII():
    return list(map(int, read().split()))


# Read one line of 1-based indices and yield their 0-based equivalents.
def GMI():
    return (int(x) - 1 for x in read().split())


# Read one line of 1-based indices as a list of 0-based indices.
def LGMI():
    return [int(x) - 1 for x in read().split()]


# Optional noninteractive scanner. Iterate over signed decimal integers across
# line boundaries in fixed-size byte chunks. Use a single iterator through EOF.
# Do not mix with line readers on the same stream because it reads ahead.
def scan_ints(source=None, chunk_size=1 << 16):
    if chunk_size <= 0:
        raise ValueError("Expected a positive chunk size")
    fetch = (sys.stdin.buffer if source is None else source).read
    value = state = 0
    sign = 1
    while True:
        block = fetch(chunk_size)
        if not block:
            break
        for c in block:
            if 48 <= c <= 57:
                state = 2
                value = value * 10 + (c - 48)
            elif c <= 32:
                if state == 2:
                    yield sign * value
                    value = state = 0
                    sign = 1
                elif state:
                    raise ValueError("Sign without digits")
            elif not state and (c == 45 or c == 43):
                sign = -1 if c == 45 else 1
                state = 1
            else:
                raise ValueError("Invalid integer input")
    if state == 2:
        yield sign * value
    elif state:
        raise ValueError("Sign without digits")


# Optional batched output. Write one value per line to a text stream without
# keeping the whole output in memory. Pass a generator for large answers.
def write_lines(values, target=None, batch_size=4096):
    if batch_size <= 0:
        raise ValueError("Expected a positive batch size")
    write = (sys.stdout if target is None else target).write
    batch = []
    for value in values:
        batch.append(str(value))
        if len(batch) == batch_size:
            write("\n".join(batch) + "\n")
            batch.clear()
    if batch:
        write("\n".join(batch) + "\n")


# Read and solve one case. The case number starts at zero.
def solve(testcase):
    pass


if __name__ == "__main__":
    # Use range(II()) when the first line gives the number of cases.
    for testcase in range(1):
        solve(testcase)
