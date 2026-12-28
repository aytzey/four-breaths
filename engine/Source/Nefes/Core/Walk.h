#pragma once
#include "Land.h"

/** Finding the way for people, over paths where there are any. */
namespace nefes
{
struct Spot { float x = 0, y = 0; };

struct Walk
{
	std::vector<float> cost;               // MapSize^2: what a tile takes to cross. A path 1, grass 1.8 and up, water Wade; a house, or water too deep (look in People.h), so much that only somebody shut in goes there

	/** Looks again at the tiles x0..x1, y0..y1, after something changed there. */
	void look(const Land& land, const std::vector<uint8_t>& path, const std::vector<int>& taken, int x0 = 0, int y0 = 0, int x1 = MapSize - 1, int y1 = MapSize - 1);
	bool open(int x, int y) const { return Land::inside(x, y) && cost[Land::at(x, y)] < Blocked; }
	/** The nearest place where one can stand and get away from; the place itself when it is one, or when there is none within 12 tiles. */
	Spot ground(Spot s) const;
	/** The points to walk to one after the other, with rounded corners; the last one is `to`. There is always a way. `aside` shifts it a little, so that people do not walk in one line. */
	std::vector<Spot> find(Spot from, Spot to, Spot aside = {});

	/** Which piece of connected ground this is: only within the same one can everything be reached dry-footed. 0: nowhere to stand. */
	int piece(Spot s) const;
	/** Shut in between walls or water: a piece too small to live in. */
	bool shut(Spot s) const { return room(s) < 40; }
	int room(Spot s) const { const int k = piece(s); return sizes[size_t(k)]; }      // tiles of that piece
	/** How far every tile is from a place many go to: worked out once, then every way to or from it costs next to nothing. */
	struct Map { int place = -1, goal = -1, version = -1; std::vector<uint16_t> far; };       // far: ten times the cost, Never where one does not get to
	static constexpr uint16_t Never = 65535;
	const Map& around(int place, Spot goal);
	/** Like find, along the map of the place where the way ends, or where it begins (`back`). */
	std::vector<Spot> along(const Map& m, bool back, Spot from, Spot to, Spot aside = {});
	void forget(int place) { std::erase_if(maps, [&](const Map& m) { return m.place == place; }); }

	static constexpr float Blocked = 20;
	static constexpr float Wade = 30, Deep = .6f;       // through water up to so many metres deep one wades, at the same price on every way; anything dearer only somebody shut in goes through
	int left = 0;                          // so many tiles may still be looked at in this step
	int version = 0;                       // goes up when the cost of a tile may have changed
private:
	static constexpr float Shut = 1000;
	bool passes(int x, int y) const { return Land::inside(x, y) && cost[Land::at(x, y)] <= Wade; }
	bool straight(Spot a, Spot b, float most) const;
	bool search(int start, int goal, std::vector<int>& tiles);
	std::vector<Spot> smooth(Spot from, Spot to, Spot aside, const std::vector<int>& tiles) const;
	std::vector<float> far;                // the search's own notes; `seen` tells which are of this round
	std::vector<uint32_t> seen;
	std::vector<int> before;
	uint32_t round = 0;
	std::vector<Map> maps;
	mutable std::vector<uint16_t> pieces;
	mutable std::vector<int> sizes;        // tiles of each piece
	mutable int piecesOf = -1;             // the version they were worked out for
};
}
