#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>

/*
 * MCC Ray Audio Mesh (.mram) binary format & Blam! Acoustic Material Palette.
 *
 * All coordinates in .mram are in Blam! world space converted to METERS
 * (1 Blam world unit = 3.048 meters), right-handed with +Y UP (Steam Audio
 * convention: steam_x = blam_x * 3.048, steam_y = blam_z * 3.048, steam_z = -blam_y * 3.048).
 */

namespace mcc_ray {

static constexpr uint32_t MRAM_MAGIC   = 0x4D41524D; // "MRAM"
static constexpr uint32_t MRAM_VERSION = 1;
static constexpr float    BLAM_TO_METERS = 3.048f;

enum AcousticMaterialId : int32_t {
    MAT_DEFAULT         = 0,
    MAT_CONCRETE_STONE  = 1,
    MAT_METAL_THICK     = 2,
    MAT_METAL_HOLLOW    = 3,
    MAT_FORERUNNER      = 4,
    MAT_COVENANT_METAL  = 5,
    MAT_WOOD            = 6,
    MAT_GLASS           = 7,
    MAT_DIRT_SAND       = 8,
    MAT_SNOW            = 9,
    MAT_FOLIAGE         = 10,
    MAT_WATER           = 11,
    MAT_FORCE_FIELD     = 12,
    MAT_COUNT           = 13
};

struct AcousticMaterialSpec {
    const char *name;
    float absorption[3];   // Low, Mid, High
    float scattering;      // 0..1
    float transmission[3]; // Low, Mid, High
};

// Physically-based 3-band acoustic properties tuned for Halo environments
static constexpr AcousticMaterialSpec kAcousticMaterials[MAT_COUNT] = {
    // name              absorption (L,M,H)         scat   transmission (L,M,H)
    {"default",          {0.10f, 0.20f, 0.30f}, 0.50f, {0.10f, 0.05f, 0.02f}},
    {"concrete_stone",   {0.05f, 0.07f, 0.08f}, 0.45f, {0.06f, 0.02f, 0.008f}},
    {"metal_thick",      {0.08f, 0.06f, 0.05f}, 0.25f, {0.05f, 0.02f, 0.005f}},
    {"metal_hollow",     {0.14f, 0.08f, 0.06f}, 0.30f, {0.16f, 0.08f, 0.03f}},
    {"forerunner_metal", {0.04f, 0.05f, 0.04f}, 0.20f, {0.04f, 0.015f, 0.005f}},
    {"covenant_metal",   {0.06f, 0.05f, 0.07f}, 0.25f, {0.07f, 0.03f, 0.01f}},
    {"wood",             {0.15f, 0.11f, 0.10f}, 0.55f, {0.22f, 0.12f, 0.05f}},
    {"glass",            {0.18f, 0.06f, 0.04f}, 0.10f, {0.42f, 0.25f, 0.12f}},
    {"dirt_sand",        {0.25f, 0.45f, 0.65f}, 0.85f, {0.04f, 0.01f, 0.003f}},
    {"snow",             {0.45f, 0.75f, 0.90f}, 0.90f, {0.08f, 0.03f, 0.01f}},
    {"foliage",          {0.20f, 0.35f, 0.50f}, 0.80f, {0.85f, 0.75f, 0.60f}},
    {"water",            {0.02f, 0.03f, 0.04f}, 0.15f, {0.60f, 0.45f, 0.30f}},
    {"force_field",      {0.10f, 0.10f, 0.15f}, 0.20f, {0.70f, 0.55f, 0.40f}},
};

struct Vec3f { float x, y, z; };
struct Tri3i { int32_t i0, i1, i2; };

struct AcousticMesh {
    uint32_t game_id = 0;
    std::string map_name;
    std::vector<Vec3f> vertices;
    std::vector<Tri3i> triangles;
    std::vector<int32_t> material_indices;
    float bounds_min[3] = {0, 0, 0};
    float bounds_max[3] = {0, 0, 0};

