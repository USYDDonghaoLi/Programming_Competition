# Pass two axis-aligned (x1, y1, x2, y2) boxes with corners in either order.
# Return intersection area / union area in O(1), or 0.0 for zero union. Inputs are unchanged.
def IoU(box1, box2) -> float:
    x1, y1, x2, y2 = box1
    x3, y3, x4, y4 = box2
    x1, x2 = sorted((x1, x2))
    y1, y2 = sorted((y1, y2))
    x3, x4 = sorted((x3, x4))
    y3, y4 = sorted((y3, y4))
    width = max(0, min(x2, x4) - max(x1, x3))
    height = max(0, min(y2, y4) - max(y1, y3))
    intersection = width * height
    union = (x2 - x1) * (y2 - y1) + (x4 - x3) * (y4 - y3) - intersection
    return intersection / union if union else 0.0
