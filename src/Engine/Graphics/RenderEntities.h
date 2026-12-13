#pragma once

#include <cstdint>
#include <array>

#include "Engine/Pid.h"

#include "Library/Color/Color.h"
#include "Library/Geometry/Vec.h"

#include "SpriteEnums.h"

class SpriteFrame;
class GraphicsImage;

struct RenderVertexSoft {
    Vec3f vWorldPosition;
    Vec3f vWorldViewPosition;
    Vec2f vWorldViewProj;
    float _rhw = 0;
    float u = 0;
    float v = 0;
    float flt_2C = 0;

    friend bool operator==(const RenderVertexSoft &l, const RenderVertexSoft &r) = default;
};

struct RenderVertexD3D3 {
    Vec3f pos;
    float rhw = 0.0f;
    Color diffuse;
    Vec2f texcoord;
};

struct RenderBillboard {
    Vec2f screenspace_projection_factor;
    GraphicsImage *sprite = nullptr;
    int16_t uPaletteId = 0;
    int uIndoorSectorID = 0;
    BillboardFlags flags;
    Vec3f worldPos;
    Vec2f screenPos;
    int32_t view_space_z = 0;
    float view_space_L2 = 0.0f;
    Pid object_pid;
    uint16_t dimming_level = 0;
    Color sTintColor;
};

struct RenderBillboardD3D {
    enum class OpacityType : uint32_t {
        Transparent = 0,
        Opaque_1 = 1,
        Opaque_2 = 2,
        Opaque_3 = 3,
        NoBlend = 0xFFFFFFFF
    };
    using enum OpacityType;

    GraphicsImage *texture = nullptr;
    unsigned int uNumVertices = 4;
    std::array<RenderVertexD3D3, 4> pQuads;
    OpacityType opacity = Transparent;

    int view_space_z = 0;
    int sParentBillboardID = -1;
    int paletteId = 0;
    float view_space_L2 = 0.0f;
};
