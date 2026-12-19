// ek_mram_exporter.cs — Universal ManagedBlam (.NET) Collision BSP -> .mram acoustic mesh exporter
// Works with H3EK, H3ODSTEK, HREK, H4EK, and H2AMPEK (all ship bin\ManagedBlam.dll).
//
// Build against any Editing Kit's ManagedBlam.dll:
//   csc /platform:x64 /r:"<EK>\bin\ManagedBlam.dll" /out:ek_mram_exporter.exe ek_mram_exporter.cs
//
// Usage:
//   ek_mram_exporter.exe <EK_root> <game_id:3=H3,4=ODST,5=Reach,6=H4,7=H2AMP> <scenario_tag_rel_path> <out.mram>
// Example:
//   ek_mram_exporter.exe "C:\Program Files (x86)\Steam\steamapps\common\H3EK" 3 "levels\solo\010_jungle\010_jungle" "meshes\halo3_010_jungle.mram"

using System;
using System.Collections.Generic;
using System.IO;
#if H4EK
using Corinth;
using Corinth.Tags;
#else
using Bungie;
using Bungie.Tags;
#endif

static class EkMramExporter {
    const uint MRAM_MAGIC = 0x4D41524D; // "MRAM"
    const uint MRAM_VERSION = 1;
    const float BLAM_TO_METERS = 3.048f;

    static int MapMaterialName(string name) {
        if (string.IsNullOrEmpty(name)) return 0;
        string s = name.ToLowerInvariant();
        if (s.Contains("forerunner") || s.Contains("halo")) return 4;
        if (s.Contains("cov") || s.Contains("covenant")) return 5;
        if (s.Contains("glass") || s.Contains("window")) return 7;
        if (s.Contains("snow") || s.Contains("ice")) return 9;
        if (s.Contains("metal_thick") || s.Contains("steel") || s.Contains("solid_metal")) return 2;
        if (s.Contains("metal") || s.Contains("panel") || s.Contains("grate")) return 3;
        if (s.Contains("stone") || s.Contains("rock") || s.Contains("concrete") || s.Contains("cement")) return 1;
        if (s.Contains("wood")) return 6;
        if (s.Contains("dirt") || s.Contains("sand") || s.Contains("mud") || s.Contains("ground")) return 8;
        if (s.Contains("foliage") || s.Contains("leaf") || s.Contains("grass") || s.Contains("bush")) return 10;
        if (s.Contains("water") || s.Contains("liquid")) return 11;
        if (s.Contains("shield") || s.Contains("force") || s.Contains("energy")) return 12;
        return 0;
    }

    static void FindBlocksRecursive(IEnumerable<TagField> fields, List<TagFieldBlock> results, int depth, params string[] names) {
        if (depth > 7) return;
        foreach (TagField f in fields) {
            var blk = f as TagFieldBlock;
            if (blk != null) {
                foreach (string n in names) {
                    if (string.Equals(f.DisplayName, n, StringComparison.OrdinalIgnoreCase) ||
                        string.Equals(f.FieldName, n, StringComparison.OrdinalIgnoreCase)) {
                        results.Add(blk);
                        break;
                    }
                }
                if (blk.Elements.Count > 0 && blk.Elements.Count <= 8) {
                    foreach (var el in blk.Elements) FindBlocksRecursive(el.Fields, results, depth + 1, names);
                }
            }
            var st = f as TagFieldStruct;
            if (st != null && st.Elements.Count > 0) {
                foreach (var el in st.Elements) FindBlocksRecursive(el.Fields, results, depth + 1, names);
            }
        }
    }

    static TagFieldBlock FindBlock(IEnumerable<TagField> fields, params string[] names) {
        foreach (string n in names) {
            foreach (TagField f in fields) {
                var blk = f as TagFieldBlock;
                if (blk != null &&
                    (string.Equals(f.DisplayName, n, StringComparison.OrdinalIgnoreCase) ||
                     string.Equals(f.FieldName, n, StringComparison.OrdinalIgnoreCase))) {
                    return blk;
                }
            }
        }
        return null;
    }