    void compute_bounds() {
        if (vertices.empty()) return;
        bounds_min[0] = bounds_max[0] = vertices[0].x;
        bounds_min[1] = bounds_max[1] = vertices[0].y;
        bounds_min[2] = bounds_max[2] = vertices[0].z;
        for (const auto &v : vertices) {
            if (v.x < bounds_min[0]) bounds_min[0] = v.x;
            if (v.y < bounds_min[1]) bounds_min[1] = v.y;
            if (v.z < bounds_min[2]) bounds_min[2] = v.z;
            if (v.x > bounds_max[0]) bounds_max[0] = v.x;
            if (v.y > bounds_max[1]) bounds_max[1] = v.y;
            if (v.z > bounds_max[2]) bounds_max[2] = v.z;
        }
    }
};

struct MramHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t game_id;
    uint32_t num_vertices;
    uint32_t num_triangles;
    float    bounds_min[3];
    float    bounds_max[3];
};

static inline bool save_mram(const wchar_t *path, const AcousticMesh &mesh) {
    FILE *f = _wfopen(path, L"wb");
    if (!f) return false;
    MramHeader h{};
    h.magic = MRAM_MAGIC;
    h.version = MRAM_VERSION;
    h.game_id = mesh.game_id;
    h.num_vertices = (uint32_t)mesh.vertices.size();
    h.num_triangles = (uint32_t)mesh.triangles.size();
    memcpy(h.bounds_min, mesh.bounds_min, sizeof(h.bounds_min));
    memcpy(h.bounds_max, mesh.bounds_max, sizeof(h.bounds_max));
    bool ok = fwrite(&h, sizeof(h), 1, f) == 1 &&
              (h.num_vertices == 0 || fwrite(mesh.vertices.data(), sizeof(Vec3f), h.num_vertices, f) == h.num_vertices) &&
              (h.num_triangles == 0 || fwrite(mesh.triangles.data(), sizeof(Tri3i), h.num_triangles, f) == h.num_triangles) &&
              (h.num_triangles == 0 || fwrite(mesh.material_indices.data(), sizeof(int32_t), h.num_triangles, f) == h.num_triangles);
    fclose(f);
    return ok;
}

static inline bool load_mram(const wchar_t *path, AcousticMesh &mesh) {
    FILE *f = _wfopen(path, L"rb");
    if (!f) return false;
    MramHeader h{};
    if (fread(&h, sizeof(h), 1, f) != 1 || h.magic != MRAM_MAGIC || h.version != MRAM_VERSION) {
        fclose(f);
        return false;
    }
    if (h.num_vertices == 0 || h.num_triangles == 0 || h.num_vertices > 5000000 || h.num_triangles > 10000000) {
        fclose(f);
        return false;
    }
    mesh.game_id = h.game_id;
    mesh.vertices.resize(h.num_vertices);
    mesh.triangles.resize(h.num_triangles);
    mesh.material_indices.resize(h.num_triangles);
    memcpy(mesh.bounds_min, h.bounds_min, sizeof(h.bounds_min));
    memcpy(mesh.bounds_max, h.bounds_max, sizeof(h.bounds_max));
    bool ok = fread(mesh.vertices.data(), sizeof(Vec3f), h.num_vertices, f) == h.num_vertices &&
              fread(mesh.triangles.data(), sizeof(Tri3i), h.num_triangles, f) == h.num_triangles &&
              fread(mesh.material_indices.data(), sizeof(int32_t), h.num_triangles, f) == h.num_triangles;
    fclose(f);
    return ok;
}

