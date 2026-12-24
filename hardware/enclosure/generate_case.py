#!/usr/bin/env python3
"""Generate a watertight 2-manifold enclosure STL (base + press-fit lid) for Fervet v1.

Features:
- Exact non-overlapping grid cell union -> zero internal faces, zero T-junctions, 100% 2-manifold
- Outward unit normal vectors on every triangle
- Outer size: 50.0 x 34.0 x 14.0 mm (matches PCB_SPEC_V1.md 46.0 x 30.0 mm PCB), 1.6 mm walls
- Internal corner cradle ribs holding the 46.0 x 30.0 mm Fervet v1 PCB captive against USB-C insertion force
- Open-top U-slots for USB-C (-X) and 4-pin 3.5 mm removable boiler bus terminal block (+X)
- Lid with 0.05 mm per-side interference press-fit lip + top access window for BOOT button & STATUS LED
"""

from __future__ import annotations

import math
import struct
from collections import Counter
from pathlib import Path

Vec3 = tuple[float, float, float]
Tri = tuple[Vec3, Vec3, Vec3]


def unit_normal(v0: Vec3, v1: Vec3, v2: Vec3) -> Vec3:
    ux, uy, uz = v1[0] - v0[0], v1[1] - v0[1], v1[2] - v0[2]
    vx, vy, vz = v2[0] - v0[0], v2[1] - v0[1], v2[2] - v0[2]
    nx = uy * vz - uz * vy
    ny = uz * vx - ux * vz
    nz = ux * vy - uy * vx
    length = math.sqrt(nx * nx + ny * ny + nz * nz) or 1.0
    return (nx / length, ny / length, nz / length)


def extract_manifold_mesh(
    xs: list[float], ys: list[float], zs: list[float], occ, offset_y: float = 0.0
) -> list[Tri]:
    """Extract only boundary faces between occupied and empty cells on a rectilinear grid."""
    nx, ny, nz = len(xs) - 1, len(ys) - 1, len(zs) - 1

    def filled(i: int, j: int, k: int) -> bool:
        if i < 0 or i >= nx or j < 0 or j >= ny or k < 0 or k >= nz:
            return False
        return occ(0.5 * (xs[i] + xs[i + 1]), 0.5 * (ys[j] + ys[j + 1]), 0.5 * (zs[k] + zs[k + 1]))

    tris: list[Tri] = []
    for i in range(nx):
        x0, x1 = xs[i], xs[i + 1]
        for j in range(ny):
            y0, y1 = ys[j] + offset_y, ys[j + 1] + offset_y
            for k in range(nz):
                if not filled(i, j, k):
                    continue
                z0, z1 = zs[k], zs[k + 1]
                if not filled(i - 1, j, k):
                    tris.extend([((x0, y0, z0), (x0, y0, z1), (x0, y1, z1)), ((x0, y0, z0), (x0, y1, z1), (x0, y1, z0))])
                if not filled(i + 1, j, k):
                    tris.extend([((x1, y0, z0), (x1, y1, z1), (x1, y0, z1)), ((x1, y0, z0), (x1, y1, z0), (x1, y1, z1))])
                if not filled(i, j - 1, k):
                    tris.extend([((x0, y0, z0), (x1, y0, z1), (x0, y0, z1)), ((x0, y0, z0), (x1, y0, z0), (x1, y0, z1))])
                if not filled(i, j + 1, k):
                    tris.extend([((x0, y1, z0), (x0, y1, z1), (x1, y1, z1)), ((x0, y1, z0), (x1, y1, z1), (x1, y1, z0))])
                if not filled(i, j, k - 1):
                    tris.extend([((x0, y0, z0), (x0, y1, z0), (x1, y1, z0)), ((x0, y0, z0), (x1, y1, z0), (x1, y0, z0))])
                if not filled(i, j, k + 1):
                    tris.extend([((x0, y0, z1), (x1, y1, z1), (x0, y1, z1)), ((x0, y0, z1), (x1, y0, z1), (x1, y1, z1))])
    return tris


def assert_watertight_manifold(tris: list[Tri]) -> None:
    def q(v: Vec3) -> tuple[int, int, int]:
        return (round(v[0] * 1000), round(v[1] * 1000), round(v[2] * 1000))

    directed = Counter()
    for a, b, c in tris:
        qa, qb, qc = q(a), q(b), q(c)
        for u, v in ((qa, qb), (qb, qc), (qc, qa)):
            directed[(u, v)] += 1

    for (u, v), cnt in directed.items():
        if cnt != 1 or directed[(v, u)] != 1:
            raise AssertionError(f"Non-manifold edge detected between {u} and {v}")


