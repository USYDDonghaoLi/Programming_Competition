"""Dynamic sequence with zero-based indices and half-open ranges.

Construction and iteration take O(n). Searches, splits and merges take
expected O(log n), worst-case O(n), with O(1) callbacks. Traversals are iterative.
Default operations are numeric sum and addition. For custom associative folds,
supply op and e. Optional lazy actions must distribute over the fold and commute
with reversal. Use pure callbacks and represent each element as a singleton fold.
"""

from random import Random


class _TreapNode:
    __slots__ = ("value", "priority", "left", "right", "size", "total", "lazy", "rev")

    # Create a one-element subtree from a numeric value and random heap priority.
    def __init__(self, value, priority):
        self.value = self.total = value
        self.priority = priority
        self.left = self.right = None
        self.size = 1
        self.lazy = 0
        self.rev = False

    # Recompute length and sum after changing children with all local tags pushed.
    def pull(self):
        self.size = 1
        self.total = self.value
        if self.left is not None:
            self.size += self.left.size
            self.total += self.left.total
        if self.right is not None:
            self.size += self.right.size
            self.total += self.right.total

    # Add delta to this entire subtree in O(1), deferring child updates.
    def apply_add(self, delta):
        self.value += delta
        self.total += delta * self.size
        self.lazy += delta

    # Reverse the subtree in O(1), deferring reversals inside its children.
    def apply_reverse(self):
        self.left, self.right = self.right, self.left
        self.rev = not self.rev

    # Propagate pending changes before descending into or detaching children.
    def push(self):
        if self.rev:
            if self.left is not None:
                self.left.apply_reverse()
            if self.right is not None:
                self.right.apply_reverse()
            self.rev = False
        if self.lazy:
            if self.left is not None:
                self.left.apply_add(self.lazy)
            if self.right is not None:
                self.right.apply_add(self.lazy)
            self.lazy = 0


_TREAP_NO_TAG = object()


class _FoldNode(_TreapNode):
    __slots__ = ("ops", "backward")

    # Create a singleton with forward and backward folds and no pending action.
    def __init__(self, value, priority, ops):
        super().__init__(value, priority)
        self.ops = ops
        self.backward = value
        self.lazy = _TREAP_NO_TAG

    # Rebuild both orders after reconnecting children. The operation need not commute.
    def pull(self):
        op = self.ops[0]
        self.size = 1
        self.total = self.backward = self.value
        if self.left is not None:
            self.size += self.left.size
            self.total = op(self.left.total, self.total)
            self.backward = op(self.backward, self.left.backward)
        if self.right is not None:
            self.size += self.right.size
            self.total = op(self.total, self.right.total)
            self.backward = op(self.right.backward, self.backward)

    # Apply one uniform action to every entry, storing newer tags on the left.
    def apply_tag(self, tag):
        _, mapping, composition = self.ops
        self.value = mapping(tag, self.value, 1)
        self.total = mapping(tag, self.total, self.size)
        self.backward = mapping(tag, self.backward, self.size)
        self.lazy = tag if self.lazy is _TREAP_NO_TAG else composition(tag, self.lazy)

    # Swap the two folds and defer reversing the children in O(1).
    def apply_reverse(self):
        super().apply_reverse()
        self.total, self.backward = self.backward, self.total

    # Propagate reversal and uniform tags before partial access.
    def push(self):
        if self.rev:
            if self.left is not None:
                self.left.apply_reverse()
            if self.right is not None:
                self.right.apply_reverse()
            self.rev = False
        if self.lazy is not _TREAP_NO_TAG:
            if self.left is not None:
                self.left.apply_tag(self.lazy)
            if self.right is not None:
                self.right.apply_tag(self.lazy)
            self.lazy = _TREAP_NO_TAG


