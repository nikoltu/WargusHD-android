// WargusHD 4.x .wrl layer pack reader
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace relight {

struct WrlHeader {
    char magic[4] = {'W', 'R', 'L', '1'};
    uint32_t recipe_version = 0;
    uint32_t core_version = 0;
    uint64_t source_checksum = 0;
};

struct WrlFrameRecord {
    uint64_t name_hash = 0;
    uint16_t page = 0;
    uint16_t x = 0;
    uint16_t y = 0;
    uint16_t w = 0;
    uint16_t h = 0;
    int16_t offset_x = 0;
    int16_t offset_y = 0;
};

struct WrlPack {
    WrlHeader header;
    std::vector<WrlFrameRecord> frames;
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> normal_rgb;
    std::vector<uint8_t> height_u8;
    std::vector<uint8_t> albedo_rgb;
    std::vector<uint8_t> emission_rgb;
};

bool LoadWrlPack(const std::string &path, WrlPack &out_pack);

} // namespace relight