// Map Halo 1 shader material_type enum (0..32) + shader name heuristics -> AcousticMaterialId
static inline int32_t map_halo1_material(uint16_t mat_type, const char *shader_name) {
    switch (mat_type) {
        case 0:  return MAT_DIRT_SAND;      // dirt
        case 1:  return MAT_DIRT_SAND;      // sand
        case 2:  return MAT_CONCRETE_STONE; // stone
        case 3:  return MAT_SNOW;           // snow
        case 4:  return MAT_WOOD;           // wood
        case 5:  return MAT_METAL_HOLLOW;   // metal_hollow
        case 6:  return MAT_METAL_HOLLOW;   // metal_thin
        case 7:  return MAT_METAL_THICK;    // metal_thick
        case 8:  return MAT_DEFAULT;        // rubber
        case 9:  return MAT_GLASS;          // glass
        case 10: return MAT_FORCE_FIELD;    // force_field
        case 22: return MAT_WATER;          // water
        case 23: return MAT_FOLIAGE;        // foliage
        default: break;
    }
    if (shader_name && shader_name[0]) {
        if (strstr(shader_name, "forerunner") || strstr(shader_name, "halo")) return MAT_FORERUNNER;
        if (strstr(shader_name, "cov") || strstr(shader_name, "covenant")) return MAT_COVENANT_METAL;
        if (strstr(shader_name, "glass") || strstr(shader_name, "window")) return MAT_GLASS;
        if (strstr(shader_name, "snow") || strstr(shader_name, "ice")) return MAT_SNOW;
        if (strstr(shader_name, "metal") || strstr(shader_name, "steel") || strstr(shader_name, "panel")) return MAT_METAL_HOLLOW;
        if (strstr(shader_name, "stone") || strstr(shader_name, "rock") || strstr(shader_name, "concrete")) return MAT_CONCRETE_STONE;
        if (strstr(shader_name, "wood")) return MAT_WOOD;
        if (strstr(shader_name, "dirt") || strstr(shader_name, "sand") || strstr(shader_name, "grass")) return MAT_DIRT_SAND;
        if (strstr(shader_name, "water")) return MAT_WATER;
    }
    return MAT_DEFAULT;
}

