#pragma once
#include "Town.h"

/** Where things lie. Every good is in a heap somewhere or on a back; nothing is ever taken out of a number (docs/WINTER.md, "Units"). A "place" is a building or a yard, by its id. Owner: sehir. */
namespace nefes
{
void goodsStart(Town& t);                          // what came along, beside the landing
void goodsHour(Town& t);                           // step 4: food goes bad, wood dries or gets wet
void goodsWake(Town& t);                           // after loading: Town::store anew

Pile* pile(Town& t, int id);
const Pile* pile(const Town& t, int id);
inline int placeOf(const Pile& p) { return p.building >= 0 ? p.building : p.yard; }
/** The middle of a place. */
Spot middleOf(const Town& t, int place);
/** Lays so many loads down and answers the id of the heap. In a building or yard they go to its heaps, without a place they lie on the ground at `at`. */
int put(Town& t, int good, float n, Spot at, int place = -1, float fresh = 1, float wet = 0);
/** Up to so many loads from this heap; an empty heap is gone. */
Load take(Town& t, int pile, float n);
/** So many loads from wherever they lie, the nearest first, without anybody carrying them: for the bench and the callings only. Answers how much there was. */
float spend(Town& t, int good, float n, Spot from);

/** A building is taken down: what it was made of, as far as it had been built, and what lay in it stay on its ground. */
void goodsAside(Town& t, const Building& b);

/** A house is built where heaps lie: they move beside it. */
void goodsUnder(Town& t, const Building& b);

/** Days until a heap is spoiled if it stays as damp as it is; a thousand for what keeps for ever. */
float daysLeft(const Town& t, const Pile& p);

/** Loads of a good that lie in a place (good -1: of everything). */
float lies(const Town& t, int place, int good = -1);
/** Of this heap, what somebody is on the way to fetch. */
float promised(const Town& t, int pile);
/** On the way to a place, on backs and in tasks. */
float coming(const Town& t, int place, int good = -1);
/** Loads the place holds in all, if this good belongs there; else 0. A tile of a yard has room for three heaps of four loads. */
float roomOf(const Town& t, int place, int good);
constexpr float TileRoom = 12;
/** What is left of that, with what is coming counted in. */
float roomFor(const Town& t, int place, int good);
/** Portions in a load, 0 for what is neither eaten nor drunk. */
inline float portions(const Town& t, int good) { return t.defs->goods[size_t(good)].portions; }

Json goodsWrite(const Town& t);
void goodsRead(Town& t, const Json& j);
}