    static int ReadIntField(TagElement el, params string[] names) {
        foreach (string n in names) {
            foreach (TagField f in el.Fields) {
                if (string.Equals(f.DisplayName, n, StringComparison.OrdinalIgnoreCase) ||
                    string.Equals(f.FieldName, n, StringComparison.OrdinalIgnoreCase)) {
                    var fi = f as TagFieldElementInteger;
                    if (fi != null) return (int)fi.Data;
#if H4EK
                    var fu = f as TagFieldElementUnsignedInteger;
                    if (fu != null) return (int)fu.Data;
                    var fb = f as TagFieldBlockIndex;
                    if (fb != null) return fb.Value;
#endif
                }
            }
        }
        return -1;
    }

#if H4EK
    static TagField FindFieldAny(IEnumerable<TagField> fields, params string[] names) {
        foreach (string n in names) {
            foreach (TagField f in fields) {
                if (string.Equals(f.DisplayName, n, StringComparison.OrdinalIgnoreCase) ||
                    string.Equals(f.FieldName, n, StringComparison.OrdinalIgnoreCase))
                    return f;
            }
        }
        return null;
    }

    static float ReadFloatField(TagElement el, params string[] names) {
        var f = FindFieldAny(el.Fields, names) as TagFieldElementSingle;
        return f != null ? (float)f.Data : 0f;
    }

    static float[] ReadFloatArray(TagElement el, params string[] names) {
        var f = FindFieldAny(el.Fields, names) as TagFieldElementArraySingle;
        return (f != null && f.Data != null) ? f.Data : null;
    }

    class CachedMesh {
        public float[] rawPos; // len = vc * 3, normalized [0..1]
        public int[] indices;
        public bool isStrip;
        public int matId;
        public bool skip;
    }

