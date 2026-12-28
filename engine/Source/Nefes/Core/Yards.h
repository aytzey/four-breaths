#pragma once
#include "Town.h"

/** What is drawn on the land: fields, woods, stores, drying yards, burial terraces, patches to gather on, banks to fish from, pits to dig in; and what is gathered without any (docs/WINTER.md, "Yards"). Owner: ocak. */
namespace nefes
{
void yardsStart(Town& t);                          // reads data/crops.json into Town::crops
void yardsHour(Town& t);                           // crops grow, freeze, rot; woods seed themselves

// The verbs: "" or why not.
std::string yardsDraw(Town& t, YardKind kind, const std::vector<int>& tiles, int into);     // into: a yard of the same kind it is added to, -1 a new one
std::string yardsRub(Town& t, const std::vector<int>& tiles);
std::string yardsCrop(Town& t, int yard, int crop);
std::string yardsSpare(Town& t, int yard, bool yes);
std::string yardsTakes(Town& t, int yard, const std::vector<uint8_t>& goods);
std::string yardsFirst(Town& t, int yard, int good);
std::string yardsKeep(Town& t, int yard, int loads);

/** The next piece of work in this yard for this person (Till, Sow, Tend, Harvest, Fell, Gather, Fish ...), with tile, hours, skill, urgency; or a task that is None. A tile somebody is about already is left out: held() of Work.h. */
Task yardsTask(const Town& t, const Yard& y, const Person& p);
/** Where a good comes from that isn't in the store: for the player, before a house is laid. `Asks`: from a yard or a workshop the Keeper has to see to first. */
struct Source { enum How { Comes, Asks, Nowhere } how = Nowhere; std::string says = "Nobody here knows where to get it."; };
Source sourceOf(const Town& t, int good);
/** Somebody can walk to this tile from the hearth. */
bool onFoot(const Town& t, int tile);
/** Trees that can still be felled there: grown, and within reach on foot. */
int standing(const Town& t, const Yard& y);
/** The grown trees of a wood and what they give, also of one that is spared. */
struct Stand { int trees = 0; float loads = 0; };
Stand standOf(const Town& t, const Yard& y);
/** Loads of logs from a tree of this size (Plant::size), as many of wood once they are split. */
float treeGives(float size);
/** Its stump can be seen: nothing stands on it, and no field or storage lies there. */
bool stump(const Town& t, const Felled& f);
/** Town::day on which a felled tree is as big as before and may be felled again. */
double grownAgain(const Felled& f);
/** Why a yard of this kind cannot be drawn on this tile, or "". */
std::string yardsMay(const Town& t, YardKind kind, int tile);
/** What people who go out with empty hands find on this tile, by the table they go by. What is left is counted for the whole town (Town::picked); marked ground has its own: findsAt. */
struct Loose
{
	int good = -1;
	float left = 0, most = 0;              // loads, this season
	bool asked = false;                    // brought only when a building or a workshop waits for it
	bool endless = false;
	bool tree = false;                     // it comes from a tree
	bool now = false;                      // somebody who looks now finds some
	double again = 0;                      // Town::day of the next season that has it
};
std::vector<Loose> looseAt(const Town& t, int tile);
/** Nothing to do there now: a wood without a tree to fell or a stump to plant, a patch or a bank that is picked clean, under snow or has given enough, a pit when as much lies ready as was asked for. Such a yard lets its hands go. */
bool idleWood(const Town& t, const Yard& y);
/** What marked ground gives this season, in loads: `left` of `all`; `back`: Town::day from which on there is all of it again. Free hands have a stock of their own around the town, Town::picked. */
struct Find { int good = -1; float left = 0, all = 0; double back = 0; };
/** On these tiles, whether they are drawn or not: under bushes and trees, and fish where the water is in reach. Nothing where snow lies. With a kind only what a yard of that kind would give; stone, clay and sand only for `Dig`, and there `left` is what still comes fast: a boulder's stone, and the season's share of the ground. */
std::vector<Find> findsAt(const Town& t, const std::vector<int>& tiles, YardKind kind = YardKind::Count);
/** The same for all of a patch, a fishing spot or a pit; what is picked clean is in it, too, with nothing left. */
std::vector<Find> findsOf(const Town& t, const Yard& y);
/** So near to the water, sweet or salt, that one can fish from there. */
bool bank(const Town& t, int tile);
/** So many loads of it are dug at most in this pit: what the Keeper has set (Yard::keep), else by the room there is. More only while a house waits for it. */
float digKeeps(const Town& t, const Yard& y, int good);
/** The boulder that lies on this tile, by Land::plants, or -1; the loads of stone such a one holds, and what is left in this one. */
int rockOn(const Town& t, int tile);
float rockHolds(const Plant& p);
float rockLeft(const Town& t, int plant);
/** Takes so many loads from it and says how many there were. With the last of them it is gone. */
float rockTake(Town& t, int plant, float most);
/** Something to gather, fish or draw within reach, for somebody with free hands. */
Task gatherTask(const Town& t, const Person& p);
/** In a hungry town, and fewer than one in eight are at a site or out for what it lacks: one more may build before looking for food. */
bool sitesFirst(const Town& t);
/** Belongs to a house that lives on fish, like the Smoke Loft: whatever they fish (Do::Fish), they fish with nets. The views may ask. */
bool netter(const Town& t, const Person& p);
/** The hands of a house that lives on fish go out with nets when it has none left to work on; None for everybody else. */
Task netsTask(const Town& t, const Person& p);
/** Something to eat from the land for somebody who has gone without a bowl, whatever their work is: a ripe tile of any field, else fish, berries, eggs, mushrooms. */
Task foodTask(const Town& t, const Person& p);
/** That task is done: the tile changes, and what came of it is laid down with put() of Goods.h. */
void yardsDone(Town& t, Person& p, const Task& task);
/** A house is built on tiles of yards: they are no longer part of them. */
void yardsUnder(Town& t, const Building& b);

/** Portions of this good that are left alone as seed: one for each tile of a field that waits to be sown with it. Eaten only by those whose hunger is above .3. */
float seedKept(const Town& t, int good);
/** Portions a sown tile will bring as it stands now: crop x soil x how damp and frost suited it x tended. 0 where nothing is sown. */
float yieldOf(const Town& t, int tile);
/** What that would be if this crop were sown there now, tended well, and the ground stayed as damp as it is. */
float yieldIf(const Town& t, int tile, int crop);
/** Sown, and so dry that it brings less with every day and withers in the end. */
bool thirsty(const Town& t, int tile);
/** Days until it withers if it stays as dry as it is; 99: it comes to its harvest. */
float lasts(const Town& t, int tile);
/** Where the hands of this field would draw water for it; -1: the stream is too far away. */
int waterFor(const Town& t, const Yard& y);
/** For somebody with a load of water on the back who works on a field that comes before all else: where to pour it. */
Task pourTask(const Town& t, const Person& p);
/** Days until it can be harvested, as it grows now; 0: it is ripe, below 0: never. */
float ripeIn(const Town& t, int tile);
/** How a field stands: how many of its tiles are sown and ripe, how far the sown ones are (0 to 1), days until the first can be cut, and the portions it will bring when it is tended from now on, without next year's seed;
 *  `could`: those of the tiles that lie empty, sown with what was chosen for it. */
struct Growth { int sown = 0, ripe = 0; float grown = 0, days = 0, brings = 0, could = 0; };
Growth growthOf(const Town& t, const std::vector<int>& tiles, int crop);
/** Portions the whole town eats in a day by its customs of today. */
float eatenADay(const Town& t);
/** The next place to stand at where there is water one can drink, a tile one can walk to from there; -1: none within so many tiles. */
int bankNear(const Town& t, Spot from, int most);
/** How foul the water is that one takes there. */
float foulAt(const Town& t, int bank);
/** Where boats land: whoever leaves, leaves from here. */
Spot boatFrom(const Town& t);

Json yardsWrite(const Town& t);
void yardsRead(Town& t, const Json& j);
}