class ImplicitTreap:
    __slots__ = ("_root", "_rng", "_ops", "_e")

    # Build in O(n). For custom folds pass op and its identity e. Lazy updates require
    # mapping(tag, fold, length) and composition(new, old), applying old before new.
    def __init__(self, values=(), seed=None, *, op=None, e=None, mapping=None, composition=None):
        if (mapping is None) != (composition is None) or (mapping is not None and op is None):
            raise ValueError("Custom lazy updates require op, mapping and composition")
        self._ops = None if op is None else (op, mapping, composition)
        self._e = 0 if op is None else e
        self._rng = Random(seed)
        stack = []
        for value in values:
            node = self._make(value)
            while stack and stack[-1].priority < node.priority:
                node.left = stack.pop()
                node.left.pull()
            if stack:
                stack[-1].right = node
            stack.append(node)
        for node in reversed(stack):
            node.pull()
        self._root = stack[0] if stack else None

    # Create an entry using the selected numeric or custom fold implementation.
    def _make(self, value):
        priority = self._rng.getrandbits(64)
        if self._ops is None:
            return _TreapNode(value, priority)
        return _FoldNode(value, priority, self._ops)

    # Return the current number of elements in O(1).
    def __len__(self):
        return self._root.size if self._root is not None else 0

    # Yield the sequence in order in O(n). Do not modify the treap during iteration.
    def __iter__(self):
        stack = []
        node = self._root
        while stack or node is not None:
            while node is not None:
                node.push()
                stack.append(node)
                node = node.left
            node = stack.pop()
            yield node.value
            node = node.right

    # Convert a valid Python integer index to a zero-based position.
    def _index(self, index):
        n = len(self)
        if index < 0:
            index += n
        if not 0 <= index < n:
            raise IndexError("Treap index out of range")
        return index

    # Read an item by index in expected O(log n). Negative indices count from the end.
    def __getitem__(self, index):
        index = self._index(index)
        node = self._root
        while node is not None:
            node.push()
            size = node.left.size if node.left is not None else 0
            if index == size:
                return node.value
            if index < size:
                node = node.left
            else:
                index -= size + 1
                node = node.right

    # Split a root destructively after count items, where 0 <= count <= subtree size.
    @staticmethod
    def _split(root, count):
        left_path, right_path = [], []
        while root is not None:
            root.push()
            size = root.left.size if root.left is not None else 0
            if count <= size:
                right_path.append(root)
                root = root.left
            else:
                left_path.append(root)
                count -= size + 1
                root = root.right
        left = right = None
        for node in reversed(left_path):
            node.right = left
            node.pull()
            left = node
        for node in reversed(right_path):
            node.left = right
            node.pull()
            right = node
        return left, right

    # Concatenate disjoint left and right sequences destructively and return their root.
    @staticmethod
    def _merge(left, right):
        path = []
        while left is not None and right is not None:
            if left.priority >= right.priority:
                left.push()
                path.append((left, True))
                left = left.right
            else:
                right.push()
                path.append((right, False))
                right = right.left
        root = left if left is not None else right
        for node, attach_right in reversed(path):
            if attach_right:
                node.right = root
            else:
                node.left = root
            node.pull()
            root = node
        return root

    # Insert one value before 0 <= index <= len(self). Use len(self) to append.
    def insert(self, index, value):
        if not 0 <= index <= len(self):
            raise IndexError("Invalid insertion position")
        node = self._make(value)
        left, right = self._split(self._root, index)
        self._root = self._merge(self._merge(left, node), right)

    # Remove and return the item at a valid Python index, defaulting to the last item.
    def pop(self, index=-1):
        index = self._index(index)
        left, tail = self._split(self._root, index)
        item, right = self._split(tail, 1)
        self._root = self._merge(left, right)
        return item.value

    # Check 0 <= left <= right <= len(self) before any destructive range operation.
    def _check_range(self, left, right):
        if not 0 <= left <= right <= len(self):
            raise IndexError("Invalid half-open range")

    # Delete [left, right), or one item at left if right is omitted. Freeing k nodes costs O(k).
    def delete(self, left, right=None):
        if right is None:
            right = left + 1
        self._check_range(left, right)
        if left == right:
            return
        before, tail = self._split(self._root, left)
        removed, after = self._split(tail, right - left)
        self._root = self._merge(before, after)

    # Reverse [left, right) in place in expected O(log n).
    def reverse(self, left, right):
        self._check_range(left, right)
        if right - left < 2:
            return
        before, tail = self._split(self._root, left)
        middle, after = self._split(tail, right - left)
        middle.apply_reverse()
        self._root = self._merge(self._merge(before, middle), after)

    # In numeric mode add delta to each element of [left, right) in expected O(log n).
    def range_add(self, left, right, delta):
        if self._ops is not None:
            raise TypeError("Use apply() with a custom action")
        self._check_range(left, right)
        if left == right:
            return
        before, tail = self._split(self._root, left)
        middle, after = self._split(tail, right - left)
        middle.apply_add(delta)
        self._root = self._merge(self._merge(before, middle), after)

    # Return the sum of the first count elements for 0 <= count <= len(self).
    def _prefix(self, count):
        total = 0
        node = self._root
        while count:
            if count == node.size:
                return total + node.total
            node.push()
            size = node.left.size if node.left is not None else 0
            if count <= size:
                node = node.left
            else:
                if node.left is not None:
                    total += node.left.total
                total += node.value
                count -= size + 1
                node = node.right
        return total

    # In numeric mode return the sum over [left, right) in expected O(log n).
    def range_sum(self, left, right):
        if self._ops is not None:
            raise TypeError("Use prod() with a custom fold")
        self._check_range(left, right)
        return self._prefix(right) - self._prefix(left)

    # Apply a uniform tag to [left, right) in expected O(log n). Numeric tags add by default.
    def apply(self, left, right, tag):
        if self._ops is None:
            self.range_add(left, right, tag)
            return
        if self._ops[1] is None:
            raise TypeError("Supply mapping and composition to enable lazy updates")
        self._check_range(left, right)
        if left == right:
            return
        before, tail = self._split(self._root, left)
        middle, after = self._split(tail, right - left)
        middle.apply_tag(tag)
        self._root = self._merge(self._merge(before, middle), after)

    # Fold [left, right) along its two boundary paths. Whole subtrees already
    # store both orders, so reading a range needs no splits or merges.
    def _fold(self, left, right, backward):
        if self._ops is None:
            return self.range_sum(left, right)
        self._check_range(left, right)
        if left == right:
            return self._e
        op = self._ops[0]
        root = self._root
        while True:
            if left == 0 and right == root.size:
                return root.backward if backward else root.total
            root.push()
            pivot = root.left.size if root.left is not None else 0
            if right <= pivot:
                root = root.left
            elif left > pivot:
                left -= pivot + 1
                right -= pivot + 1
                root = root.right
            else:
                break

        # Prepend the selected suffix of the left subtree, closest part first.
        result = root.value
        node = root.left
        count = pivot - left
        while count:
            if count == node.size:
                result = op(result, node.backward) if backward else op(node.total, result)
                break
            node.push()
            size = node.right.size if node.right is not None else 0
            if count <= size:
                node = node.right
            else:
                if size:
                    result = op(result, node.right.backward) if backward else op(node.right.total, result)
                result = op(result, node.value) if backward else op(node.value, result)
                count -= size + 1
                node = node.left

        # Append the selected prefix of the right subtree, reversing both
        # the order of the pieces and the fold of each piece when requested.
        node = root.right
        count = right - pivot - 1
        while count:
            if count == node.size:
                result = op(node.backward, result) if backward else op(result, node.total)
                break
            node.push()
            size = node.left.size if node.left is not None else 0
            if count <= size:
                node = node.left
            else:
                if size:
                    result = op(node.left.backward, result) if backward else op(result, node.left.total)
                result = op(node.value, result) if backward else op(result, node.value)
                count -= size + 1
                node = node.right
        return result

    # Fold [left, right) from left to right in expected O(log n). Empty ranges return e.
    def prod(self, left, right):
        return self._fold(left, right, False)

    # Fold [left, right) from right to left in expected O(log n), preserving its order.
    def reverse_prod(self, left, right):
        return self._fold(left, right, True)
