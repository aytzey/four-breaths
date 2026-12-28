#pragma once
#include "Town.h"

/** What somebody who lives there knows about a spot: for the card of a click on the ground (UI/NefesHere.cpp). Only reads. Every number comes from the function the town itself goes by. */
namespace nefes
{
struct Here
{
	enum What : uint8_t { Nothing, Tree, Stump, Plants, Boulder, Heap, Water, Soil } what = Nothing;
	int tile = -1, plant = -1, pile = -1, yard = -1;      // plant: Land::plants
	std::string name, kind;                // "Spruce", "grown"
	std::string says;                      // answers the question: how much
	std::vector<std::string> more;         // four at most
	std::string place;                     // the yard it belongs to: "Upper wood, 14 trees, 31 loads left"
	float loads = 0;                       // a tree: if it is felled now; a heap: what lies there
	std::vector<YardKind> may;             // what can be drawn here
};
/** `plant` (of Land::plants) or `pile` (its id): what the hand touched; both -1: the ground itself, and the tree that was felled there. In the calm game Nothing. */
Here hereAt(const Town& t, int tile, int plant = -1, int pile = -1);
}
