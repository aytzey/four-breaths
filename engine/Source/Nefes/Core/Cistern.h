#pragma once
#include "Town.h"

/** What fills a cistern: a channel from the stream, else what rain and thaw bring down a slope. Nobody carries into it (docs/WINTER.md, "Cistern"). Only the winter game. */
namespace nefes
{
struct Feed
{
	float way = 1e9f;                      // tiles of channel from water one can drink; each metre it lies higher counts as two
	int from = -1;                         // the tile of that water
	std::vector<int> above;                // tiles whose rain and snow run into it, its own roof among them
	bool stream() const { return from >= 0; }
	bool enough() const;                   // else it may not be built there
	float days(float room) const;          // from empty to full, in ordinary weather
};
bool isCistern(const Town& t, const BuildingDef& d);
Feed feedOf(const Town& t, const BuildingDef& d, int x, int y, int turn);
void cisternsHour(Town& t);
/** For whoever holds one in the hand: "Fills in two days." */
std::string cisternHint(const Town& t, int def, int x, int y, int turn);
/** How full it is, 0 to 1. */
float cisternLevel(const Town& t, const Building& b);
/** For its card: how much there is and how long that lasts, where it comes from, who drinks it. */
std::vector<std::string> cisternSays(const Town& t, const Building& b);
}
