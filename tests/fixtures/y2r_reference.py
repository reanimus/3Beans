"""Independent Y2R digest oracle; run manually when reviewing test vectors.

Uses rational color coefficients and matrix rotation, rather than the core's
fixed-point operations, FIFO layout, or offset permutation. GBATEK describes
register scales/packing; libctru y2r.h documents the 0.75 conversion bias and
per-strip rotation. These are reference-derived expectations, not console dumps.
"""
from fractions import Fraction

Y = (0, 1, 63, 64, 127, 128, 254, 255)


def color(x, row, subsampled):
    yy = Y[(x + 3 * row) % 8]
    cy = row // 2 if subsampled else row
    u = (x // 2 * 37 + cy * 43 + 31) % 256
    v = (x // 2 * 53 + cy * 19 + 197) % 256
    def channel(product, offset):
        value = Fraction(product, 256) + Fraction(offset, 32) + Fraction(3, 4)
        return min(255, max(0, value.numerator // value.denominator))
    return (channel(yy * 256 + v * 358, -5743),
            channel(yy * 256 - v * 183 - u * 88, 4334),
            channel(yy * 256 + u * 454, -7259))


def zorder(tile):
    if len(tile) == 1:
        return tile[0]
    half = len(tile) // 2
    result = []
    for row in (0, half):
        for col in (0, half):
            result += zorder([line[col:col + half] for line in tile[row:row + half]])
    return result


def output(width, height, subsampled, fmt, rotation=0, tiled=False):
    result = bytearray()
    for row in range(0, height, 8):
        grid = [[color(x, y, subsampled) for x in range(width)]
                for y in range(row, min(row + 8, height))]
        for _ in range(rotation):
            grid = [list(line) for line in zip(*grid[::-1])]
        pixels = []
        if tiled:
            for y in range(0, len(grid), 8):
                for x in range(0, len(grid[0]), 8):
                    pixels += zorder([line[x:x + 8] for line in grid[y:y + 8]])
        else:
            pixels = [pixel for line in grid for pixel in line]
        for r, g, b in pixels:
            if fmt == 0:
                result.extend((0xA6, b, g, r))
            elif fmt == 1:
                result.extend((b, g, r))
            else:
                value = ((r // 8) << 11) | (((g // 8) << 6) | ((b // 8) << 1) | 1
                         if fmt == 2 else ((g // 4) << 5) | (b // 8))
                result.extend(value.to_bytes(2, 'little'))
    return result


def digest(subsampled):
    value = 0xCBF29CE484222325
    def append(data):
        nonlocal value
        for byte in data:
            value = ((value ^ byte) * 0x100000001B3) % (1 << 64)
    for fmt in range(4):
        for rotation in range(4):
            for tiled in (False, True):
                append(output(16, 16, subsampled, fmt, rotation, tiled))
    for width, height in ((8, 1), (8, 2), (16, 7), (16, 9), (24, 12),
                          (8, 17), (8, 1023), (1016, 8), (1024, 8)):
        for fmt in range(4):
            append(output(width, height, subsampled, fmt))
    for height in (2, 12):
        for fmt in range(4):
            for rotation in (1, 2, 3):
                append(output(16, height, subsampled, fmt, rotation))
    return value


if __name__ == '__main__':
    for name, subsampled in (('422 (formats 0/2/4)', False), ('420 (formats 1/3)', True)):
        print(f'{name}: 0x{digest(subsampled):016X}')
