#pragma once
#include "Core/Walk.h"
#include <functional>

/** The valley as a painted map on paper, worked out from the land alone (docs/BEGINNINGS.md, "Where?"): washes, ink ridges, mist. Plain C++ without Unreal, so that it can be tried with g++. */
namespace valley
{
struct Sheet { int w = 0, h = 0; std::vector<uint8_t> bgra; };
/** `share(n, f)` calls f(0) to f(n - 1), side by side if it likes. */
using Share = std::function<void(int, const std::function<void(int)>&)>;
/** The same sheet before anybody painted on it. */
Sheet bare(int w, int h, const Share& share);
Sheet paint(const nefes::Land& land, int w, int h, const Share& share);
/** Where a place of the land lies on the sheet, 0 to 1. */
nefes::Spot on(const nefes::Land& land, float x, float y);
}