    static void ExtractH4InstancedGeometry(TagFile sbsp, List<float[]> verts, List<int[]> tris, List<int> mats) {
        var rgStruct = FindFieldAny(sbsp.Fields, "render geometry") as TagFieldStruct;
        var igBlk = FindBlock(sbsp.Fields, "instanced geometry instances");
        if (rgStruct == null || rgStruct.Elements.Count == 0 || igBlk == null || igBlk.Elements.Count == 0)
            return;

        var rg = rgStruct.Elements[0];
        var meshesBlk = FindBlock(rg.Fields, "meshes");
        var tempsBlk = FindBlock(rg.Fields, "per mesh temporary");
        var compsBlk = FindBlock(rg.Fields, "compression info");
        if (meshesBlk == null || tempsBlk == null || compsBlk == null) return;

        // Build render material palette (material index -> acoustic matId, and skip sky/decal/vista)
        var renderMats = new List<int>();
        var renderSkip = new List<bool>();
        var matBlk = FindBlock(sbsp.Fields, "materials");
        if (matBlk != null) {
            foreach (var me in matBlk.Elements) {
                string mname = "";
                foreach (TagField f in me.Fields) {
                    var mr = f as TagFieldReference;
                    if (mr != null && mr.Path != null) { mname = mr.Path.RelativePath; break; }
                }
                string low = (mname ?? "").ToLowerInvariant();
                bool sk = low.Contains("sky") || low.Contains("vista") || low.Contains("decal") ||
                          low.Contains("fog") || low.Contains("lightbeam") || low.Contains("hologram") ||
                          low.Contains("fx\\") || low.Contains("particles");
                renderMats.Add(MapMaterialName(mname));
                renderSkip.Add(sk);
            }
        }

        // Cache compression bounds
        int compCnt = compsBlk.Elements.Count;
        var compBounds = new float[compCnt][];
        for (int ci = 0; ci < compCnt; ci++) {
            var pb0 = ReadFloatArray(compsBlk.Elements[ci], "position bounds 0");
            var pb1 = ReadFloatArray(compsBlk.Elements[ci], "position bounds 1");
            if (pb0 != null && pb0.Length >= 3 && pb1 != null && pb1.Length >= 3) {
                compBounds[ci] = new float[] { pb0[0], pb0[1], pb0[2], pb1[0], pb1[1], pb1[2] };
            }
        }

        // Lazy cache of per-mesh raw vertices & indices
        var meshCache = new Dictionary<int, CachedMesh>();

        // Spatial vertex welding (0.85m grid) keeps all rooms/walls/pillars while keeping Embree BVH fast & compact
        const float GRID = 0.85f;
        const float INV_GRID = 1.0f / GRID;
        var gridVert = new Dictionary<long, int>(16384);
        var seenTris = new HashSet<long>();

        for (int ii = 0; ii < igBlk.Elements.Count; ii++) {
            var ig = igBlk.Elements[ii];
            float radius = ReadFloatField(ig, "world bounding sphere radius");
            if (radius < 0.60f) continue; // skip small props < ~1.8m radius

            var nameField = FindFieldAny(ig.Fields, "name") as TagFieldElementStringID;
            if (nameField != null && !string.IsNullOrEmpty(nameField.Data)) {
                string nl = nameField.Data.ToLowerInvariant();
                if (nl.Contains("sky") || nl.Contains("vista") || nl.Contains("cloud") || nl.Contains("decal"))
                    continue;
            }

            int mi = ReadIntField(ig, "mesh_index", "mesh index");
            int ci = ReadIntField(ig, "compression_index", "compression index");
            if (mi < 0 || mi >= tempsBlk.Elements.Count || mi >= meshesBlk.Elements.Count) continue;
            if (ci < 0 || ci >= compCnt || compBounds[ci] == null) continue;

            CachedMesh cm;
            if (!meshCache.TryGetValue(mi, out cm)) {
                cm = new CachedMesh();
                var meshEl = meshesBlk.Elements[mi];
                var tempEl = tempsBlk.Elements[mi];

                // Material from first part
                int matId = 0;
                bool skipMat = false;
                var partsBlk = FindBlock(meshEl.Fields, "parts");
                if (partsBlk != null && partsBlk.Elements.Count > 0) {
                    int rmi = ReadIntField(partsBlk.Elements[0], "render method index");
                    if (rmi >= 0 && rmi < renderMats.Count) {
                        matId = renderMats[rmi];
                        skipMat = renderSkip[rmi];
                    }
                }
                cm.matId = matId;
                cm.skip = skipMat;

                var ibEnum = FindFieldAny(meshEl.Fields, "index buffer type") as TagFieldEnum;
                cm.isStrip = (ibEnum != null && ibEnum.Value == 5);

                if (!skipMat) {
                    var rvBlk = FindBlock(tempEl.Fields, "raw vertices");
                    var riBlk = FindBlock(tempEl.Fields, "raw indices");
                    var ri32Blk = FindBlock(tempEl.Fields, "raw indices32");
                    int vc = (rvBlk != null) ? rvBlk.Elements.Count : 0;
                    int ic16 = (riBlk != null) ? riBlk.Elements.Count : 0;
                    int ic32 = (ri32Blk != null) ? ri32Blk.Elements.Count : 0;
                    if (vc > 0 && (ic16 >= 3 || ic32 >= 3)) {
                        var rp = new float[vc * 3];
                        for (int vi = 0; vi < vc; vi++) {
                            var p = ReadFloatArray(rvBlk.Elements[vi], "position");
                            if (p != null && p.Length >= 3) {
                                rp[vi * 3 + 0] = p[0];
                                rp[vi * 3 + 1] = p[1];
                                rp[vi * 3 + 2] = p[2];
                            }
                        }
                        int[] idx;
                        if (ic16 >= 3) {
                            idx = new int[ic16];
                            for (int k = 0; k < ic16; k++) idx[k] = ReadIntField(riBlk.Elements[k], "word");
                        } else {
                            idx = new int[ic32];
                            for (int k = 0; k < ic32; k++) idx[k] = ReadIntField(ri32Blk.Elements[k], "dword", "word", "index");
                        }
                        cm.rawPos = rp;
                        cm.indices = idx;
                    }
                }
                meshCache[mi] = cm;
            }

            if (cm.skip || cm.rawPos == null || cm.indices == null) continue;

            float sc = ReadFloatField(ig, "scale");
            if (sc <= 0.0001f) sc = 1.0f;
            var fwd = ReadFloatArray(ig, "forward");
            var lft = ReadFloatArray(ig, "left");
            var up  = ReadFloatArray(ig, "up");
            var pos = ReadFloatArray(ig, "position");
            if (fwd == null || lft == null || up == null || pos == null) continue;

            var cb = compBounds[ci];
            float x0 = cb[0], dx = cb[1] - cb[0];
            float y0 = cb[2], dy = cb[3] - cb[2];
            float z0 = cb[4], dz = cb[5] - cb[4];

            int vc2 = cm.rawPos.Length / 3;
            var vMap = new int[vc2];
            for (int vi = 0; vi < vc2; vi++) {
                float lx = x0 + cm.rawPos[vi * 3 + 0] * dx;
                float ly = y0 + cm.rawPos[vi * 3 + 1] * dy;
                float lz = z0 + cm.rawPos[vi * 3 + 2] * dz;
                float wx = pos[0] + sc * (lx * fwd[0] + ly * lft[0] + lz * up[0]);
                float wy = pos[1] + sc * (lx * fwd[1] + ly * lft[1] + lz * up[1]);
                float wz = pos[2] + sc * (lx * fwd[2] + ly * lft[2] + lz * up[2]);
                float sx =  wx * BLAM_TO_METERS;
                float sy =  wz * BLAM_TO_METERS;
                float sz = -wy * BLAM_TO_METERS;

                long gx = (long)Math.Round(sx * INV_GRID) + 500000L;
                long gy = (long)Math.Round(sy * INV_GRID) + 500000L;
                long gz = (long)Math.Round(sz * INV_GRID) + 500000L;
                long key = (gx << 42) | ((gy & 0x1FFFFFL) << 21) | (gz & 0x1FFFFFL);
                int gIdx;
                if (!gridVert.TryGetValue(key, out gIdx)) {
                    gIdx = verts.Count;
                    verts.Add(new float[] { sx, sy, sz });
                    gridVert[key] = gIdx;
                }
                vMap[vi] = gIdx;
            }

            int[] idxArr = cm.indices;
            int step = cm.isStrip ? 1 : 3;
            int limit = cm.isStrip ? (idxArr.Length - 2) : (idxArr.Length - 2);
            for (int k = 0; k < limit; k += step) {
                int i0 = idxArr[k];
                int i1 = cm.isStrip && ((k & 1) == 1) ? idxArr[k + 2] : idxArr[k + 1];
                int i2 = cm.isStrip && ((k & 1) == 1) ? idxArr[k + 1] : idxArr[k + 2];
                if (i0 < 0 || i1 < 0 || i2 < 0 || i0 >= vc2 || i1 >= vc2 || i2 >= vc2) continue;
                int a = vMap[i0], b = vMap[i1], c = vMap[i2];
                if (a == b || b == c || a == c) continue;

                // Deduplicate identical triangles within this BSP
                int t0 = a, t1 = b, t2 = c;
                if (t0 > t1) { int tmp = t0; t0 = t1; t1 = tmp; }
                if (t1 > t2) { int tmp = t1; t1 = t2; t2 = tmp; }
                if (t0 > t1) { int tmp = t0; t0 = t1; t1 = tmp; }
                long tkey = ((long)t0 << 42) | (((long)t1 & 0x1FFFFFL) << 21) | ((long)t2 & 0x1FFFFFL);
                if (!seenTris.Add(tkey)) continue;

                tris.Add(new int[] { a, b, c });
                mats.Add(cm.matId);
            }
        }
    }
#endif

