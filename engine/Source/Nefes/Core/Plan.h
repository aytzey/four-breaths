#pragma once
#include "Defs.h"
#include <string_view>

/** The drawing of one valley: where everything lies and how big it is. Core/Land makes ground, water and plants from it. */
namespace nefes
{
constexpr int MapSize = 128;          // tiles; one is 2 m
using Point = std::array<float, 2>;
/** Something round: its middle and radius in tiles, its height in metres. */
struct Round { float x, y, r, h; };
/** A pool above the sea: its middle and radius in tiles, its surface in metres. */
struct Pool { float x, y, r, z; Folk folk; };
/** A pillar of rock around the map, its top in metres. */
struct Crag { float x, y, r, top; Folk folk; };

/** One of the eight ways to lay a square on itself: turned by quarters and perhaps seen in a mirror. The middle of the map stays where it is. */
struct Turn
{
	int8_t a = 1, b = 0, c = 0, d = 1;
	Point at(float x, float y) const { x -= MapSize / 2; y -= MapSize / 2; return { a * x + b * y + MapSize / 2, c * x + d * y + MapSize / 2 }; }
	Turn back() const { return { a, c, b, d }; }
	/** This one first, then the other. */
	Turn then(Turn o) const { return { int8_t(o.a * a + o.b * c), int8_t(o.a * b + o.b * d), int8_t(o.c * a + o.d * c), int8_t(o.c * b + o.d * d) }; }
	/** A bearing (0 north, 90 east) laid down with it. */
	float bearing(float yaw) const;
};
/** A folk's terraces: contours around a place, `reach` tiles away from it, folded by noise. */
struct Terraces
{
	float x, y, reach;
	std::array<float, 4> at, up;          // tiles inward from the edge, and metres, of each step
	float turns, shift, fold;             // ways up lie where a wave around the place peaks
};

/** All places are tiles in the drawing: the river comes from the north, Akar lies in the south-west at the bay, the open sea in the south. `of` lays the map on the drawing.
 *  Each of the others is drawn in a corner of its own (Kor south-east, Kaya north-west, Esin north-east), and their `of` lays the map on that: so a folk's land can stand at any corner.
 *  The numbers here are the valley that was composed by hand and approved (seed 7). draw() moves them about, no further than looks good. */
/** What the years are like in a valley. Every year is drawn around it (Elements). 0 to 1 unless it says otherwise. */
struct Climate
{
	float from = 270;                     // the ruling wind comes from there, on the map: degrees as in Weather, 0 east, 90 south
	float steady = .6f;                   // of the hours in which there is wind, so many are its
	float wind = .45f;                    // how strong it is on an ordinary day
	float snow = .5f, dry = .4f, frost = .5f;                                // how much snow, how dry the summers, how hard and early the cold
};
struct Plan
{
	bool hand = true;                     // composed by hand: nothing about it is looked for by a rule
	uint32_t mould = 7;                   // of the noise that folds the big shapes
	std::array<Turn, 5> of;               // from the map, by folk; Akar and Ortak are the drawing itself
	std::array<Folk, 4> lives = { Folk::Kor, Folk::Akar, Folk::Kaya, Folk::Esin };      // in the south-east, south-west, north-west and north-east of the drawing
	float meadow = 25, slant = 0, broad = 1;                                  // the level middle: how far, and stretched so much along a line
	std::vector<Point> river = { { 78, -60 }, { 73, -30 }, { 70, -12 }, { 67.5f, -4 }, { 68, 4 }, { 70, 11 }, { 69, 18 }, { 65, 25 }, { 59, 31 }, { 52.5f, 36 }, { 47, 42 }, { 43.5f, 49 }, { 41.5f, 56 }, { 38, 63 }, { 33, 69 }, { 28, 75 }, { 24, 82 } };
	float wide = 1;                       // the river
	std::vector<std::array<Point, 2>> fords = { { { { 38.5f, 42 }, { 53, 49.8f } } }, { { { 62.5f, 13.6f }, { 76, 16 } } }, { { { 29, 62 }, { 43, 71 } } } };       // gravel one can walk over
	std::vector<std::array<float, 4>> bay = { { 20, 99, 24, 19 }, { 45, 121, 24, 13 }, { 26, 84, 7, 9 } };                                                         // rounds: middle and both radii
	struct Arm { Point from, to; float r0, r1; };
	std::vector<Arm> arms;                // of the bay, reaching into the land
	float coast = 125.5f, cape = 104;     // the open sea begins south of the one and ends east of the other
	std::vector<Round> isles = { { 23, 93, 5.2f, 1.5f }, { 13, 104, 4.8f, 1.7f }, { 31, 108, 6.2f, 1.6f }, { 17.5f, 117, 4, 1.4f }, { 46, 118, 5.4f, 1.8f }, { -14, 134, 5, 2 }, { 22, 137, 5, 2.5f } };
	float ice = 4.2f, iceFrom = 88;       // the glacier: so many tiles into the map, and south of here

