"""Ordered numeric set with sums by sorted position modulo 5.

Updates take amortized O(log n). A single subtree rebuild can take O(n).
"""

ALPHA = 0.75


class ScapegoatTree:
    # Create an empty set, or one containing key when deleted=False.
    def __init__(self, key=0, deleted=True):
        self.left = self.right = None
        self.siz = int(not deleted)
        self._nodes = 1
        self.sm = [0 if deleted else key, 0, 0, 0, 0]
        self.key = key
        self.deleted = deleted

    # Insert numeric x and return True if it was absent.
    def add(self, x):
        if self.siz == 0 or x == self.key:
            if not self.deleted:
                return False
            self.key = x
            self.deleted = False
        elif x < self.key:
            if self.left is None:
                self.left = ScapegoatTree(x, False)
            elif not self.left.add(x):
                return False
        else:
            if self.right is None:
                self.right = ScapegoatTree(x, False)
            elif not self.right.add(x):
                return False
        self.__maintain()
        if self.__unbalanced():
            self.__rebuild()
        return True

    # Remove numeric x and return True only if it was present.
    def discard(self, x):
        if x == self.key:
            if self.deleted:
                return False
            self.deleted = True
        elif x < self.key:
            if self.left is None or not self.left.discard(x):
                return False
            if self.left.siz == 0:
                self.left = None
        else:
            if self.right is None or not self.right.discard(x):
                return False
            if self.right.siz == 0:
                self.right = None
        self.__maintain()
        if self.siz and self.__unbalanced():
            self.__rebuild()
        return True

    # For 0 <= i < 5, return the sum at zero-based sorted positions i, i+5, ... in O(1).
    def sum(self, i):
        return self.sm[i]

    # After a change, recompute physical size, live size and the five rank sums.
    def __maintain(self):
        self._nodes = 1
        count = 0
        if self.left is not None:
            count = self.left.siz
            self._nodes += self.left._nodes
            self.sm = self.left.sm.copy()
        else:
            self.sm = [0] * 5
        if not self.deleted:
            self.sm[count % 5] += self.key
            count += 1
        if self.right is not None:
            for i, total in enumerate(self.right.sm):
                self.sm[(count + i) % 5] += total
            count += self.right.siz
            self._nodes += self.right._nodes
        self.siz = count

    # After maintenance, check for too many tombstones or a heavy child.
    def __unbalanced(self):
        if self.siz * 2 < self._nodes:
            return True
        limit = self._nodes * ALPHA
        return (self.left is not None and self.left._nodes > limit) or (
            self.right is not None and self.right._nodes > limit
        )

    # Rebuild a nonempty subtree in place so external references to its root stay valid.
    def __rebuild(self):
        values = []

        # Collect live keys from an optional subtree in increasing order.
        def dfs(node):
            if node is None:
                return
            dfs(node.left)
            if not node.deleted:
                values.append(node.key)
            dfs(node.right)

        # Build a balanced subtree from values[left:right] without copying the slice.
        def build(left, right):
            if left >= right:
                return None
            mid = (left + right) // 2
            node = ScapegoatTree(values[mid], False)
            node.left = build(left, mid)
            node.right = build(mid + 1, right)
            node.__maintain()
            return node

        dfs(self)
        root = build(0, len(values))
        self.key, self.deleted = root.key, False
        self.left, self.right = root.left, root.right
        self._nodes, self.sm = root._nodes, root.sm
