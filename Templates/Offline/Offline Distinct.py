"""Static distinct counts by a right-endpoint sweep and a Fenwick tree."""


# Pass a sequence of hashable values and zero-based [left, right) ranges.
# Return distinct counts in query order, including 0 for empty ranges.
# Expected O((n+q) log(n+2)) time and O(n+q) space. No sorting is required.
def offline_distinct(values, queries):
    n = len(values)
    # Bucket query IDs by right endpoint using linked lists in flat arrays.
    head = []
    previous = []
    lefts = []
    for i, (left, right) in enumerate(queries):
        if not 0 <= left <= right <= n:
            raise IndexError("Invalid half-open query")
        if right >= len(head):
            head.extend([-1] * (right + 1 - len(head)))
        previous.append(head[right])
        head[right] = i
        lefts.append(left)

    answer = [0] * len(lefts)
    limit = len(head) - 1
    if limit <= 0:
        return answer
    tree = [0] * (limit + 1)
    last = {}
    # A position gets one marker exactly when a later copy supersedes it.
    for right, value in enumerate(values, 1):
        pos = last.get(value)
        if pos is not None:
            while pos <= limit:
                tree[pos] += 1
                pos += pos & -pos
        last[value] = right

        i = head[right]
        while i != -1:
            # Unmarked positions in the first l are distinct keys absent from [l,r).
            pos = lefts[i]
            count = len(last) - pos
            while pos:
                count += tree[pos]
                pos &= pos - 1
            answer[i] = count
            i = previous[i]
        if right == limit:
            break
    return answer