    static void ExtractCollisionBsp(TagElement cbsp, List<int> bspMats,
                                    List<float[]> verts, List<int[]> tris, List<int> mats) {
        var vBlk = FindBlock(cbsp.Fields, "vertices");
        var eBlk = FindBlock(cbsp.Fields, "edges");
        var sBlk = FindBlock(cbsp.Fields, "surfaces");
        if (vBlk == null || eBlk == null || sBlk == null) return;

        int baseV = verts.Count;
        int vCnt = vBlk.Elements.Count;
        for (int vi = 0; vi < vCnt; vi++) {
            var ve = vBlk.Elements[vi];
            foreach (TagField f in ve.Fields) {
                var arr = f as TagFieldElementArraySingle;
                if (arr != null && arr.Data != null && arr.Data.Length >= 3) {
                    float bx = arr.Data[0], by = arr.Data[1], bz = arr.Data[2];
                    verts.Add(new float[] { bx * BLAM_TO_METERS, bz * BLAM_TO_METERS, -by * BLAM_TO_METERS });
                    break;
                }
            }
        }

        int eCnt = eBlk.Elements.Count;
        var sv = new int[eCnt];
        var ev = new int[eCnt];
        var fe = new int[eCnt];
        var re = new int[eCnt];
        var ls = new int[eCnt];
        var rs = new int[eCnt];
        for (int ei = 0; ei < eCnt; ei++) {
            var ee = eBlk.Elements[ei];
            sv[ei] = ReadIntField(ee, "start vertex", "start_vertex");
            ev[ei] = ReadIntField(ee, "end vertex", "end_vertex");
            fe[ei] = ReadIntField(ee, "forward edge", "forward_edge");
            re[ei] = ReadIntField(ee, "reverse edge", "reverse_edge");
            ls[ei] = ReadIntField(ee, "left surface", "left_surface");
            rs[ei] = ReadIntField(ee, "right surface", "right_surface");
        }

        var poly = new List<int>(16);
        int sCnt = sBlk.Elements.Count;
        for (int si = 0; si < sCnt; si++) {
            var se = sBlk.Elements[si];
            int firstEdge = ReadIntField(se, "first edge", "first_edge");
            int matIdx = ReadIntField(se, "material", "material index", "material_index");
            if (firstEdge < 0 || firstEdge >= eCnt) continue;
            int matId = (matIdx >= 0 && matIdx < bspMats.Count) ? bspMats[matIdx] : 0;

            poly.Clear();
            int cur = firstEdge;
            for (int step = 0; step < 64; step++) {
                if (cur < 0 || cur >= eCnt) break;
                if (ls[cur] == si) {
                    if (sv[cur] >= 0 && sv[cur] < vCnt) poly.Add(baseV + sv[cur]);
                    cur = fe[cur];
                } else if (rs[cur] == si) {
                    if (ev[cur] >= 0 && ev[cur] < vCnt) poly.Add(baseV + ev[cur]);
                    cur = re[cur];
                } else {
                    break;
                }
                if (cur == firstEdge) break;
            }
            if (poly.Count >= 3) {
                for (int k = 1; k + 1 < poly.Count; k++) {
                    tris.Add(new int[] { poly[0], poly[k], poly[k + 1] });
                    mats.Add(matId);
                }
            }
        }
    }

