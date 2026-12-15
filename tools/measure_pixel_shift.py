#!/usr/bin/env python3
"""Measure relative frame displacement in 14-bit packed Nikon NEFs."""
import argparse
import json
import struct
import sys
from pathlib import Path

import numpy as np


def nef_raw_layout(data):
    root = struct.unpack_from("<I", data, 4)[0]
    entries = struct.unpack_from("<H", data, root)[0]
    subifds = None
    for index in range(entries):
        tag, kind, count, value = struct.unpack_from("<HHII", data, root + 2 + 12 * index)
        if tag == 0x14A:
            subifds = struct.unpack_from(f"<{count}I", data, value)
    if not subifds or len(subifds) < 2:
        raise ValueError("missing RAW SubIFD")
    directory = subifds[1]
    entries = struct.unpack_from("<H", data, directory)[0]
    tags = {}
    for index in range(entries):
        tag, kind, count, value = struct.unpack_from("<HHII", data, directory + 2 + 12 * index)
        tags[tag] = (kind, count, value)
    width = tags[0x100][2]
    height = tags[0x101][2]
    bits = tags[0x102][2] if tags[0x102][0] == 3 else None
    compression = tags[0x103][2]
    offset = tags[0x111][2]
    length = tags[0x117][2]
    if bits != 14 or compression not in (1, 34713):
        raise ValueError(f"unsupported RAW layout bits={bits} compression={compression}")
    row_bytes = (width * 14 // 8 + 15) & ~15
    if length != row_bytes * height:
        raise ValueError(f"unexpected strip size {length} != {row_bytes * height} (may be compressed)")
    return width, height, row_bytes, offset


def decode_cells(path):
    data = Path(path).read_bytes()
    width, height, row_bytes, offset = nef_raw_layout(data)
    width4 = width // 4
    if width4 * 4 != width or height % 2:
        raise ValueError("expected width divisible by 4 and even height")
    strip = memoryview(data)[offset:offset + row_bytes * height]
    cells = []
    chunk_rows = 512
    for row0 in range(0, height, chunk_rows):
        row1 = min(row0 + chunk_rows, height)
        raw = np.frombuffer(strip[row0 * row_bytes:row1 * row_bytes], dtype=np.uint8)
        raw = raw.reshape(row1 - row0, row_bytes)[:, :width4 * 7]
        g = raw.reshape(row1 - row0, width4, 7).astype(np.uint32)
        pixels = np.empty((row1 - row0, width4, 4), dtype=np.uint16)
        pixels[..., 0] = (g[..., 0] | (g[..., 1] << 8)) & 0x3FFF
        pixels[..., 1] = ((g[..., 1] >> 6) | (g[..., 2] << 2) | (g[..., 3] << 10)) & 0x3FFF
        pixels[..., 2] = ((g[..., 3] >> 4) | (g[..., 4] << 4) | (g[..., 5] << 12)) & 0x3FFF
        pixels[..., 3] = (g[..., 5] >> 2) | (g[..., 6] << 6)
        rows = pixels.reshape(row1 - row0, width)
        if (row1 - row0) % 2:
            rows = rows[:-1]
        cells.append(rows.reshape(rows.shape[0] // 2, 2, width // 2, 2).astype(np.float32).mean(axis=(1, 3)))
    return np.concatenate(cells, axis=0)


def box_mean(a, k):
    for axis in (0, 1):
        zeros_shape = list(a.shape)
        zeros_shape[axis] = 1
        prefix = np.concatenate([np.zeros(zeros_shape, dtype=a.dtype), np.cumsum(a, axis=axis)], axis=axis)
        upper = np.take(prefix, range(k, a.shape[axis] + 1), axis=axis)
        lower = np.take(prefix, range(0, a.shape[axis] - k + 1), axis=axis)
        a = (upper - lower) / k
    return a


def high_pass(cells, size=31):
    small = cells[:cells.shape[0] // 2 * 2, :cells.shape[1] // 2 * 2]
    small = small.reshape(small.shape[0] // 2, 2, small.shape[1] // 2, 2).mean(axis=(1, 3))
    smooth = box_mean(small, 3)
    inner = box_mean(smooth, size)
    origin = (size - 1) // 2
    return smooth[origin:origin + inner.shape[0], origin:origin + inner.shape[1]] - inner


def bilinear(image, x, y):
    x0 = np.floor(x).astype(np.int32)
    y0 = np.floor(y).astype(np.int32)
    fx = x - x0
    fy = y - y0
    return (image[y0, x0] * (1 - fx) * (1 - fy) +
            image[y0, x0 + 1] * fx * (1 - fy) +
            image[y0 + 1, x0] * (1 - fx) * fy +
            image[y0 + 1, x0 + 1] * fx * fy)


def register(reference, target, affine):
    height, width = reference.shape
    cx, cy = width / 2.0, height / 2.0
    yy, xx = np.mgrid[80:height - 80, 80:width - 80].astype(np.float32)
    observed = target[80:height - 80, 80:width - 80]
    params = np.zeros(5, dtype=np.float64)
    residual = None
    for _ in range(20):
        tx, ty, rotation, scale, shear = params
        if not affine:
            rotation = scale = shear = 0.0
        dx = xx - cx
        dy = yy - cy
        c, s = np.cos(rotation), np.sin(rotation)
        sample_x = (c * dx - s * dy) * (1 + scale) + shear * dy + tx + cx
        sample_y = (s * dx + c * dy) * (1 + scale) + ty + cy
        residual = observed - bilinear(reference, sample_x, sample_y)
        gx = bilinear(reference, sample_x + 0.5, sample_y) - bilinear(reference, sample_x - 0.5, sample_y)
        gy = bilinear(reference, sample_x, sample_y + 0.5) - bilinear(reference, sample_x, sample_y - 0.5)
        columns = [gx, gy]
        if affine:
            dx_rot = (-s * dx - c * dy) * (1 + scale)
            dy_rot = (c * dx - s * dy) * (1 + scale)
            dx_scale = c * dx - s * dy
            dy_scale = s * dx + c * dy
            columns.extend([
                gx * dx_rot + gy * dy_rot,
                gx * dx_scale + gy * dy_scale,
                gx * dy,
            ])
        jacobian = np.stack([column.ravel() for column in columns], axis=1)
        normal = jacobian.T @ jacobian
        rhs = jacobian.T @ residual.ravel()
        delta = np.linalg.solve(normal, rhs)
        params[:len(columns)] += delta
        if np.max(np.abs(delta[:2])) < 1e-5:
            break
    # Coordinates are 4x2x2 raw pixels; the model samples reference at x + tx,
    # so a positive content shift gives a negative tx.
    return {
        "dx": float(-params[0] * 4.0),
        "dy": float(-params[1] * 4.0),
        "rotation_deg": float(np.degrees(params[2])),
        "scale_percent": float(params[3] * 100.0),
        "shear_percent": float(params[4] * 100.0),
        "residual": float(np.std(residual)),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("nef", nargs="+", type=Path)
    parser.add_argument("--reference", type=int, default=1, help="1-based reference file")
    parser.add_argument("--json", type=Path)
    args = parser.parse_args()
    if not 1 <= args.reference <= len(args.nef):
        parser.error("reference index out of range")
    cells = [decode_cells(path) for path in args.nef]
    if len({image.shape for image in cells}) != 1:
        raise SystemExit("NEF dimensions differ")
    high = [high_pass(image) for image in cells]
    ref_index = args.reference - 1
    results = []
    header = "file  dx_px  dy_px  rot_deg  scale_%  shear_%  residual  trans_dx  trans_dy  trans_residual"
    print(header)
    for index, path in enumerate(args.nef):
        info = {"file": str(path)}
        if index == ref_index:
            info.update(dx=0.0, dy=0.0, rotation_deg=0.0, scale_percent=0.0,
                        shear_percent=0.0, residual=0.0, trans_dx=0.0, trans_dy=0.0,
                        trans_residual=0.0)
        else:
            affine = register(high[ref_index], high[index], True)
            translated = register(high[ref_index], high[index], False)
            info.update(affine)
            info.update(trans_dx=translated["dx"], trans_dy=translated["dy"],
                        trans_residual=translated["residual"])
        results.append(info)
        if index == ref_index:
            print(f"{path.name}  (reference)")
        else:
            print(f"{path.name}  {info['dx']:+.2f}  {info['dy']:+.2f}  {info['rotation_deg']:+.3f}  "
                  f"{info['scale_percent']:+.3f}  {info['shear_percent']:+.3f}  {info['residual']:.2f}  "
                  f"{info['trans_dx']:+.2f}  {info['trans_dy']:+.2f}  {info['trans_residual']:.2f}")
    print("dx/dy: content shift in RAW pixels, right/down positive, at image center.")
    if args.json:
        args.json.write_text(json.dumps(results, indent=2) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
