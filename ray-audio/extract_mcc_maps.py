#!/usr/bin/env python3
"""
extract_mcc_maps.py — Offline / batch acoustic mesh (.mram) extractor for Halo MCC.

Extracts watertight Collision BSP geometry + Blam! physical acoustic materials into
the compact .mram binary format consumed by MCCRayAudio.dll (Valve Steam Audio + Intel Embree).

Coordinate convention in .mram:
  Blam! (+Z up, 1 world unit = 3.048 m) -> Steam Audio (+Y up, meters):
    steam_x =  blam_x * 3.048
    steam_y =  blam_z * 3.048
    steam_z = -blam_y * 3.048

Usage:
  python extract_mcc_maps.py --mcc "F:\SteamLibrary\steamapps\common\Halo The Master Chief Collection" --game halo1 --out meshes
"""

import argparse
import os
import struct
import time

MRAM_MAGIC = 0x4D41524D  # "MRAM"
MRAM_VERSION = 1
BLAM_TO_METERS = 3.048

MAT_DEFAULT        = 0
MAT_CONCRETE_STONE = 1
MAT_METAL_THICK    = 2
MAT_METAL_HOLLOW   = 3
MAT_FORERUNNER     = 4
MAT_COVENANT_METAL = 5
MAT_WOOD           = 6
MAT_GLASS          = 7
MAT_DIRT_SAND      = 8
MAT_SNOW           = 9
MAT_FOLIAGE        = 10
MAT_WATER          = 11
MAT_FORCE_FIELD    = 12

HALO1_MAT_MAP = {
    0: MAT_DIRT_SAND,
    1: MAT_DIRT_SAND,
    2: MAT_CONCRETE_STONE,
    3: MAT_SNOW,
    4: MAT_WOOD,
    5: MAT_METAL_HOLLOW,
    6: MAT_METAL_HOLLOW,
    7: MAT_METAL_THICK,
    8: MAT_DEFAULT,
    9: MAT_GLASS,
    10: MAT_FORCE_FIELD,
    22: MAT_WATER,
    23: MAT_FOLIAGE,
}


def map_material_name(name: str) -> int:
    s = name.lower()
    if "forerunner" in s or "halo" in s: return MAT_FORERUNNER
    if "cov" in s or "covenant" in s:    return MAT_COVENANT_METAL
    if "glass" in s or "window" in s:    return MAT_GLASS
    if "snow" in s or "ice" in s:        return MAT_SNOW
    if "metal" in s or "steel" in s or "panel" in s: return MAT_METAL_HOLLOW
    if "stone" in s or "rock" in s or "concrete" in s: return MAT_CONCRETE_STONE
    if "wood" in s:                      return MAT_WOOD
    if "dirt" in s or "sand" in s or "grass" in s: return MAT_DIRT_SAND
    if "water" in s:                     return MAT_WATER
    return MAT_DEFAULT


def write_mram(out_path: str, game_id: int, verts: list, tris: list, mats: list):
    if not verts or not tris:
        return False
    xs = [v[0] for v in verts]
    ys = [v[1] for v in verts]
    zs = [v[2] for v in verts]
    bmin = (min(xs), min(ys), min(zs))
    bmax = (max(xs), max(ys), max(zs))
    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    with open(out_path, "wb") as f:
        f.write(struct.pack("<5I6f", MRAM_MAGIC, MRAM_VERSION, game_id, len(verts), len(tris), *bmin, *bmax))
        # Pack vertices, triangles, materials efficiently
        v_buf = bytearray(len(verts) * 12)
        for i, (x, y, z) in enumerate(verts):
            struct.pack_into("<3f", v_buf, i * 12, x, y, z)
        f.write(v_buf)
        t_buf = bytearray(len(tris) * 12)
        for i, (a, b, c) in enumerate(tris):
            struct.pack_into("<3i", t_buf, i * 12, a, b, c)
        f.write(t_buf)
        f.write(struct.pack(f"<{len(mats)}i", *mats))
    return True