    static int ExportScenario(uint gameId, string scnrPath, string outPath) {
        var verts = new List<float[]>();
        var tris = new List<int[]>();
        var mats = new List<int>();
        var bspPaths = new List<TagPath>();

        using (var scnr = new TagFile(TagPath.FromPathAndType(scnrPath, "scnr*"))) {
            var bsps = FindBlock(scnr.Fields, "structure bsps");
            if (bsps != null) {
                foreach (var el in bsps.Elements) {
                    foreach (TagField f in el.Fields) {
                        var tref = f as TagFieldReference;
                        if (tref != null && tref.Path != null) {
                            bspPaths.Add(tref.Path);
                            break;
                        }
                    }
                }
            }
        }

        foreach (var bp in bspPaths) {
            using (var sbsp = new TagFile(bp)) {
                var bspMats = new List<int>();
                var cmBlk = FindBlock(sbsp.Fields, "collision materials");
                if (cmBlk != null) {
                    foreach (var me in cmBlk.Elements) {
                        string mname = "";
                        foreach (TagField f in me.Fields) {
                            var sid = f as TagFieldElementStringID;
                            if (sid != null && !string.IsNullOrEmpty(sid.Data)) {
                                mname = sid.Data; break;
                            }
                            var mr = f as TagFieldReference;
                            if (mr != null && mr.Path != null) {
                                mname = mr.Path.RelativePath; break;
                            }
                        }
                        bspMats.Add(MapMaterialName(mname));
                    }
                }
                var cbBlks = new List<TagFieldBlock>();
                FindBlocksRecursive(sbsp.Fields, cbBlks, 0,
                    "collision bsp", "collision bsps", "large collision bsp", "large collision bsps",
                    "collision_bsp", "collision_bsps", "large_collision_bsp", "large_collision_bsps",
                    "bsp", "bsps");
                foreach (var cbBlk in cbBlks) {
                    foreach (var cbe in cbBlk.Elements) {
                        ExtractCollisionBsp(cbe, bspMats, verts, tris, mats);
                    }
                }
#if H4EK
                ExtractH4InstancedGeometry(sbsp, verts, tris, mats);
#endif
            }
        }

        if (verts.Count == 0 || tris.Count == 0) {
            Console.WriteLine("SKIP (no collision geometry, bsps=" + bspPaths.Count + "): " + scnrPath);
            if (bspPaths.Count > 0) {
                using (var sbsp = new TagFile(bspPaths[0])) {
                    foreach (TagField f in sbsp.Fields) {
                        var ri = f as TagFieldStruct;
                        if (f.DisplayName == "resource interface" && ri != null && ri.Elements.Count > 0) {
                            foreach (TagField rf in ri.Elements[0].Fields) {
                                Console.WriteLine("  ri [{0}] '{1}'", rf.GetType().Name, rf.DisplayName);
                                var rb = rf as TagFieldBlock;
                                if (rb != null) {
                                    Console.WriteLine("    block count=" + rb.Elements.Count);
                                    if (rb.Elements.Count > 0) {
                                        foreach (TagField bf in rb.Elements[0].Fields) {
                                            var cb = bf as TagFieldBlock;
                                            var cs = bf as TagFieldStruct;
                                            Console.WriteLine("      [{0}] '{1}' cnt={2}", bf.GetType().Name, bf.DisplayName, cb != null ? cb.Elements.Count : (cs != null ? cs.Elements.Count : -1));
                                            if (cs != null && cs.Elements.Count > 0) {
                                                foreach (TagField cf in cs.Elements[0].Fields) {
                                                    var ccb = cf as TagFieldBlock;
                                                    Console.WriteLine("        [{0}] '{1}' cnt={2}", cf.GetType().Name, cf.DisplayName, ccb != null ? ccb.Elements.Count : -1);
                                                }
                                            }
                                        }
                                    }
                                }
                                var rs = rf as TagFieldStruct;
                                if (rs != null && rs.Elements.Count > 0) {
                                    foreach (TagField ssf in rs.Elements[0].Fields)
                                        Console.WriteLine("    struct [{0}] '{1}'", ssf.GetType().Name, ssf.DisplayName);
                                }
                            }
                        }
                    }
                }
            }
            return 1;
        }

        float minX = verts[0][0], minY = verts[0][1], minZ = verts[0][2];
        float maxX = minX, maxY = minY, maxZ = minZ;
        foreach (var v in verts) {
            if (v[0] < minX) minX = v[0]; if (v[0] > maxX) maxX = v[0];
            if (v[1] < minY) minY = v[1]; if (v[1] > maxY) maxY = v[1];
            if (v[2] < minZ) minZ = v[2]; if (v[2] > maxZ) maxZ = v[2];
        }

        Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(outPath)));
        using (var bw = new BinaryWriter(File.Create(outPath))) {
            bw.Write(MRAM_MAGIC);
            bw.Write(MRAM_VERSION);
            bw.Write(gameId);
            bw.Write((uint)verts.Count);
            bw.Write((uint)tris.Count);
            bw.Write(minX); bw.Write(minY); bw.Write(minZ);
            bw.Write(maxX); bw.Write(maxY); bw.Write(maxZ);
            foreach (var v in verts) { bw.Write(v[0]); bw.Write(v[1]); bw.Write(v[2]); }
            foreach (var t in tris) { bw.Write(t[0]); bw.Write(t[1]); bw.Write(t[2]); }
            foreach (var m in mats) { bw.Write(m); }
        }
        Console.WriteLine("Exported {0}: {1} verts, {2} tris ({3} BSPs)", Path.GetFileName(outPath), verts.Count, tris.Count, bspPaths.Count);
        return 0;
    }

    static int Main(string[] args) {
        if (args.Length < 4 || (args.Length - 2) % 2 != 0) {
            Console.WriteLine("Usage: ek_mram_exporter.exe <EK_root> <game_id> <scnr1> <out1.mram> [<scnr2> <out2.mram> ...]");
            return 1;
        }
        string ekRoot = args[0];
        uint gameId = uint.Parse(args[1]);

#if HREK || H4EK
        ManagedBlamSystem.Start(ekRoot, null);
#else
        ManagedBlamSystem.InitializeProject(InitializationType.TagsOnly, ekRoot);
#endif
        try {
            int ok = 0;
            for (int i = 2; i < args.Length; i += 2) {
                try {
                    if (ExportScenario(gameId, args[i], args[i + 1]) == 0) ok++;
                } catch (Exception ex) {
                    Console.WriteLine("ERR {0}: {1}", args[i], ex.Message);
                }
            }
            return ok > 0 ? 0 : 2;
        } finally {
            try { ManagedBlamSystem.Stop(); } catch {}
        }
    }
}
