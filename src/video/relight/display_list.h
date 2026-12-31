// WargusHD 4.x display list for deferred world relighting
#pragma once

#include <cstdint>
#include <vector>

namespace relight {

enum class DrawKind : uint8_t {
    Terrain = 0,
    Object,
    TeamColor,
    Missile,
    Shadow,
    Unlit
};

struct DisplayItem {
    uint32_t atlas_id = 0;
    uint32_t frame_index = 0;
    int32_t dst_x = 0;
    int32_t dst_y = 0;
    int32_t dst_w = 0;
    int32_t dst_h = 0;
    bool flip_x = false;
    uint32_t tint_rgba = 0xFFFFFFFFu;
    uint8_t alpha = 255;
    DrawKind kind = DrawKind::Object;
    float height_above_ground = 0.0f;
    uint32_t order = 0;
};

class DisplayList {
public:
    void Clear() { items_.clear(); }
    void Push(const DisplayItem &item) { items_.push_back(item); }
    const std::vector<DisplayItem> &Items() const { return items_; }

    void SetRecording(bool on) { recording_ = on; }
    bool IsRecording() const { return recording_; }

private:
    std::vector<DisplayItem> items_;
    bool recording_ = false;
};

inline DisplayList &GetDisplayList()
{
    static DisplayList instance;
    return instance;
}

} // namespace relight