def extract_halo1_map(map_path: str):
    with open(map_path, "rb") as f:
        hdr = f.read(64)
        magic, ver, file_size, eng_id, idx_off, idx_size = struct.unpack_from("<6I", hdr, 0)
        if magic != 0x68656164 or ver != 13 or eng_id != 0:
            return None
        f.seek(idx_off)
        tag_data = f.read(idx_size)
        tag_arr_ptr, scnr_id, _, tag_count = struct.unpack_from("<4I", tag_data, 0)
        tmagic = tag_arr_ptr - 0x28
        scnr_idx = scnr_id & 0xFFFF
        scnr_ptr = struct.unpack_from("<I", tag_data, 0x28 + scnr_idx * 32 + 20)[0]
        scnr_off = scnr_ptr - tmagic
        bsp_cnt, bsp_ptr = struct.unpack_from("<2I", tag_data, scnr_off + 0x5A4)

        verts, tris, mats = [], [], []
        for b in range(bsp_cnt):
            boff = (bsp_ptr - tmagic) + b * 32
            bsp_start, bsp_size, bsp_magic = struct.unpack_from("<3I", tag_data, boff)
            f.seek(bsp_start)
            bsp_buf = f.read(bsp_size)
            sbsp_ptr = struct.unpack_from("<I", bsp_buf, 0)[0]
            sbsp_off = sbsp_ptr - bsp_magic
            cmat_cnt, cmat_ptr = struct.unpack_from("<2I", bsp_buf, sbsp_off + 0xA4)
            cbsp_cnt, cbsp_ptr = struct.unpack_from("<2I", bsp_buf, sbsp_off + 0xB0)
            if cbsp_cnt == 0:
                continue

            bsp_mats = [MAT_DEFAULT] * cmat_cnt
            for m in range(cmat_cnt):
                mo = (cmat_ptr - bsp_magic) + m * 20
                _, shdr_name_ptr, _, shdr_tid, _ = struct.unpack_from("<5I", bsp_buf, mo)
                sname = ""
                if shdr_name_ptr >= tmagic:
                    noff = shdr_name_ptr - tmagic
                    sname = tag_data[noff:tag_data.index(b"\0", noff)].decode("ascii", "ignore")
                mat_type = 0xFFFF
                tidx = shdr_tid & 0xFFFF
                if tidx < tag_count:
                    sptr = struct.unpack_from("<I", tag_data, 0x28 + tidx * 32 + 20)[0]
                    if sptr >= tmagic and (sptr - tmagic) + 0x24 <= len(tag_data):
                        mat_type = struct.unpack_from("<H", tag_data, (sptr - tmagic) + 0x22)[0]
                bsp_mats[m] = HALO1_MAT_MAP.get(mat_type, map_material_name(sname))

            cbsp_off = cbsp_ptr - bsp_magic
            s_cnt, s_ptr = struct.unpack_from("<2I", bsp_buf, cbsp_off + 5 * 12)
            e_cnt, e_ptr = struct.unpack_from("<2I", bsp_buf, cbsp_off + 6 * 12)
            v_cnt, v_ptr = struct.unpack_from("<2I", bsp_buf, cbsp_off + 7 * 12)
            s_off, e_off, v_off = s_ptr - bsp_magic, e_ptr - bsp_magic, v_ptr - bsp_magic

            base_v = len(verts)
            for vi in range(v_cnt):
                bx, by, bz = struct.unpack_from("<3f", bsp_buf, v_off + vi * 16)
                verts.append((bx * BLAM_TO_METERS, bz * BLAM_TO_METERS, -by * BLAM_TO_METERS))

            for si in range(s_cnt):
                _, first_edge, flags, _, mat_idx = struct.unpack_from("<IIBbH", bsp_buf, s_off + si * 12)
                if flags & 0x02 or first_edge >= e_cnt:
                    continue
                mat_id = bsp_mats[mat_idx] if mat_idx < len(bsp_mats) else MAT_DEFAULT
                poly = []
                cur = first_edge
                for _ in range(64):
                    sv, ev, fe, re, ls, rs = struct.unpack_from("<6I", bsp_buf, e_off + cur * 24)
                    if ls == si:
                        if sv < v_cnt: poly.append(base_v + sv)
                        cur = fe
                    elif rs == si:
                        if ev < v_cnt: poly.append(base_v + ev)
                        cur = re
                    else:
                        break
                    if cur == first_edge or cur >= e_cnt:
                        break
                if len(poly) >= 3:
                    p0 = poly[0]
                    for k in range(1, len(poly) - 1):
                        tris.append((p0, poly[k], poly[k + 1]))
                        mats.append(mat_id)
        return verts, tris, mats


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--mcc", required=True, help="Path to Halo The Master Chief Collection root")
    ap.add_argument("--game", default="halo1", choices=["halo1"], help="Game to extract")
    ap.add_argument("--out", default="meshes", help="Output directory for .mram files")
    ap.add_argument("--only", default="", help="Optional comma-separated map stems (e.g. a10,a30)")
    args = ap.parse_args()

    only_set = {s.strip().lower() for s in args.only.split(",") if s.strip()} if args.only else None
    skip = {"bitmaps", "sounds", "loc", "ui", "shared", "campaign", "mainmenu"}

    if args.game == "halo1":
        mdir = os.path.join(args.mcc, "halo1", "maps")
        for fn in sorted(os.listdir(mdir)):
            if not fn.lower().endswith(".map"):
                continue
            stem = fn[:-4].lower()
            if stem in skip:
                continue
            if only_set and stem not in only_set:
                continue
            t0 = time.perf_counter()
            res = extract_halo1_map(os.path.join(mdir, fn))
            if not res:
                continue
            verts, tris, mats = res
            outp = os.path.join(args.out, f"halo1_{stem}.mram")
            write_mram(outp, 1, verts, tris, mats)
            dt = (time.perf_counter() - t0) * 1000
            sz_kb = os.path.getsize(outp) / 1024
            print(f"[halo1] {stem:18s} | verts={len(verts):7d} tris={len(tris):7d} | {sz_kb:7.1f} KB | {dt:5.0f} ms")


if __name__ == "__main__":
    main()
