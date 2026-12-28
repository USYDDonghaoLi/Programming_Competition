"""Dense matrices with zero-based indices. Modular elimination needs a prime modulus."""

from sys import float_info, maxsize


class Matrix:
    # Allocate an n by m zero matrix, optionally reducing arithmetic modulo a positive mod.
    def __init__(self, n, m, mod=None):
        if n < 0 or m < 0:
            raise ValueError("Matrix dimensions must be nonnegative")
        self.n = n
        self.m = m
        self.mat = [[0] * self.m for _ in range(self.n)]
        if mod is not None and mod <= 0:
            raise ValueError("Expected a positive modulus")
        self.mod = mod

    # Copy an n by m nested sequence into this matrix and return self.
    def build(self, mat):
        if len(mat) != self.n or any(len(row) != self.m for row in mat):
            raise ValueError("Matrix dimensions must agree")
        self.mat = [list(row) for row in mat]
        return self

    # Select a positive modulus or None for subsequent arithmetic. Return self.
    def set_mod(self, mod):
        if mod is not None and mod <= 0:
            raise ValueError("Expected a positive modulus")
        self.mod = mod
        return self

    # Return a matrix with independent rows in O(n*m).
    def copy(self):
        return Matrix(self.n, self.m, self.mod).build(self.mat)

    # Return an m by n matrix with rows and columns exchanged in O(n*m).
    def transpose(self):
        new_mat = Matrix(self.m, self.n, self.mod)
        for i in range(self.n):
            for j in range(self.m):
                new_mat.mat[j][i] = self.mat[i][j]
        return new_mat

    # Read a cell using matrix[row, col] with zero-based indices.
    def __getitem__(self, index):
        row, col = index
        return self.mat[row][col]

    # Store a scalar at matrix[row, col] without reducing it.
    def __setitem__(self, index, value):
        row, col = index
        self.mat[row][col] = value

    # Iterate over the scalar entries in row-major order.
    def __iter__(self):
        for i in range(self.n):
            for j in range(self.m):
                yield self.mat[i][j]

    # Reset to a diagonal matrix with ones up to inclusive index lim. Return self.
    def build_identity(self, lim):
        if not -1 <= lim < min(self.n, self.m):
            raise ValueError("Invalid last diagonal index")
        one = 1 if self.mod != 1 else 0
        for i, row in enumerate(self.mat):
            row[:] = [0] * self.m
            if i <= lim:
                row[i] = one
        return self

    # Bound integer products for delayed modular reduction. Zero disables batching.
    # Keep the original accumulation order for floats and custom scalar types.
    def _batch_size(self, other):
        mod = self.mod
        if type(mod) is not int or mod > maxsize or self.m < 2 or not self.n or not other.m:
            return 0
        bound = 1
        for matrix in (self.mat, other.mat):
            largest = 0
            for row in matrix:
                for x in row:
                    if type(x) is not int:
                        return 0
                    if abs(x) > largest:
                        largest = abs(x)
            bound *= largest
        if not bound:
            return 0
        # A previously reduced cell can already contain mod - 1.
        block = max(1, (maxsize - (mod - 1)) // bound)
        return block if block < self.m else 0

    # Multiply n by m and m by k matrices in O(n*m*k) using the left modulus.
    def __mul__(self, other):
        if self.m != other.n:
            raise ValueError("Matrix dimensions must agree")
        result = Matrix(self.n, other.m, self.mod)
        mod = self.mod
        block = self._batch_size(other) if mod is not None else 0
        for row, out in zip(self.mat, result.mat):
            remaining = block
            for factor, source in zip(row, other.mat):
                if factor:
                    for j, value in enumerate(source):
                        out[j] += factor * value
                    if block:
                        remaining -= 1
                        if not remaining:
                            for j, value in enumerate(out):
                                out[j] = value % mod
                            remaining = block
            if mod is not None and (not block or remaining != block):
                for j, value in enumerate(out):
                    out[j] = value % mod
        return result

    # Multiply integer matrices with a positive left modulus. Pre-normalize both
    # inputs and tile the inner and column dimensions. Tune block_size for dense
    # products. Use the normal * operator for sparse rows, floats or exact arithmetic.
    def multiply_blocked(self, other, block_size=32):
        if self.m != other.n:
            raise ValueError("Matrix dimensions must agree")
        if type(block_size) is not int or block_size < 1:
            raise ValueError("Expected a positive integer tile size")
        mod = self.mod
        if type(mod) is not int:
            raise ValueError("Blocked multiplication requires an integer modulus")
        out = Matrix(self.n, other.m, mod)
        if mod == 1 or not self.n or not self.m or not other.m:
            return out
        half = mod // 2

        # Center both factors to allow longer runs of word-sized products.
        def normalized(rows):
            result = []
            for row in rows:
                if not all(isinstance(x, int) for x in row):
                    raise TypeError("Expected integer entries")
                result.append([(x + half) % mod - half for x in row])
            return result

        a = normalized(self.mat)
        b = a if self is other else normalized(other.mat)
        step = min(block_size, max(1, (maxsize - mod + 1) // (half * half)))
        for start in range(0, self.m, step):
            end = min(self.m, start + step)
            for col in range(0, other.m, block_size):
                limit = min(other.m, col + block_size)
                for i in range(self.n):
                    row, dst = a[i], out.mat[i]
                    for k in range(start, end):
                        factor = row[k]
                        if factor:
                            source = b[k]
                            for j in range(col, limit):
                                dst[j] += factor * source[j]
                    for j in range(col, limit):
                        dst[j] %= mod
        return out

    # Add equal-shaped matrices in O(n*m) using the left modulus.
    def __add__(self, other):
        assert self.n == other.n and self.m == other.m, "Matrix dimensions must agree"
        result = Matrix(self.n, self.m, self.mod)

        if self.mod:
            for i in range(self.n):
                for j in range(self.m):
                    result.mat[i][j] = (self.mat[i][j] + other.mat[i][j]) % self.mod
        else:
            for i in range(self.n):
                for j in range(self.m):
                    result.mat[i][j] = self.mat[i][j] + other.mat[i][j]

        return result

    # Subtract equal-shaped matrices in O(n*m) using the left modulus.
    def __sub__(self, other):
        assert self.n == other.n and self.m == other.m, "Matrix dimensions must agree"
        result = Matrix(self.n, self.m, self.mod)

        if self.mod:
            for i in range(self.n):
                for j in range(self.m):
                    result.mat[i][j] = (self.mat[i][j] - other.mat[i][j]) % self.mod
        else:
            for i in range(self.n):
                for j in range(self.m):
                    result.mat[i][j] = self.mat[i][j] - other.mat[i][j]

        return result

    # For a square matrix and b >= 0, return its bth power in O(n^3 log(b+1)).
    # Set block_size to a positive integer to opt into tiled modular multiplication.
    def matrix_power(self, b, *, block_size=None):
        if self.n != self.m or b < 0:
            raise ValueError("Expected a square matrix and nonnegative exponent")
        if block_size is not None and (type(block_size) is not int or block_size <= 0 or type(self.mod) is not int):
            raise ValueError("Blocked power requires a positive tile size and an integer modulus")
        res = Matrix(self.n, self.n, self.mod).build_identity(self.n - 1)
        a = self
        while b:
            if b & 1:
                res = res * a if block_size is None else res.multiply_blocked(a, block_size)
            b >>= 1
            if b:
                a = a * a if block_size is None else a.multiply_blocked(a, block_size)
        return res

    # Reduce an n by n+1 augmented list in place in O(n^3). Return the unique solution, 1 for infinitely many or 2 for none.
    @staticmethod
    def gauss_float(n, a):
        # Scale the tolerance to each column and propagate a row-wise RHS bound.
        eps = n * float_info.epsilon
        tol = [eps * max(abs(row[j]) for row in a) for j in range(n)]
        rhs = [abs(row[n]) for row in a]
        r = 0
        for c in range(n):
            cur = r
            for j in range(r + 1, n):
                if abs(a[j][c]) > abs(a[cur][c]):
                    cur = j
            if abs(a[cur][c]) <= tol[c]:
                continue
            a[r], a[cur] = a[cur], a[r]
            rhs[r], rhs[cur] = rhs[cur], rhs[r]
            rhs[r] /= abs(a[r][c])
            for i in range(n, c - 1, -1):
                a[r][i] /= a[r][c]
            for i in range(r + 1, n):
                # A small multiplier can still make a large change to the RHS.
                if a[i][c]:
                    rhs[i] += abs(a[i][c]) * rhs[r]
                    for j in range(n, c - 1, -1):
                        a[i][j] -= a[r][j] * a[i][c]
            r += 1
        if r < n:
            for i in range(r, n):
                if abs(a[i][n]) > eps * rhs[i]:
                    return 2
            return 1

        for i in range(n - 1, -1, -1):
            for j in range(i + 1, n):
                a[i][n] -= a[i][j] * a[j][n]

        return [a[i][-1] for i in range(n)]

    # With a prime modulus, reduce [A | B] in place to [I | inv(A)*B] for n by n A. Return False if singular.
    def gauss_jordan_mod(self, n):
        mod = self.mod
        if mod is None or mod < 2 or self.n != n or self.m < n:
            raise ValueError("Expected a prime modulus and an n-row augmented matrix")
        for i in range(n):
            pivot = next((j for j in range(i, n) if self.mat[j][i] % mod), None)
            if pivot is None:
                return False
            self.mat[i], self.mat[pivot] = self.mat[pivot], self.mat[i]
            row = self.mat[i]
            inv = pow(row[i], -1, mod)
            for j in range(i, self.m):
                row[j] = row[j] * inv % mod
            for k, other in enumerate(self.mat):
                if k != i:
                    factor = other[i] % mod
                    for j in range(i, self.m):
                        other[j] = (other[j] - factor * row[j]) % mod
        return True

    # For a square n by n matrix modulo a prime, return its inverse in O(n^3) or raise ValueError.
    def get_inverse_mod(self, n):
        if self.n != n or self.m != n:
            raise ValueError("Expected a square n by n matrix")
        extended_matrix = [
            row[:] + [1 if i == j else 0 for j in range(self.n)] for i, row in enumerate(self.mat)
        ]
        aug_matrix = Matrix(n, 2 * n, self.mod)
        aug_matrix.mat = extended_matrix
        if aug_matrix.gauss_jordan_mod(n):
            inv_mat = Matrix(n, n, self.mod)
            for i in range(n):
                for j in range(n):
                    inv_mat.mat[i][j] = aug_matrix.mat[i][j + n]
            return inv_mat
        else:
            raise ValueError("Matrix is singular and cannot be inverted")

    # For a square matrix return its approximate determinant by partial pivoting in O(n^3).
    def determinant_float(self):
        assert self.n == self.m, "Matrix must be square"
        n = self.n
        mat_copy = [row[:] for row in self.mat]
        det = 1.0

        for i in range(n):
            pivot = i
            for j in range(i + 1, n):
                if abs(mat_copy[j][i]) > abs(mat_copy[pivot][i]):
                    pivot = j
            if mat_copy[pivot][i] == 0:
                return 0
            if i != pivot:
                mat_copy[i], mat_copy[pivot] = mat_copy[pivot], mat_copy[i]
                det = -det
            det *= mat_copy[i][i]
            for j in range(i + 1, n):
                factor = mat_copy[j][i] / mat_copy[i][i]
                for k in range(i, n):
                    mat_copy[j][k] -= factor * mat_copy[i][k]
        return det

    # For a square matrix and prime modulus return the determinant in O(n^3) field operations.
    def determinant_mod(self):
        assert self.n == self.m, "Matrix must be square"
        assert self.mod is not None, "mod must be set"
        n = self.n
        mat_copy = [row[:] for row in self.mat]
        det = 1

        for i in range(n):
            pivot = i
            for j in range(i + 1, n):
                if mat_copy[j][i] % self.mod != 0:
                    pivot = j
                    break
            if mat_copy[pivot][i] % self.mod == 0:
                return 0
            if i != pivot:
                mat_copy[i], mat_copy[pivot] = mat_copy[pivot], mat_copy[i]
                det = -det % self.mod
            det = det * mat_copy[i][i] % self.mod
            inv = pow(mat_copy[i][i], self.mod - 2, self.mod)
            for j in range(i + 1, n):
                factor = mat_copy[j][i] * inv % self.mod
                for k in range(i, n):
                    mat_copy[j][k] = (
                        mat_copy[j][k] - factor * mat_copy[i][k] % self.mod
                    ) % self.mod
        return det % self.mod

    # Return the determinant of a square integer matrix modulo any positive modulus in O(n^3 log(mod+1)).
    def determinant_general_mod(self):
        mod = self.mod
        if self.n != self.m or mod is None:
            raise ValueError("Expected a square matrix and a positive modulus")
        a = [[v % mod for v in row] for row in self.mat]
        det = 1
        for c in range(self.n):
            for r in range(c + 1, self.n):
                while a[r][c]:
                    # Euclidean row elimination uses no modular inverses.
                    q = a[c][c] // a[r][c]
                    for j in range(c, self.n):
                        a[c][j] = (a[c][j] - q * a[r][j]) % mod
                    a[c], a[r] = a[r], a[c]
                    det = -det
            if not a[c][c]:
                return 0
            det = det * a[c][c] % mod
        return det % mod

    # Format the entries with spaces between columns and newlines between rows.
    def __str__(self):
        res = []
        for i in range(self.n):
            res.append(" ".join(map(str, self.mat[i])))
        return "\n".join(res)
