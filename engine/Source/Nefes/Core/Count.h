#pragma once
#include "Town.h"

/** The Count: how far things go as the town lives now, and what every number is made of (docs/WINTER.md). Only reads. Owner: zanaat. */
namespace nefes
{
/** Food, fuel and water against mouths, rations, hearths and an ordinary year's weather, day by day until the first field can be eaten from, if the town lived by these customs. The page asks again whenever a slider moves. What free hands may still find is not in it: it says how far one gets with what lies there and stands in the fields. */
Reckoning countNow(const Town& t, const Customs& so);
/** The one sentence at the top of the page: how it stands, the worst thing first. */
std::string countSays(const Town& t, const Reckoning& r);
void countMorning(Town& t);                        // Town::reckoning, for whoever wants yesterday's
/** The last one is gone: Town::ending. `sailed`: the name of whoever took the boat; empty: it is the last grave. Called by Lives, and after reading a save that knows of nobody and doesn't say so. */
void lastGone(Town& t, const std::string& sailed);
Json endingWrite(const Town& t);
void endingRead(Town& t, const Json& j);
/** How much of what lies there is far from every fire, 0 to 1: nothing up to 25 tiles, all of it from 35, or one heap at the edge would turn the number over. */
float farOut(const Town& t, Spot at);
/** Fuel from far out has arrived there. */
void countHauled(Town& t, const Load& l, Spot to);
void countHour(Town& t);                           // after the bodies: says when somebody is freezing and the wood won't do
/** The parts of a number the player sees, largest first. `what`: "food", "fuel", "water", "trust", "warm", "fed", "strength" (id: a person), "fire" (id: a building), "yield" (id: a yard) ... */
std::vector<Part> whyOf(const Town& t, const std::string& what, int id);
}
