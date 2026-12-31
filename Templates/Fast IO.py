"""Line-based contest input. Use the same binary reader for numbers and UTF-8 text."""

import gc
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


_INT_CHUNK = 1 << 16
_LF = ord("\n")


# Finish a long line without consuming bytes from the next line.
# Hold only the unfinished token between blocks, including a split sign.
def _finish_int_line(part, fetch, chunk_size, zero_based):
    values = []
    tail = bytearray()
    while True:
        last = not part or part[-1] == _LF
        cut = len(part)
        if not last:
            while cut and part[cut - 1] not in b" \t\r\n\v\f":
                cut -= 1
            if not cut:
                tail.extend(part)
                part = fetch(chunk_size)
                continue
        block = part[:cut]
        if tail:
            block = bytes(tail) + block
            tail.clear()
        if zero_based:
            values.extend([int(x) - 1 for x in block.split()])
        else:
            values.extend(map(int, block.split()))
        if last:
            return values
        tail.extend(part[cut:])
        part = fetch(chunk_size)


# Read one integer line as a list. Use a binary source, a positive byte limit
# per read and zero_based=True for optional 1-based to 0-based conversion.
def LII(source=None, chunk_size=_INT_CHUNK, *, zero_based=False):
    if chunk_size <= 0:
        raise ValueError("Expected a positive chunk size")
    fetch = read if source is None else source.readline
    part = fetch(chunk_size)
    if not part or part.endswith(b"\n"):
        if zero_based:
            return [int(x) - 1 for x in part.split()]
        return list(map(int, part.split()))
    return _finish_int_line(part, fetch, chunk_size, zero_based)


# Preserve calls using read_int_array(source, chunk_size, zero_based=True).
read_int_array = LII


# Read one line of 1-based indices and yield their 0-based equivalents.
def GMI():
    return (int(x) - 1 for x in read().split())


# Convert 1-based indices in one pass. Use LII with zero_based=True for
# custom sources and block sizes.
def LGMI():
    part = read(_INT_CHUNK)
    if not part or part.endswith(b"\n"):
        return [int(x) - 1 for x in part.split()]
    return _finish_int_line(part, read, _INT_CHUNK, True)


# Advance PyPy's incremental collector once in a memory-sensitive batch.
# Other runtimes collect the youngest generation. No automatic GC policy changes.
def gc_step():
    step = getattr(gc, "collect_step", None)
    if step is None:
        gc.collect(0)
    else:
        step()


# For noninteractive input use next_int = make_int_reader(), then next_int()
# per token. Use this reader alone through EOF because it reads ahead.
# Set gc_interval to a positive token count to advance GC between batches.
def make_int_reader(source=None, chunk_size=1 << 16, *, gc_interval=0):
    if not isinstance(chunk_size, int) or chunk_size < 1:
        raise ValueError("Expected a positive chunk size")
    if not isinstance(gc_interval, int) or gc_interval < 0:
        raise ValueError("Expected a nonnegative GC interval")
    data = bytearray(chunk_size)
    fill = (sys.stdin.buffer if source is None else source).readinto
    start = limit = 0
    remaining = gc_interval

    # Read a signed decimal token even across short reads. Raise EOFError at EOF.
    def next_int():
        nonlocal start, limit, remaining
        if gc_interval:
            if not remaining:
                gc_step()
                remaining = gc_interval
            remaining -= 1
        i = start
        value = -1
        sign = 0
        while True:
            if i == limit:
                limit = fill(data)
                i = 0
                if not limit:
                    start = 0
                    if value >= 0:
                        return -value if sign < 0 else value
                    if sign:
                        raise ValueError("Sign without digits")
                    raise EOFError
            c = data[i]
            i += 1
            if 48 <= c <= 57:
                value = c - 48 if value < 0 else value * 10 + c - 48
            elif c <= 32:
                if value >= 0:
                    start = i
                    return -value if sign < 0 else value
                if sign:
                    raise ValueError("Sign without digits")
            elif value < 0 and not sign and c in (43, 45):
                sign = -1 if c == 45 else 1
            else:
                raise ValueError("Invalid integer input")

    return next_int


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


# Write integer answers in batches. Call once on an iterable or a generator.
# Format one batch at a time so a large answer list need not be materialized.
def write_ints(values, target=None, batch_size=4096, *, sep=" ", end="\n"):
    if batch_size < 1:
        raise ValueError("Expected a positive batch size")
    write = (sys.stdout if target is None else target).write
    batch = []
    first = True
    for x in values:
        batch.append(str(x))
        if len(batch) == batch_size:
            if not first:
                write(sep)
            write(sep.join(batch))
            first = False
            batch.clear()
    if batch:
        if not first:
            write(sep)
        write(sep.join(batch))
    write(end)


# Read and solve one case. The case number starts at zero.
def solve(testcase):
    pass


if __name__ == "__main__":
    # Use range(II()) when the first line gives the number of cases.
    for testcase in range(1):
        solve(testcase)