	std::array<Terraces, 4> terraces = { {
		{ 126, 122, 60, { 2, 15, 27, 200 }, { 2.6f, 3, 3.4f, 0 }, 9, .5f, 5.5f }, {},
		{ 5, 3, 64, { 5, 18, 32, 200 }, { 3.2f, 3.8f, 4, 0 }, 11, 1.1f, 6.5f },
		{ 117, 9, 63, { 9, 22, 34, 200 }, { 3.6f, 4.8f, 4.2f, 0 }, 10, 2.2f, 5.5f } } };
	float high = 28, rim = -2.5f;         // the fire mountain, and to which side its rim is open (radians)
	std::vector<Round> summits = { { 146, 106, 24, 21 }, { 150, 134, 20, 15 } };                    // old ones behind it
	std::vector<Point> gorge = { { 47, 40 }, { 41, 35 }, { 35, 32.5f }, { 29.5f, 28 }, { 26, 22 }, { 22.5f, 18.5f } };
	std::vector<Round> mesas = { { 7, 9, 8, 10 }, { 33, 1, 6.5f, 8 }, { 2, 36, 6.5f, 8 }, { -8, 22, 10, 14 }, { 18, -9, 11, 15 } };
	Round cloud = { 131, -5, 36, 57 };    // the sea of clouds; h: so far south it follows the edge of the map
	float brink = 124.5f;                 // where that edge is
	std::vector<Round> pillars = { { 112, 9.5f, 6.4f, 15 }, { 120.5f, 23, 5.4f, 13 }, { 125, 6, 3.4f, 17 }, { 135, 15, 6, 14 }, { 137, 42, 5, 10 } };
	std::vector<std::array<Point, 2>> bridges = { { { { 101, 15 }, { 112, 9.5f } } }, { { { 112, 33 }, { 120.5f, 23 } } } };     // backs of rock out to the pillars
	std::vector<Crag> crags;              // Kaya and Esin, in their own drawings
	std::vector<std::array<Point, 2>> spans = { { { { 104, 24 }, { 116, 21 } } }, { { { 117, 18 }, { 122, 9 } } }, { { { 121, 28 }, { 134, 38 } } } };          // where the clouds make a bridge from rock to rock when Esin's source is awake
	std::vector<Pool> pools = { { 97.5f, 95.5f, 3, 0, Folk::Kor }, { 90, 100, 2.4f, 0, Folk::Kor }, { 106.5f, 84, 2.5f, 0, Folk::Kor }, { 84, 84.5f, 2.1f, 0, Folk::Kor }, { 101, 108.5f, 2.6f, 0, Folk::Kor },
		{ 24, 20, 2.7f, 0, Folk::Kaya }, { 32, 47, 2.3f, 0, Folk::Kaya }, { 53, 93, 2.5f, 0, Folk::Akar }, { 91, 26, 2.2f, 0, Folk::Esin }, { 81, 62, 2.4f, 0, Folk::Ortak } };

	std::vector<Point> vents = { { 88, 112 }, { 112, 88 } };                 // Kor: warm air out of the ground, beside the hot pools
	std::array<float, 5> soil = { 1, 1, 1, 1, 1 };                           // how good it is in the land of each folk, 1 as a rule
	Climate year;

	/** On the map: where one always gets up. Those of a drawn valley are found by Land::make. */
	std::vector<Round> ramps = { { 38, 44, 8, 0 }, { 24, 37, 5, 0 }, { 40, 24, 5, 0 }, { 12, 24, 4.5f, 0 }, { 11, 69, 6, 0 }, { 60, 27, 4, 0 }, { 97, 113, 4, 0 } };

	Plan();
	/** Another valley. Only seed 7 is the one above. */
	void draw(uint32_t seed);
	/** Tiles to the middle of the meadow, places on the drawing; as if it was round. */
	float middle(float x, float y) const;
};
/** A word or a number as the seed of a valley: the same on every machine, whatever its case and the spaces around it. A plain number is itself. */
uint32_t seedOf(std::string_view word);
}
