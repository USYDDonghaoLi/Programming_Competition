"""Static two-dimensional prefix sums with inclusive zero-based rectangles."""


class Presum2D:
    # Build from a rectangular numeric grid in O(n*m) time and space.
    def __init__(self, grid) -> None:
        self.grid = grid
        self.n, self.m = len(grid), len(grid[0]) if grid else 0
        self.ps = [[0] * (self.m + 1)]
        for row in grid:
            if len(row) != self.m:
                raise ValueError("The grid must be rectangular")
            prev = self.ps[-1]
            current = [0]
            total = 0
            for j, value in enumerate(row, 1):
                total += value
                current.append(prev[j] + total)
            self.ps.append(current)

    # Sum rows x1..x2 and columns y1..y2, both endpoints included, in O(1).
    def query(self, x1, y1, x2, y2):
        if not (0 <= x1 <= x2 < self.n and 0 <= y1 <= y2 < self.m):
            raise IndexError("Invalid rectangle")
        top, bottom = self.ps[x1], self.ps[x2 + 1]
        return bottom[y2 + 1] - top[y2 + 1] - bottom[y1] + top[y1]
