#pragma once
#include "Walk.h"
#include <array>
#include <map>
#include <string>

/** What the town of docs/SURVIVAL.md is made of. Plain data: Town (Town.h) holds one of each list, the core fills them, the views read them. Ids are given once and never used again. */
namespace nefes
{
/** The four elements on every tile, MapSize^2 each, 0 to 1 unless it says otherwise. One whole field is worked out each minute, in turn. Saved: all but fire, light, smoke and lee, which follow from the rest within minutes. */
struct Fields
{
	std::vector<float> fire;               // how much of a fire reaches this place, walls and stone foot counted in
	std::vector<float> light;              // at night, by fires and lamps
	std::vector<float> blaze;              // a loose fire burns here
	std::vector<float> fuel;               // what a loose fire would find: dry grass, thatch, wood
	std::vector<float> damp;               // 0 dust, .5 good for sowing, 1 mud
	std::vector<float> water;              // metres of water lying here beside river and pools: flood, channel, puddle
	std::vector<float> snow;               // metres
	std::vector<float> foul;               // of the water, or the ground
	std::vector<float> depth;              // of the soil: lost for good when it is carried off, built up slowly
	std::vector<float> strength;           // of the soil: crops take it, ash, beans and rest give it back
	std::vector<float> smoke;              // in the air
	std::vector<float> lee;                // 0 open to the wind of this hour, 1 quite still
	std::vector<int> burns;                // Land::at of the tiles with a loose fire: where `blaze` is above 0
};

/** A pure function of the seed and the day (Elements.h: weatherAt), never saved. */
struct Weather
{
	float cold = 0;                        // 0 a mild day, 1 the worst night of a hard winter
	float wind = .3f, from = 270;          // 0 still to 1 storm; degrees it comes from, 0 = east, 90 = south
	float rain = 0;                        // snow when cold is above .5
	float sun = 1;
};

/** Everything bad has a cause, and that has one too. Written with because() of Because.h; kept for the whole game, except those nothing points to any more. */
struct Cause
{
	int id = 0;
	std::string key;                       // entry in data/causes.json: the sentence and what would have helped
	double day = 0;
	int person = -1, building = -1, yard = -1, good = -1;
	float x = -1, y = -1, much = 0;
	int because = -1;                      // Cause::id
	bool ours = false;                     // it was in the Keeper's hands; says the entry
};
/** One part of a number, for "why?". */
struct Part { std::string text; float much = 0; int cause = -1; float x = -1, y = -1; std::string would; };      // would: what would have helped, for a chain

struct FireAt
{
	enum State : uint8_t { Out, Embers, Low, Burning, Fierce } state = Out;
	int id = 0, building = -1;             // -1: in the open
	float x = 0, y = 0;
	float fuel = 0;                        // loads on it; how many hours they last follows from its state (Elements.h: hoursLeft)
	float green = 0, coal = 0;             // 0 to 1: how much of the fuel is wet wood (smokes), how much is charcoal
	bool banked = false;                   // under ash for the night
	int minder = -1;                       // Person::id who sits with it
	int from = -1;                         // the building its coal came from: coal-kin. -1: a struck one, or the first
	int why = -1;                          // Cause::id of its present state, when that is bad
	State want = Out;                      // how it should burn at this hour, by the cold, the customs and the work; Out: nobody needs it now
	bool asked = false;                    // it is out and somebody is to light it
	float ate = 0;                         // loads since the spring
	float blown = 0;                       // so many of them only because of the wind: in a sheltered place it would not have eaten them
};

/** A heap of one good, lying somewhere. One load is what a grown person carries; Good::portions says how many meals or draughts that is. Heaps of one good at the same place are one when they differ by less than .2 in `fresh` and `wet`. Town::store holds the sums of all heaps. What is promised of a heap is asked of Goods.h: promised(). */
struct Pile
{
	int id = 0, good = -1;
	float n = 0;                           // loads
	float x = 0, y = 0;
	int building = -1, yard = -1;          // where it is stored; both -1: just lies there
	float fresh = 1;                       // 0: gone bad
	float wet = 0;
};

enum class YardKind : uint8_t { Field, Wood, Store, Drying, Burial, Gather, Fish, Dig, Count };      // Gather: bushes and trees; Fish: a bank; Dig: stone, clay and sand; Count is none, and in no save
/** The number of a yard is never that of a building: a "place" is either. */
struct Yard
{
	int id = 0;
	YardKind kind = YardKind::Field;
	std::string name;
	std::vector<int> tiles;                // Land::at
	int crop = -1;                         // Field: Town::crops
	bool spare = false;                    // Wood: nothing is cut here
	int first = -1;                        // Gather, Dig: the good they look for before everything else; -1: no wish
	int keep = -1;                         // Dig: so many loads of each good shall lie ready; -1: by the room there is (digKeeps)
	std::vector<uint8_t> takes;            // Store: by good; empty: everything
	int hands = 0, urgency = 1;            // wanted; 0 when there is time, 1, 2 first of all
	std::vector<int> people;
	std::string says;                      // one line, what it lacks
	std::array<std::map<int, float>, 2> brought{};      // Gather, Fish, Dig: loads by good, today and yesterday
	int why = -1;
	double thirst = -1;                    // Field: Town::day on which a tenth of it was found thirsty; -1: no drought. It is told once
};
/** What stands on a tile of a field. */
struct Sown { int8_t crop = -1; bool tilled = false; float grown = 0, tended = 0; int name = -1; float fair = 0; };   // name: Town::graves, a bed with somebody's ash; fair: how much of `grown` went well, by damp and frost

/** A tree that was cut. It seeds itself and is as big as before after three years, half of that when somebody plants. */
struct Felled { int plant = -1; double day = 0; float size = 1; bool planted = false; };     // plant: Land::plants; size: before

struct Crop
{
	std::string id, name, note;
	int good = -1, seed = -1;
	float days = 8, yield = 5, takes = .1f;   // yield: portions a tile in an ordinary field when nothing goes wrong, about 5 of 8.5 in a real year; takes: of the soil's strength, below 0 it gives back
	float damp = .5f, hardy = .3f;            // likes; bears so much cold
	int sowFrom = 0, sowTo = 5;               // day of the year
	bool warm = false;                        // only near the fire in the ground
};

enum class Stage : uint8_t { New, Child, Young, Grown, Old };
enum class Skill : uint8_t { Fire, Wood, Field, Gather, Oven, Build, Craft, Care, Count };
extern const char* const SkillIds[8];
/** Something wrong with a body, 0 to 1. */
enum class Ill : uint8_t { Hunger, Thirst, Cold, Tired, Lung, Belly, Fever, Wound, Grief, Count };
extern const char* const IllIds[9];
struct Body
{
	float fed = 1, watered = 1, warm = 1, rested = 1;   // 0 to 1. `warm`: how much of the fire it needs reaches it
	float strength = 1;                    // what is left of it to work and walk with
	std::array<float, size_t(Ill::Count)> ill{};
	std::array<int, size_t(Ill::Count)> why{};          // Cause::id for each
	double ate = -1;                       // Town::day of the last meal; there are two a day
	std::array<float, 3> froze{};          // warmth missing over the last day or so: under the open sky, at the Common Hearth, in a house
	double chilled = -1;                   // Town::day since when it has not been warm, -1: it is
	float bowl = 1;                        // how full the last one was, of what this body needs
	float thin = 0;                        // days on the thinnest bowls (Customs::ration 2); a day on better ones takes one away again
};
struct Kin
{
	int household = -1;
	int mother = -1, father = -1, mate = -1;             // Person::id, also of the dead (Town::graves)
	std::vector<int> children;
};

struct Grave { int id = 0, person = -1; std::string name; double born = 0, died = 0; int why = -1; Stage stage = Stage::Grown; int household = -1; int tile = -1; bool burnt = false; float x = 0, y = 0; };   // x, y: where the body lies as long as it has no tile

/** Who lives and eats together. A child belongs to the household it was born in until it founds one. */
struct Household
{
	int id = 0;
	std::vector<int> members;              // Person::id, only the living
	int home = -1;                         // Building::id
	bool proud = false;                    // does not say that it is cold or hungry
	std::vector<int> coalKin;              // Household::id: whose coal it took, and who took its
	std::vector<Amount> hidden;            // food nobody else knows of, in loads
	float share = 1;                       // of a full ration, what it gets now
	int packs = -1;                        // Cause::id why they go with the next boat; -1: they stay
};

/** How the town lives; the Keeper decides, everybody has an opinion. */
struct Customs
{
	int ration = 0;                        // 0 full, 1 lean, 2 thin
	bool grey = false;                     // bark in the bread
	int first = 1;                         // 0 all the same, 1 children, 2 those who work
	int hearths = 0;                       // at night: 0 every house, 1 every second one, 2 all around the Common Hearth
	int watch = 1;                         // 0 nobody, 1 half the night, 2 the whole night
	bool spring = false;                   // the dead wait for the spring
	bool operator==(const Customs&) const = default;
};
/** An order that has been given and does not hold yet. */
struct Decided { Customs to; double from = 0; std::vector<int> against; };   // Town::day when it begins to hold; Person::id of those who grumble
/** The bowls, and what was promised of them with the hand over the coals. */
struct Word
{
	double since = 0;                      // the ration has been the same from here on
	int ration = -1;                       // promised; -1: nothing is
	double until = 0;                      // Town::day the promise ends
	int broken = 0;                        // so many times since it was given
	int kept = 0;                          // what was promised last and kept to the end: a hunger everybody agreed to
	int there = 0;                         // so many saw the first day of winter: they are counted again at the thaw
	double woodTold = -9, foodTold = -9;   // Town::day when a winter morning last said that it won't do
	bool coldTold = false;                 // somebody is freezing, and that has been said; until everybody is warm again
	bool coldWhy = false;                  // the same while there is wood: what keeps them cold has been said
	float hauled = 0;                      // loads of dry wood a day that really came in from far out, the mean of about two days
};
/** Something people do together (data/rites.json, by `key`; "sunrise": the rows in the morning): it is coming, or it goes on. Views may read it. */
struct Rite
{
	int id = 0;                            // also of its Request, when the Keeper is asked
	std::string key;
	int person = -1, other = -1;           // whom it is about; -1: everybody
	float x = 0, y = 0;                    // the middle of it
	double from = 0, until = 0;            // Town::day
	bool begun = false, agreed = false;
};
/** Somebody waits for a yes or a no: Town::answer. */
struct Request { int id = 0; std::string kind, title, text; int person = -1, household = -1; double until = 0; };   // kind: "boat", "rite", "quarrel", ...
/** What moved the trust of the town. */
struct Opinion { double day = 0; float much = 0; std::string text; int cause = -1; };

/** What somebody has to do. The core gives them out; the views only want to know what it looks like. New ones go to the end. */
enum class Do : uint8_t { None, Carry, Build, Work, Till, Sow, Tend, Harvest, Fell, Split, Gather, Fish, Draw, Bake, Light, Watch, Repair, Nurse, Mourn, Bury, Shovel, Quench, Call, Eat, Drink, Sleep, WarmUp, Talk, Play, Leave, Feed, Practice, Count };   // Feed: puts fuel on a fire. New ones go before Count: saves know them by their number

/** What somebody carries on the back, or draws on a sledge. */
struct Load { int good = -1; float n = 0, fresh = 1, wet = 0, far = 0; };      // far: how far out it was picked up, as the nights count it (Count.h, farOut)
/**
 * One small piece of work or life. It is held by one person (Person::task) and exists only as long as it is held: whoever falls ill, sleeps or dies gives it back, and the work is found again.
 * What is promised of a heap, and what is on the way to a place, are sums over these.
 */
struct Task
{
	Do what = Do::None;
	int place = -1;                        // Building::id or Yard::id it is for; -1: none
	int tile = -1;                         // Land::at, of a yard or of the land
	float x = -1, y = -1;                  // where it is done. Left at -1, Work.cpp puts one beside the building or on the tile
	int pile = -1;                         // Pile::id to fetch from first; -1: nothing to fetch, or it is on the back already
	int good = -1;                         // what is fetched, eaten, made
	float n = 0;                           // loads of it; Work.cpp makes it less when there is less, or when it is too heavy
	int who = -1;                          // Person::id it is about: nursed, buried, talked to
	int urgency = 1;                       // 0 when there is time, 1, 2 first of all
	float hours = 0;                       // of work still to do, once there; a strong and skilled one is through sooner
	Skill skill = Skill::Count;            // which one it takes, and teaches
	bool there = false;                    // has arrived
	int cause = -1;                        // Cause::id why it has to be done
};
/** So much of a good is to lie at a place, with what is there already: Work.cpp sees to it that what lacks is brought, and nobody takes it away from there. Asked for anew each time, never kept; so it has to be cheap. */
struct Want { int good = -1; float n = 0; int urgency = 1; };

/** How it ended, once nobody is left, dead or gone by boat: kept once, for the page. */
struct Ending
{
	double day = -1;                       // Town::day when the last one was gone; -1: somebody is here
	std::string title, text;
	std::vector<Part> causes;              // up to three, by the graves they began (`much`), most first; `cause`: the chain of the first of them
	int grave = -1;                        // of the last one; -1: they took the boat
	float x = -1, y = -1;                  // the cold hearth, else the middle of the town
	int left = 0;                          // so many took the boat so far
};
/** The Count: how far things go as we live now. One entry of the lines for each day to come. */
struct Reckoning
{
	int until = 0;                         // days until the first field can be eaten from
	std::vector<float> food, fuel, water;  // what would be left, in days' worth
	float foodDays = 0, fuelNights = 0, waterDays = 0;      // fuelNights: that the fires really get; from the end of summer on wood far out counts only as fast as it is carried in
	float fuelAll = 0;                     // so many if all of it lay beside the fires: whether more has to be felled
	float tonight = 0;                     // so many nights the fires alone would burn, with everything that burns: also what lies in the building sites
	std::vector<Part> whyFood, whyFuel, whyWater;      // what eats most of each, largest first
	float night = 0;                       // loads of wood that one of these nights takes, on average
	int sees = 0;                          // the Count looks so many days ahead, up to the thaw at least: foodDays, fuelNights and waterDays stop there, and then mean "more than that"
};
}