// Native C++ Halo CE (.map) Collision BSP extractor (direct, zero external tools needed!)
static inline bool extract_halo1_map(const wchar_t *map_path, AcousticMesh &out_mesh) {
    FILE *f = _wfopen(map_path, L"rb");
    if (!f) return false;
    uint32_t hdr[16]{};
    if (fread(hdr, 4, 16, f) != 16) { fclose(f); return false; }
    // 'head' = 0x68656164, ver = 13 (0xD), engine_id = 0 (Halo CE MCC)
    if (hdr[0] != 0x68656164 || hdr[1] != 0x0D || hdr[3] != 0) { fclose(f); return false; }
    uint32_t idx_off = hdr[4], idx_size = hdr[5];
    if (idx_off == 0 || idx_size < 64 || idx_size > 128u * 1024u * 1024u) { fclose(f); return false; }

    std::vector<uint8_t> tag_data(idx_size);
    if (_fseeki64(f, idx_off, SEEK_SET) != 0 || fread(tag_data.data(), 1, idx_size, f) != idx_size) {
        fclose(f);
        return false;
    }
    auto rd32 = [&](const std::vector<uint8_t> &buf, size_t off) -> uint32_t {
        if (off + 4 > buf.size()) return 0;
        uint32_t v; memcpy(&v, buf.data() + off, 4); return v;
    };
    auto rd16 = [&](const std::vector<uint8_t> &buf, size_t off) -> uint16_t {
        if (off + 2 > buf.size()) return 0;
        uint16_t v; memcpy(&v, buf.data() + off, 2); return v;
    };
    auto rd_f32 = [&](const std::vector<uint8_t> &buf, size_t off) -> float {
        if (off + 4 > buf.size()) return 0.0f;
        float v; memcpy(&v, buf.data() + off, 4); return v;
    };

    uint32_t tag_arr_ptr = rd32(tag_data, 0);
    uint32_t scnr_id     = rd32(tag_data, 4);
    uint32_t tag_count   = rd32(tag_data, 12);
    if (tag_arr_ptr < 0x28 || tag_count == 0 || tag_count > 65536) { fclose(f); return false; }
    uint32_t magic = tag_arr_ptr - 0x28;

    uint32_t scnr_idx = scnr_id & 0xFFFFu;
    if (scnr_idx >= tag_count) { fclose(f); return false; }
    uint32_t scnr_ptr = rd32(tag_data, 0x28 + scnr_idx * 32 + 20);
    if (scnr_ptr < magic) { fclose(f); return false; }
    size_t scnr_off = scnr_ptr - magic;

    uint32_t bsp_cnt = rd32(tag_data, scnr_off + 0x5A4);
    uint32_t bsp_ptr = rd32(tag_data, scnr_off + 0x5A8);
    if (bsp_cnt == 0 || bsp_cnt > 64 || bsp_ptr < magic) { fclose(f); return false; }

    out_mesh = AcousticMesh{};
    out_mesh.game_id = 1; // MCC_GAME_HALO1

    for (uint32_t b = 0; b < bsp_cnt; ++b) {
        size_t boff = (bsp_ptr - magic) + b * 32;
        uint32_t bsp_start = rd32(tag_data, boff + 0);
        uint32_t bsp_size  = rd32(tag_data, boff + 4);
        uint32_t bsp_magic = rd32(tag_data, boff + 8);
        if (bsp_size < 256 || bsp_size > 128u * 1024u * 1024u) continue;

        std::vector<uint8_t> bsp_buf(bsp_size);
        if (_fseeki64(f, bsp_start, SEEK_SET) != 0 || fread(bsp_buf.data(), 1, bsp_size, f) != bsp_size)
            continue;

        uint32_t sbsp_ptr = rd32(bsp_buf, 0);
        if (sbsp_ptr < bsp_magic || (sbsp_ptr - bsp_magic) + 0xC0 > bsp_size) continue;
        size_t sbsp_off = sbsp_ptr - bsp_magic;

        uint32_t cmat_cnt = rd32(bsp_buf, sbsp_off + 0xA4);
        uint32_t cmat_ptr = rd32(bsp_buf, sbsp_off + 0xA8);
        uint32_t cbsp_cnt = rd32(bsp_buf, sbsp_off + 0xB0);
        uint32_t cbsp_ptr = rd32(bsp_buf, sbsp_off + 0xB4);
        if (cbsp_cnt == 0 || cbsp_ptr < bsp_magic) continue;

        // Build material table for this BSP
        std::vector<int32_t> bsp_mats(cmat_cnt, MAT_DEFAULT);
        if (cmat_cnt > 0 && cmat_ptr >= bsp_magic) {
            size_t cm_off = cmat_ptr - bsp_magic;
            for (uint32_t m = 0; m < cmat_cnt; ++m) {
                size_t mo = cm_off + m * 20;
                uint32_t shdr_name_ptr = rd32(bsp_buf, mo + 4);
                uint32_t shdr_tid      = rd32(bsp_buf, mo + 12);
                const char *sname = "";
                if (shdr_name_ptr >= magic && (shdr_name_ptr - magic) < tag_data.size()) {
                    sname = reinterpret_cast<const char *>(tag_data.data() + (shdr_name_ptr - magic));
                }
                uint16_t mat_type = 0xFFFF;
                uint32_t tidx = shdr_tid & 0xFFFFu;
                if (tidx < tag_count) {
                    uint32_t sptr = rd32(tag_data, 0x28 + tidx * 32 + 20);
                    if (sptr >= magic && (sptr - magic) + 0x24 <= tag_data.size()) {
                        mat_type = rd16(tag_data, (sptr - magic) + 0x22);
                    }
                }
                bsp_mats[m] = map_halo1_material(mat_type, sname);
            }
        }

        size_t cbsp_off = cbsp_ptr - bsp_magic;
        uint32_t s_cnt = rd32(bsp_buf, cbsp_off + 5 * 12 + 0);
        uint32_t s_ptr = rd32(bsp_buf, cbsp_off + 5 * 12 + 4);
        uint32_t e_cnt = rd32(bsp_buf, cbsp_off + 6 * 12 + 0);
        uint32_t e_ptr = rd32(bsp_buf, cbsp_off + 6 * 12 + 4);
        uint32_t v_cnt = rd32(bsp_buf, cbsp_off + 7 * 12 + 0);
        uint32_t v_ptr = rd32(bsp_buf, cbsp_off + 7 * 12 + 4);
        if (s_cnt == 0 || e_cnt == 0 || v_cnt == 0) continue;
        if (s_ptr < bsp_magic || e_ptr < bsp_magic || v_ptr < bsp_magic) continue;

        size_t s_off = s_ptr - bsp_magic;
        size_t e_off = e_ptr - bsp_magic;
        size_t v_off = v_ptr - bsp_magic;
        if (s_off + (size_t)s_cnt * 12 > bsp_size ||
            e_off + (size_t)e_cnt * 24 > bsp_size ||
            v_off + (size_t)v_cnt * 16 > bsp_size) continue;

        int32_t base_v = (int32_t)out_mesh.vertices.size();
        out_mesh.vertices.reserve(out_mesh.vertices.size() + v_cnt);
        for (uint32_t vi = 0; vi < v_cnt; ++vi) {
            float bx = rd_f32(bsp_buf, v_off + vi * 16 + 0);
            float by = rd_f32(bsp_buf, v_off + vi * 16 + 4);
            float bz = rd_f32(bsp_buf, v_off + vi * 16 + 8);
            // Blam! (+Z up, 1 unit = 3.048 m) -> Steam Audio (+Y up, meters)
            out_mesh.vertices.push_back({bx * BLAM_TO_METERS, bz * BLAM_TO_METERS, -by * BLAM_TO_METERS});
        }

        // Walk each surface's half-edge loop to fan-triangulate the polygon!
        // Halo 1 collision surface (12 bytes): u32 plane, u32 first_edge, u8 flags, i8 breakable_surf, i16 material
        // Halo 1 collision edge (24 bytes): u32 start_vert, u32 end_vert, u32 fwd_edge, u32 rev_edge, u32 left_surf, u32 right_surf
        std::vector<int32_t> poly;
        poly.reserve(16);
        for (uint32_t si = 0; si < s_cnt; ++si) {
            uint32_t first_edge = rd32(bsp_buf, s_off + si * 12 + 4);
            uint8_t  flags      = bsp_buf[s_off + si * 12 + 8];
            int16_t  mat_idx    = (int16_t)rd16(bsp_buf, s_off + si * 12 + 10);
            if (flags & 0x02) continue; // skip invisible/sky surfaces if flagged
            if (first_edge >= e_cnt) continue;

            int32_t mat_id = (mat_idx >= 0 && (uint32_t)mat_idx < bsp_mats.size()) ? bsp_mats[mat_idx] : MAT_DEFAULT;
            poly.clear();
            uint32_t cur = first_edge;
            for (int step = 0; step < 64; ++step) {
                uint32_t sv = rd32(bsp_buf, e_off + cur * 24 + 0);
                uint32_t ev = rd32(bsp_buf, e_off + cur * 24 + 4);
                uint32_t fe = rd32(bsp_buf, e_off + cur * 24 + 8);
                uint32_t re = rd32(bsp_buf, e_off + cur * 24 + 12);
                uint32_t ls = rd32(bsp_buf, e_off + cur * 24 + 16);
                uint32_t rs = rd32(bsp_buf, e_off + cur * 24 + 20);
                if (ls == si) {
                    if (sv < v_cnt) poly.push_back(base_v + (int32_t)sv);
                    cur = fe;
                } else if (rs == si) {
                    if (ev < v_cnt) poly.push_back(base_v + (int32_t)ev);
                    cur = re;
                } else {
                    break;
                }
                if (cur == first_edge || cur >= e_cnt) break;
            }
            if (poly.size() >= 3) {
                for (size_t k = 1; k + 1 < poly.size(); ++k) {
                    out_mesh.triangles.push_back({poly[0], poly[k], poly[k + 1]});
                    out_mesh.material_indices.push_back(mat_id);
                }
            }
        }
    }

    fclose(f);
    out_mesh.compute_bounds();
    return !out_mesh.triangles.empty();
}

} // namespace mcc_ray
