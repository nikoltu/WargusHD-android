// WargusHD 4.x .wrl layer pack reader
#include "video/relight/pack.h"

#include <cstring>
#include <fstream>

namespace relight {

template <typename T>
static bool ReadVal(std::ifstream &in, T &val)
{
    return static_cast<bool>(in.read(reinterpret_cast<char *>(&val), sizeof(T)));
}

bool LoadWrlPack(const std::string &path, WrlPack &out_pack)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        return false;
    }

    char magic[4] = {};
    if (!in.read(magic, 4) || std::memcmp(magic, "WRL1", 4) != 0) {
        return false;
    }
    std::memcpy(out_pack.header.magic, magic, 4);
    if (!ReadVal(in, out_pack.header.recipe_version) ||
        !ReadVal(in, out_pack.header.core_version) ||
        !ReadVal(in, out_pack.header.source_checksum)) {
        return false;
    }

    uint32_t frame_count = 0;
    if (!ReadVal(in, frame_count)) {
        return false;
    }
    out_pack.frames.resize(frame_count);
    for (uint32_t i = 0; i < frame_count; ++i) {
        WrlFrameRecord &f = out_pack.frames[i];
        if (!ReadVal(in, f.name_hash) || !ReadVal(in, f.page) ||
            !ReadVal(in, f.x) || !ReadVal(in, f.y) ||
            !ReadVal(in, f.w) || !ReadVal(in, f.h) ||
            !ReadVal(in, f.offset_x) || !ReadVal(in, f.offset_y)) {
            return false;
        }
    }

    if (!ReadVal(in, out_pack.width) || !ReadVal(in, out_pack.height)) {
        return false;
    }
    const size_t n = static_cast<size_t>(out_pack.width) * out_pack.height;
    out_pack.normal_rgb.resize(n * 3);
    out_pack.height_u8.resize(n);
    out_pack.albedo_rgb.resize(n * 3);
    out_pack.emission_rgb.resize(n * 3);

    return in.read(reinterpret_cast<char *>(out_pack.normal_rgb.data()), n * 3) &&
           in.read(reinterpret_cast<char *>(out_pack.height_u8.data()), n) &&
           in.read(reinterpret_cast<char *>(out_pack.albedo_rgb.data()), n * 3) &&
           in.read(reinterpret_cast<char *>(out_pack.emission_rgb.data()), n * 3);
}

} // namespace relight
