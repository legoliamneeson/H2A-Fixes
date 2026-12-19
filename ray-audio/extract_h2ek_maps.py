#!/usr/bin/env python3
"""
extract_h2ek_maps.py — Extracts Halo 2 campaign .scenario_structure_bsp tags from H2EK
into compact .mram acoustic meshes for MCCRayAudio.dll (Steam Audio + Intel Embree).
"""
import os, struct, time

MRAM_MAGIC = 0x4D41524D
MRAM_VERSION = 1
BLAM_TO_METERS = 3.048
MAT_DEFAULT = 0


def parse_h2_sbsp_file(path: str, verts: list, tris: list, mats: list):
    with open(path, "rb") as f:
        full = f.read()

    # Locate collision_bsp tbfd block: ('dfbt', 0, count=1, elem_size=96) followed by 8 sub-blocks
    # Sub-blocks: 0:3dnodes(8), 1:planes(16), 2:leaves(4), 3:2drefs(4), 4:2dnodes(16), 5:surfaces(8), 6:edges(12), 7:vertices(16)
    pos = 0x40
    while True:
        idx = full.find(b"dfbt", pos)
        if idx < 0 or idx + 16 > len(full):
            break
        _, cnt, esz = struct.unpack_from("<3I", full, idx + 4)
        if cnt == 1 and esz == 96:
            # Verify the 8 consecutive tbfd blocks immediately following idx + 16 + 96!
            cur = idx + 16 + 96
            expected_esz = [8, 16, 4, 4, 16, 8, 12, 16]
            blocks = []
            ok = True
            for exp_sz in expected_esz:
                if cur + 16 > len(full) or full[cur:cur + 4] != b"dfbt":
                    ok = False
                    break
                _, b_cnt, b_esz = struct.unpack_from("<3I", full, cur + 4)
                if b_esz != exp_sz or b_cnt > 500000:
                    ok = False
                    break
                data_off = cur + 16
                blocks.append((b_cnt, data_off))
                cur = data_off + b_cnt * b_esz
            if ok and blocks[5][0] > 0 and blocks[6][0] > 0 and blocks[7][0] > 0:
                s_cnt, s_off = blocks[5]
                e_cnt, e_off = blocks[6]
                v_cnt, v_off = blocks[7]
                base_v = len(verts)
                for vi in range(v_cnt):
                    bx, by, bz = struct.unpack_from("<3f", full, v_off + vi * 16)
                    verts.append((bx * BLAM_TO_METERS, bz * BLAM_TO_METERS, -by * BLAM_TO_METERS))
                for si in range(s_cnt):
                    _, first_edge, flags, _, _ = struct.unpack_from("<HHBbH", full, s_off + si * 8)
                    if (flags & 0x02) or first_edge >= e_cnt:
                        continue
                    poly = []
                    ec = first_edge
                    for _ in range(64):
                        sv, ev, fe, re, ls, rs = struct.unpack_from("<6H", full, e_off + ec * 12)
                        if ls == si:
                            if sv < v_cnt: poly.append(base_v + sv)
                            ec = fe
                        elif rs == si:
                            if ev < v_cnt: poly.append(base_v + ev)
                            ec = re
                        else:
                            break
                        if ec == first_edge or ec >= e_cnt:
                            break
                    if len(poly) >= 3:
                        p0 = poly[0]
                        for k in range(1, len(poly) - 1):
                            tris.append((p0, poly[k], poly[k + 1]))
                            mats.append(MAT_DEFAULT)
                return True
        pos = idx + 4
    return False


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


def main():
    h2_solo = r"C:\Program Files (x86)\Steam\steamapps\common\H2EK\tags\scenarios\solo"
    out_dir = r"F:\SteamLibrary\steamapps\common\Halo The Master Chief Collection\MCC\Binaries\Win64\meshes"
    for mission in sorted(os.listdir(h2_solo)):
        mdir = os.path.join(h2_solo, mission)
        if not os.path.isdir(mdir):
            continue
        sbsps = sorted([os.path.join(mdir, fn) for fn in os.listdir(mdir) if fn.endswith(".scenario_structure_bsp")])
        if not sbsps:
            continue
        t0 = time.perf_counter()
        verts, tris, mats = [], [], []
        ok_bsps = 0
        for sp in sbsps:
            if parse_h2_sbsp_file(sp, verts, tris, mats):
                ok_bsps += 1
        if verts and tris:
            outp = os.path.join(out_dir, f"halo2_{mission.lower()}.mram")
            write_mram(outp, 2, verts, tris, mats)
            dt = (time.perf_counter() - t0) * 1000
            print(f"[halo2] {mission:22s} | bsps={ok_bsps:2d} verts={len(verts):7d} tris={len(tris):7d} | {dt:5.0f} ms")


if __name__ == "__main__":
    main()
