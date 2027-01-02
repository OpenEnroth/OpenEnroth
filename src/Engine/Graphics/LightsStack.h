#pragma once

#include <array>

#include "Library/Color/Color.h"
#include "Library/Geometry/Vec.h"

struct StationaryLight {
    Vec3f vPosition {};
    int16_t uRadius = 0;
    Color uLightColor;
    char uLightType = 0;
    int uSectorID = 0;
};

struct MobileLight {
    Vec3f vPosition {};
    int16_t uRadius = 0;
    Color uLightColor;
    char uLightType = 0;
    int16_t field_C = 0;
    int uSectorID = 0;
    int16_t field_10 = 0;
};

/*
struct LightStack<T>
{
  int field_0 = 0;
  char T[400];
  unsigned int uNumLightsActive = 0;
};
*/

struct LightsStack_StationaryLight_ {
    /**
     * @offset 0x4AD385
     */
    LightsStack_StationaryLight_();

    /**
     * @offset 0x4AD3C1
     */
    virtual ~LightsStack_StationaryLight_() { uNumLightsActive = 0; }

    /**
     * @offset 0x4AD39D
     */
    inline unsigned int GetNumLights() { return uNumLightsActive; }

    /**
     * @offset 0x4AD3C8
     */
    bool AddLight(const Vec3f &pos, int sectorId, int16_t radius, Color color, char uLightType);

    std::array<StationaryLight, 400> pLights;
    unsigned int uNumLightsActive = 0;
};

struct LightsStack_MobileLight_ {
    /**
     * @offset 0x467D45
     */
    LightsStack_MobileLight_();

    /**
     * @offset 0x467D81
     */
    virtual ~LightsStack_MobileLight_() { this->uNumLightsActive = 0; }

    /**
     * @offset 0x467D88
     */
    bool AddLight(const Vec3f &pos, int uSectorID, int uRadius, Color color, char uLightType);

    std::array<MobileLight, 400> pLights;
    unsigned int uNumLightsActive = 0;
};