def build_enclosure() -> list[Tri]:
    ox, oy, oz = 50.0, 34.0, 12.4
    w = 1.6  # outer wall thickness (inner cavity = 46.8 x 30.8 mm; PCB = 46.0 x 30.0 mm)

    xs_base = sorted({0.0, w, w + 0.4, w + 3.4, ox - w - 3.4, ox - w - 0.4, ox - w, ox})
    ys_base = sorted({
        0.0, w, w + 0.4, w + 3.4,
        (oy - 15.6) / 2, (oy - 9.6) / 2, (oy + 9.6) / 2, (oy + 15.6) / 2,
        oy - w - 3.4, oy - w - 0.4, oy - w, oy,
    })
    zs_base = sorted({0.0, w, w + 1.8, w + 3.4, oz})

    def base_occ(x: float, y: float, z: float) -> bool:
        if z < w:
            return True
        in_wall = (x < w) or (x > ox - w) or (y < w) or (y > oy - w)
        if in_wall:
            # Left (-X) open-top USB-C U-slot (9.6 mm wide)
            if x < w and ((oy - 9.6) / 2 < y < (oy + 9.6) / 2) and z > w + 1.8:
                return False
            # Right (+X) open-top 4-pin 3.5 mm removable terminal block U-slot (15.6 mm wide)
            if x > ox - w and ((oy - 15.6) / 2 < y < (oy + 15.6) / 2) and z > w + 1.8:
                return False
            return True
        # Internal 1.8 mm tall PCB support ledges + 3.4 mm corner locating ribs (cradles 46.0 x 30.0 mm PCB)
        in_corner_zone = (x < w + 3.4 or x > ox - w - 3.4) and (y < w + 3.4 or y > oy - w - 3.4)
        if in_corner_zone and z < w + 1.8:
            return True
        in_pcb_clearance = (w + 0.4 < x < ox - w - 0.4) and (w + 0.4 < y < oy - w - 0.4)
        if in_corner_zone and not in_pcb_clearance and z < w + 3.4:
            return True
        return False

    # Lid printed upside-down next to base (Y offset = oy + 6.0 mm; assembled height = 14.0 mm)
    fit = 0.05
    lip_t = 1.2
    lip_h = 2.2
    xs_lid = sorted({0.0, w + fit, w + fit + lip_t, 13.0, 17.0, ox - w - fit - lip_t, ox - w - fit, ox})
    ys_lid = sorted({
        0.0, w + fit, w + fit + lip_t,
        (oy - 15.6) / 2, (oy - 9.6) / 2, (oy - 4.0) / 2, (oy + 4.0) / 2, (oy + 9.6) / 2, (oy + 15.6) / 2,
        oy - w - fit - lip_t, oy - w - fit, oy,
    })
    zs_lid = sorted({0.0, w, w + lip_h})

    def lid_occ(x: float, y: float, z: float) -> bool:
        # Top access window (4x4 mm) for BOOT pinhole & STATUS LED visibility
        if (13.0 < x < 17.0) and ((oy - 4.0) / 2 < y < (oy + 4.0) / 2) and z < w:
            return False
        if z < w:
            return True
        in_lip_outer = (w + fit < x < ox - w - fit) and (w + fit < y < oy - w - fit)
        in_lip_inner = (w + fit + lip_t < x < ox - w - fit - lip_t) and (w + fit + lip_t < y < oy - w - fit - lip_t)
        if in_lip_outer and not in_lip_inner:
            # Clear USB-C (-X) and 4-pin terminal block (+X) slots
            if x < w + fit + lip_t and ((oy - 9.6) / 2 < y < (oy + 9.6) / 2):
                return False
            if x > ox - w - fit - lip_t and ((oy - 15.6) / 2 < y < (oy + 15.6) / 2):
                return False
            return True
        return False

    tris = extract_manifold_mesh(xs_base, ys_base, zs_base, base_occ, offset_y=0.0)
    tris.extend(extract_manifold_mesh(xs_lid, ys_lid, zs_lid, lid_occ, offset_y=oy + 6.0))
    assert_watertight_manifold(tris)
    return tris


def write_binary_stl(path: Path, tris: list[Tri], header_text: str) -> None:
    header = header_text.encode("ascii")[:80].ljust(80, b"\x00")
    with path.open("wb") as f:
        f.write(header)
        f.write(struct.pack("<I", len(tris)))
        for v0, v1, v2 in tris:
            n = unit_normal(v0, v1, v2)
            f.write(struct.pack("<fff", *n))
            f.write(struct.pack("<fff", *v0))
            f.write(struct.pack("<fff", *v1))
            f.write(struct.pack("<fff", *v2))
            f.write(struct.pack("<H", 0))


def main() -> None:
    out = Path(__file__).resolve().parent / "fervet_proto_case.stl"
    tris = build_enclosure()
    write_binary_stl(out, tris, "Fervet v1 Watertight Enclosure (Base + Lid) - mm")
    print(f"Wrote watertight 2-manifold {out} ({len(tris)} triangles, {out.stat().st_size} bytes)")


if __name__ == "__main__":
    main()
