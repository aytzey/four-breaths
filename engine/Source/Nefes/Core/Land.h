#pragma once
#include "Lie.h"

namespace nefes
{
/** What the ground is made of. */
enum class Ground : uint8_t { Cimen, Kum, Bazalt, Buz, Asi, Solgun, Kaya, Lav };
struct Plant { std::string mesh; float x, y, turn, size; bool gone = false, away = false; };     // gone: something stands there now; away: a calling took it
/** The dry bed of a stream, from the top down; it runs once the source of its folk is awake. */
struct Stream { std::vector<Point> line; float width; Folk folk; };

/** Two values for each tile and direction, for the page where one chooses a valley. */
struct Chart
{
	static constexpr int Size = 256;
	enum Kind : uint8_t { Dry, River, Sea, Pool, Ice, Clouds, Lava };
	std::vector<float> height;            // metres
	std::vector<Ground> ground;
	std::vector<Folk> region;
	std::vector<Kind> water;
	std::vector<uint8_t> wood;            // 0 to 255: how close the trees stand
};

/** The valley: x grows to the east, y to the south, in tiles. Who lives at which corner is up to the seed. Heights are in metres, the sea is 0. */
struct Land
{
	Plan plan;                        // the drawing it was made from
	std::vector<float> height;        // (MapSize+1)^2 corners
	std::vector<Ground> ground;       // MapSize^2 tiles
	std::vector<Folk> region;         // MapSize^2 tiles
	std::vector<Breath> breath;       // MapSize^2 tiles: what nature gives
	std::vector<Plant> plants;        // trees, bushes and stones; building takes them away
	std::vector<Pool> pools;
	std::vector<Stream> streams;
	std::vector<uint8_t> pond;        // MapSize^2 tiles: 1 where a pool lies
	Lie lie;                          // soil, ore, warmth, hollows, ways to water: what the simulation starts from
	std::vector<Landing> landings;    // three for each folk, Kor, Akar, Kaya, Esin: for the field, for wood and shelter, for its own element (one of them on the meadow where a land is too narrow)
	int hearthX = 62, hearthY = 62;   // north-west tile of the old hearth, 5 x 5
	size_t wildPlants = 0, wildPools = 0;   // so many are nature's; those behind them were called
	uint32_t seed = 1;

	/** One more pool, and none there any more. The ground is up to whoever calls. */
	void spring(const Pool& p);
	void dry(float x, float y);
	void make(uint32_t withSeed);
	float& corner(int x, int y) { return height[size_t(y) * (MapSize + 1) + x]; }
	float corner(int x, int y) const { return height[size_t(y) * (MapSize + 1) + x]; }
	float heightAt(float x, float y) const;
	/** The valley before anybody built, at any place, also far outside of the map: what the view draws finer than the corners. */
	float natural(float x, float y) const;
	/** Tiles to the middle of the river. */
	float river(float x, float y) const;
	/** Tiles into the glacier; negative outside. */
	float glacier(float x, float y) const;
	/** Tiles into the sea of clouds below Esin; negative on the land. */
	float abyss(float x, float y) const;
	/** Whose land it is, at any place, also outside of the map. */
	Folk whose(float x, float y) const;
	/** The middle of the fire mountain. */
	Point mountain() const { return out(Folk::Kor, plan.terraces[0].x, plan.terraces[0].y); }
	/** From the drawing of a folk (of the whole valley: Ortak) to the map, and back. */
	Point out(Folk f, float x, float y) const { return plan.of[size_t(f)].back().at(x, y); }
	Point drawn(Folk f, float x, float y) const { return plan.of[size_t(f)].at(x, y); }
	/** On the map: the river where it crosses this y of the drawing. It comes from the north there and falls over the cliff at -9. */
	Point course(float y) const;
	static bool inside(int x, int y) { return x >= 0 && y >= 0 && x < MapSize && y < MapSize; }
	static size_t at(int x, int y) { return size_t(y) * MapSize + x; }
	/** The highest step between two corners of a tile, in metres. */
	float steep(int x, int y) const;
	/** Water, or the clouds below Esin. */
	bool wet(int x, int y) const { return pond[at(x, y)] || heightAt(x + .5f, y + .5f) < .05f; }
	/** Water one can drink stands or runs on this tile; not the bay, the sea or the clouds. */
	bool fresh(int x, int y) const { return inside(x, y) && lie.fresh[at(x, y)]; }
	/** The steepest tile one still walks up, metres. */
	static constexpr float Climb = 1.2f;
	/** MapSize^2 tiles: 1 where one gets on foot from the hearth, without a path or planks. */
	std::vector<uint8_t> onFoot() const;
	/** The valley as one paints it on a sheet of paper. */
	Chart chart() const;
private:
	void again(float x, float y, float r);
	void mend();
	void pour();
	void grow();
	void survey();
	void settle(const std::vector<uint8_t>& foot, const std::vector<float>& h);
	uint32_t mouldy(uint32_t salt) const { return plan.mould * 31 + salt; }
};

bool stone(const Plant& p);           // or block of ice: whatever does not grow
bool tree(const Plant& p);            // neither bush nor stone: gives wood, holds a slope, keeps the wind off
/** The same smooth noise for everybody, -1 to 1; one wave for each whole number. */
float noise(float x, float y, uint32_t seed);

/** The same numbers for the same seed on every machine. */
struct Dice
{
	uint32_t s;
	explicit Dice(uint32_t seed) : s(seed ? seed : 1) {}
	uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
	float unit() { return float(next() >> 8) / float(1 << 24); }
	float between(float a, float b) { return a + (b - a) * unit(); }
	int below(int n) { return n > 0 ? int(next() % uint32_t(n)) : 0; }
};
}
