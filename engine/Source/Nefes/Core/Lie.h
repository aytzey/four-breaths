#pragma once
#include "Plan.h"

/** What a valley is like before anybody lives in it. Land::make works it out once from the drawing and the seed; the twelve fields of a town (Life.h) start from it. */
namespace nefes
{
/** MapSize^2 tiles each (Land::at), 0 to 1 unless it says otherwise. */
struct Lie
{
	std::vector<float> depth, strength;   // of the soil
	std::vector<float> warm;              // the fire in the ground: 1 at a vent. Above .4 frost does not stay
	std::vector<float> leak;              // how fast water goes away through it: 1 black rock, 0 clay
	std::vector<float> clay, copper, iron, sand;                            // 0 where there is nothing worth digging for
	std::vector<float> wood;              // how close the trees stand around here, those of the first day
	std::vector<float> bare;              // a slope no root holds: rain and wind carry its soil off
	std::vector<float> hollow;            // metres it lies below the land ten tiles around: smoke and cold gather there. Below 0 on ridges and lips
	std::vector<float> fall;              // metres down to the lowest of the four neighbors
	std::vector<uint8_t> fresh;           // water one can drink: the river down to the bay, pools and ponds
	std::vector<int> down;                // Land::at of that one; -1 where water stands
	std::vector<int> stream;              // Land::at of the next tile down the river; -1 everywhere else
	std::vector<uint8_t> toWater, toShore, toWood, toWarm;                  // tiles on foot to water one can drink, to the bay or the sea, to the edge of a wood, to warm ground; 255: no way, or further
	/** Worth a spade in the first year; the slope is up to Land::steep. */
	bool tillable(size_t i) const { return depth[i] > .4f && strength[i] > .3f; }
	std::vector<Point> vents;             // warm air comes out of the ground here, all year
};
/** A place where a town can begin, and what is true about it. Ways are tiles on foot; 255: there is none. */
struct Landing
{
	Folk folk = Folk::Ortak;
	float x = 0, y = 0;                   // a level place, five tiles across
	int water = 255, shore = 255, wood = 255, warm = 255, middle = 255;      // the way to each; `middle`: to the meadow of the four lands
	int soil = 0, trees = 0, room = 0;    // tiles one can till, trees and places for a building within 20
	float strength = 0, lee = 0;          // of the best 60 of those tiles; shelter from the ruling wind
	float height = 0;                     // metres above the sea
	int clay = 255, copper = 255, iron = 255;                               // as the crow flies
};

/** How far each tile lies in the lee when the wind comes from there (degrees, 0 east, 90 south, as in Weather), 0 to 1. `ground` and `top`: metres, MapSize^2; `top` is the ground with whatever stands on it. One sweep over the map, some .1 ms. */
void shelter(const std::vector<float>& ground, const std::vector<float>& top, float from, std::vector<float>& lee);
}
