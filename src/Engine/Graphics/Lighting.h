#pragma once

#include "Library/Color/Color.h"

struct LightsStack_StationaryLight_;
struct LightsStack_MobileLight_;
struct RenderBillboard;

extern LightsStack_StationaryLight_ *pStationaryLightsStack;
extern LightsStack_MobileLight_ *pMobileLightsStack;

/**
 * @offset 0x45D698
 */
void DrawLightsDebugOutlines(char bit_one_for_list1__bit_two_for_list2);
int _43F55F_get_billboard_light_level(const RenderBillboard *a1, int uBaseLightLevel);
int GetLightLevelAtPoint(unsigned int uBaseLightLevel, int uSectorID, float x, float y, float z);
Color GetActorTintColor(int max_dim, int min_dim, float distance, int a4, const RenderBillboard *a5);
