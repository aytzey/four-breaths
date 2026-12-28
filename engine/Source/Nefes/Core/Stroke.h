#pragma once
#include "Walk.h"
#include <string_view>

/** A technique may be drawn at the bench instead of clicked: four simple strokes (data/strokes.json says which technique takes which). Forgiving: size, place, direction and a shaking hand do not matter. */
namespace nefes
{
enum class Shape : uint8_t { None, Line, Circle, Wave, Zigzag };
extern const char* const ShapeIds[5];      // none line circle wave zigzag
Shape shapeOf(std::string_view id);
/** Whether what was drawn passes for this shape. */
bool passesFor(Shape want, const std::vector<Spot>& drawn);
/** What it looks like most, to say so when it was another one. */
Shape looksLike(const std::vector<Spot>& drawn);
/** The shape as it should be, `n` points inside -1 to 1: the faint line one draws after. */
std::vector<Spot> example(Shape s, int n = 64);
}
