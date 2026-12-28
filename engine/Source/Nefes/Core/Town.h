#pragma once
#include "Craft.h"
#include "Land.h"
#include "Life.h"
#include <map>

/** The living town. Views read it, and change it only through the verbs at the end. */
namespace nefes
{
enum class Need : uint8_t { Yuva, Sofra, Icecek, Sicaklik, Huzur, Ustalik, Count };
extern const char* const NeedIds[6];       // yuva sofra icecek sicaklik huzur ustalik
enum class Doing : uint8_t { Evde, Yolda, Isinde, Tasiyor, Geziyor, Oturuyor, Sohbette, Uyuyor, Senlikte, Cagiriyor };   // the last: calls its breath

/** What the Keeper knows of one calling, by Defs::callings. */
struct Known { bool known = false; double ready = 0; int times = 0; };     // ready: Town::day from which it can be called again; times: how often it was called, in the new game
/** What somebody of the town calls for (docs/CALLERS.md): it says which form it is, and what is to be seen. New ones go to the end. */
enum class Aim : uint8_t { None, Kindle, Dry, Heat, Hold, Build, Stone, Dig, Fish, Draw, Carry, Count };
/** What the Keeper has a caller call for. Free: whatever they find. Trade: the work of their breath and nothing else. */
enum class Post : uint8_t { Free, Homes, Trade, Watch, Teach, Rest, Count };
/** A calling that is going on or still works: the Keeper's, or a small one of somebody in the town. The views draw it. */
struct Called
{
	int id = 0, calling = -1;              // calling -1: the everyday kind of a caller at work, practice or in the Ring
	Folk folk = Folk::Kor;
	int person = -1, building = -1;        // who calls (-1 the Keeper), and at which building
	std::vector<Spot> way;                // the stroke, or from where to where
	double from = 0, shown = 0, until = 0; // Town::day: begins, is drawn at full strength up to here, stops to have an effect
	Union unity = Union::None;             // two that met: what they made. It stands on the entry of the later one, which then lasts a day; Four comes with somebody of the town
	Spot met{};                            // where they met: there is the union, about five tiles wide
	Aim aim = Aim::None;                   // of a caller at work: `way` leads from where it is taken to where it goes, `building` is the one it is for
	int by = -1;                           // whose strength it took when the Keeper called it: Person::id
};
/** One of the four old ones (docs/CALLING.md). */
struct OldOne { Folk folk = Folk::Kor; bool awake = false; float x = 0, y = 0, dir = 0; int doing = 0; double until = 0; };   // doing: 0 sleeps, 1 stands up, 2 walks, 3 rests, 4 looks at whoever is near
/** A piece of a teaching scroll in the land; `calling` reaches it. */
struct Scroll { int id = 0, calling = -1; float x = 0, y = 0; bool found = false; };

struct Building
{
	int id = 0, def = 0;
	int x = 0, y = 0, turn = 0;            // north-west tile; turn: quarter turns to the right. Turned once, width and depth change places
	float height = 0;                      // metres, of its floor
	float built = 0;                       // 0 to 1
	int recipe = 0;                        // of its def; -1: rests
	int pattern = -1;                      // an item it makes again and again instead (Item::id)
	int tool = -1;                         // Item::id that makes it faster
	int show = -1;                         // Item::id that stands in it (a decoration, a monument)
	float work = 0;                        // 0 to 1, of the present batch
	float power = 1;                       // how well it works, all things together
	Breath at{};                           // the breath field at its middle
	Union unity = Union::None;
	std::vector<int> people;               // who lives (a home) or works there, by id
	std::string says;                      // one line: what it lacks, or empty
	// The town's own marks:
	bool done = false;                     // its completion has been told
	bool busy = false;                     // what the present batch needs has been taken from the store
	// The new game (Life.h):
	int hands = 0, urgency = 1;            // how many the Keeper wants to work here; 0 when there is time, 1, 2 first of all
	float heat = 0;                        // in the stone foot, given back when the fire is low
	float wear = 0;                        // 0 new to 1 falls in
	int night = -1;                        // where those who live here sleep by the custom of the hearths: Customs.h, nightHome()
};
struct Person
{
	int id = 0;
	std::string name, nature;              // "Rensa", "dreamy"
	Folk folk = Folk::Kor;
	int look = 0;                          // which model of its folk; 2 is a child. After the winter by "looks" in data/peoples.json, in the calm game 0, 1 grown, 3 old
	std::string elder;                     // orukan nuvali dumae pemso; empty for everybody else
	int home = -1, job = -1, friendId = -1;
	float joy = 50;                        // 0 to 100
	std::array<float, 6> needs{};          // 0 to 1, by Need
	float x = 0, y = 0;                    // tiles
	float dir = 0;                         // degrees, 0 = east, 90 = south
	float speed = 0;                       // tiles a real second at 1x; 0 stands
	Doing doing = Doing::Evde;
	bool inside = false;                   // not to be seen
	int carries = -1;                      // a good
	std::string thought;                   // one line for its card
	bool caller = false;                   // calls: at work the breath of the workplace, else that of its folk (docs/CALLING.md)
	// What People.cpp keeps in mind:
	enum Errand : uint8_t { Nothing, Home, Work, Haul, Gather, Bring, Meal, Stroll, Talk, Play, Feast, Call };
	Errand errand = Nothing;
	int at = -1;                           // the building it goes to or is at
	int with = -1;                         // whom it meets; with Call: which calling, -1 an everyday one
	double until = 0;                      // Town::day when it thinks of something new
	float face = 0;                        // where it looks when it has arrived
	std::vector<Spot> way;                 // still to walk, from `step` on
	size_t step = 0;
	std::array<float, 6> treat{};          // how good what it last ate, drank, used was, by Need
	std::array<std::array<int, 3>, 6> had{};   // the last things it used for each need: good + 1, item as -id, 0 nothing
	// The new game (Life.h). `job` is the place it is asked to work at, a building or a yard; -1: a free hand.
	Task task;                             // what it does now; what `doing`, `errand`, `carries` say follows from it
	Load load;                             // on its back
	bool sledge = false;                   // draws it on a sledge: three loads, where snow or a path lies
	Body body;
	Kin kin;
	Stage stage = Stage::Grown;
	double born = 0;                       // Town::day, before the beginning below 0
	std::array<float, size_t(Skill::Count)> skill{};    // 0 to 1
	float leaning = 0;                     // -1 ash side, 1 flame side
	std::vector<std::string> traits;       // data/peoples.json
	Folk breath = Folk::Ortak;             // which breath a caller calls; Ortak: that of their folk. Ask breathOf() of Calling.h
	Post post = Post::Free;                // of a caller
};
struct Wish
{
	int id = 0, person = -1;
	std::string key, title, text;          // key: the entry in wishes.json or story.json
	bool story = false;
	// What would fulfil it, whichever is set:
	std::vector<Amount> goods;
	int blueprint = -1;
	float quality = 0;
	std::vector<int> traits;               // any one of them
	int compound = -1;                     // one of the item's parts
	int building = -1, buildings = 0;      // so many of this def stand
	std::string kind;                      // or so many of any def of this kind ("sus")
	float near = 0;                        // those buildings within so many tiles of the wisher's home, and of the other's
	int other = -1;                        // a second person it is about
	int calling = -1;                      // this calling, close to the wisher's home
	Union unity = Union::None;             // this union at the wisher's home
	bool path = false;                     // a path at the wisher's door
	std::string festival;                  // only while this one is on ("*": any)
	double born = 0;                       // the day it came
	std::string need;                      // what is asked, one line for the card
	std::string thanks;
	float bond = 5;
};
/** Someone from outside: a boat or a flyer that stays for some hours and barters. `leaves`: Town::day when they go; the story lets them come and go. */
struct Visitor { std::string key, name, text; std::vector<Amount> brings, wants; float leaves = 0; bool here = false; };
/** Something happened. The interface shows it, the audio sounds it, the life view lets sparks fly at the place. */
struct Notice
{
	enum Kind { Built, Removed, Made, Joined, Joy, WishNew, WishDone, Letter, Discovery, Unlock, Season, Festival, Visitor, Source, Say, Refused, Called, OldOne, Scroll } kind = Say;
	std::string title, text;
	int building = -1, person = -1;
	float x = -1, y = -1;
	int grave = -1;                        // the first of those who died of the same on one day: a newer notice with this number takes the place of the older one
};
struct Letter { int day = 0; std::string title, text; };
/** Yagis is rain, in winter snow. */
enum class Sky : uint8_t { Acik, Bulut, Yagis, Sis };

struct Town
{
	const Defs* defs = nullptr;
	const Craft* craft = nullptr;
	Land land;
	std::vector<uint8_t> path;             // MapSize^2: 0 none, 1 earth, 2 stone, 3 wood (over water)
	std::vector<int> taken;                // MapSize^2: Building::id or -1
	std::vector<Breath> breath;            // MapSize^2: nature and buildings together
	std::vector<Building> buildings;
	std::vector<Person> people;
	std::vector<Item> items;
	std::vector<Wish> wishes;
	std::vector<Letter> letters;
	Visitor visitor;
	std::vector<float> store;              // by good
	std::vector<Notice> notices;           // new since the last tick; whoever shows them reads them right after it
	std::array<float, 4> bond{ 10, 10, 10, 10 };
	std::array<bool, 4> source{};          // awake
	std::vector<uint8_t> openBuildings, openTechniques, openBlueprints;     // by index: 1 = open
	std::vector<uint8_t> foundCompounds, foundTraits, seenGoods, builtBefore;
	std::string festival;                  // id while one is on
	double day = 0;                        // days since the start; the fraction is the hour
	int chapter = 1;
	uint32_t seed = 1;
	Json story = Json::object();           // what Story.cpp remembers
	std::vector<Known> callings;           // by Defs::callings
	std::vector<Called> called;            // going on now
	std::array<OldOne, 4> old{};
	std::vector<Scroll> scrolls;
	/** What a calling did to the land, for uncall: the last ones. Not saved. */
	struct Changed { int id = 0, calling = 0; std::vector<std::pair<int, float>> ground; std::vector<std::pair<int, uint8_t>> paths; std::vector<int> away, grown; Spot spring{}; std::vector<Amount> paid, got; };
	std::vector<Changed> changed;
	int fourSeason = -1, fourBy = -1;      // the season that had its Four Breaths; who is on the way to bring the fourth, and where to
	Spot fourAt{};
	int version = 0;                       // goes up when ground, paths, buildings or plants change: views rebuild then
	Dice dice{ 1 };
	Walk walk;
	std::vector<int> dug;                  // corners of the ground that building has moved
	std::array<float, 4> bondSeen{};       // up to here everything has been opened and told
	std::array<bool, 4> sourceSeen{};
	int nextId = 1;
	int lost = 0;                          // how much of the save it came from this game does not know: from a newer one, or damaged

	// ---- the new game: docs/WINTER.md, types in Life.h. All of it is empty in the calm one.
	bool winter = false;                   // this is a town of the new game
	Folk folk = Folk::Kor;                 // whose town it is
	int landing = 0, hardness = 1;         // 0 gentle, 1 honest, 2 harsh
	Fields fields;                         // Elements
	std::vector<FireAt> fires;             // Elements; by id
	std::vector<Pile> piles;               // Goods; by id
	std::vector<Yard> yards;               // Yards; by id, which is never that of a building
	std::vector<int> yardOf;               // MapSize^2: Yard::id or -1
	std::vector<Sown> sown;                // MapSize^2: what stands on the tiles of fields
	std::vector<Crop> crops;               // data/crops.json
	std::vector<Felled> felled;            // Yards: the trees that were cut and have not grown again
	std::array<float, 13> picked{};         // Yards: loads gathered this season, by what the land gives (Yards.cpp: Wilds)
	std::map<int, float> bare;             // Yards: loads taken this season from marked ground, by plant or tile (Yards.cpp: each)
	std::vector<Household> households;     // Lives; by id
	std::vector<Grave> graves;
	Customs customs;                       // that hold now
	std::vector<Decided> decided;          // that will
	Word word;
	std::vector<Request> requests;
	std::vector<Rite> rites;               // Rites.cpp
	float trust = 60;                      // 0 to 100
	std::vector<Opinion> opinions;         // what moved it, the last ones
	std::vector<Cause> causes;             // Because; by id
	Reckoning reckoning;                   // of this morning
	Ending ending;                         // Count.cpp; after it nothing is told, asked or warned any more
	struct { Do what = Do::None; float x = 0, y = 0; double until = 0; } ringing;     // the bell calls everybody within hearing to this
	int nextCause = 1, nextPile = 1, nextFire = 1;    // these have counters of their own
	int nextUp = 0;                        // Work: the Person::id that comes first the next time there was not enough time for all
	std::vector<uint8_t> about;            // Work: MapSize^2, how many have a task on this tile. Not saved
	Weather weather() const;

	float hour() const { return float((day - int64_t(day)) * 24); }
	int season() const { return int(day / 5) % 4; }                        // 0 spring
	/** The weather, for everybody the same: it changes at 0, 8 and 16 o'clock. The letters speak of it, so the view has to show this one. */
	Sky sky() const;
	Sky skyAt(double when) const;                                          // Story.cpp
	float calm() const;                                                    // mean joy, 0 to 100
	float bondWith(Folk f) const;                                          // Ortak: the mean of the four
	/** The riddle of the notebook that comes first on the way to a find: its own, or that of a find it is made of. -1: it is known, has no hint yet, or needs goods nobody here has seen. */
	int firstRiddle(int compound) const;
	int riddleFor(const Slot& part) const;                                 // the one that leads to what would suit this part of a blueprint best, or -1
	void closer(int folk, float much);                                     // a bond grows by less the deeper it is, so that something is left to open for a long time
	/** How much of a good finds room; workplaces rest when it is full. Every Ambar adds to it. */
	float room(int good) const;
	int homesFree(Folk f) const;
	Building* building(int id);
	Person* person(int id);
	Item* item(int id);
	const Building* building(int id) const;
	const Person* person(int id) const;
	const Item* item(int id) const;
	Yard* yard(int id);
	const Yard* yard(int id) const;
	/** How high the feet of somebody are: on the ground, a bridge, the floor of a building, or lifted because he sits on a bench of the hearth. */
	float feet(const Person& p) const;
	const BuildingDef& def(const Building& b) const { return defs->buildings[size_t(b.def)]; }
	static int width(const BuildingDef& d, int turn) { return turn & 1 ? d.d : d.w; }
	static int depth(const BuildingDef& d, int turn) { return turn & 1 ? d.w : d.d; }

	void start(const Defs& d, const Craft& c, uint32_t withSeed);
	/** The new game. `atLanding` 0 to 2, by Land::landings. */
	void start(const Defs& d, const Craft& c, uint32_t withSeed, Folk whose, int atLanding, int hard);
	/** `days`: how much time goes by (the caller multiplies the speed in). Real time for walking is the same number times 360 s. */
	void tick(double days);

	// ---- verbs. They answer "" when done, otherwise why not, for the player to read.
	std::string mayPlace(int def, int x, int y, int turn) const;
	std::string place(int def, int x, int y, int turn);
	std::string mayMove(int building, int x, int y, int turn) const;
	std::string move(int building, int x, int y, int turn);
	std::string remove(int building);
	std::string layPath(int x, int y, int kind);                           // 0 takes it away
	std::string setRecipe(int building, int recipe);                       // -1 rests
	std::string setPattern(int building, int item);                        // -1 takes it out
	std::string setTool(int building, int item);
	std::string showItem(int item, int building);                          // stands in a decoration or a monument
	std::string give(int item, int person);
	/** Makes the item: spends the goods of its parts, learns compounds and traits. `made` is its id. */
	std::string finish(int blueprint, const std::vector<Substance>& parts, int& made);
	/** Puts a named matter (Substance::compound) into the store as a good, as much as went into it, and spends that; from there it may lie on the bench again. */
	std::string keep(const Substance& s);
	/** Learns what lies on the bench without spending anything. */
	void study(const Substance& s);
	std::string fulfil(int wish, int item = -1);
	std::string barter(const std::vector<Amount>& gives, const std::vector<Amount>& takes);
	void rename(int item, const std::string& name);
	/** The Keeper calls a breath: the stroke in tiles, one point or more. */
	std::string mayCall(int calling, const std::vector<Spot>& stroke) const;
	std::string call(int calling, const std::vector<Spot>& stroke, int source = -1);     // source: the building whose fire, or the tile whose water it takes; only the new game asks
	/** Takes back what a calling did to the land, by Called::id, also when its entry has long left `called`. */
	std::string uncall(int id);

	// ---- verbs of the new game (docs/WINTER.md). A place is a building or a yard, by its id.
	std::string draw(YardKind kind, const std::vector<int>& tiles, int into = -1);     // Land::at; into: a yard it is added to
	std::string rub(const std::vector<int>& tiles);
	std::string setCrop(int yard, int crop);
	std::string setSpare(int yard, bool yes);
	std::string setTakes(int yard, const std::vector<uint8_t>& goods);     // by good; empty: everything
	std::string setFirst(int yard, int good);                              // what is gathered there before everything else, -1: no wish
	std::string setKeep(int yard, int loads);                              // so much of each good is dug there and no more, -1: by the room there is
	std::string ask(int place, int hands, int urgency);
	std::string toFire(int person);                                        // puts down what they do and sits by the nearest fire until they are warm again
	std::string decide(const Customs& to);
	std::string light(int building, int from);                             // whose coal, -1 a struck fire
	std::string ring(float x, float y, Do what);                           // Do::None: enough
	std::string answer(int request, bool yes);
	// And what it answers when asked.
	Reckoning count() const { return count(customs); }
	Reckoning count(const Customs& so) const;                              // as it would be if the town lived like this: nothing is decided by asking
	std::vector<Part> why(const std::string& what, int id = -1) const;     // of any number shown, largest first: "food", "fuel", "water", "trust" ... (Count.h: whyOf)
	std::vector<Part> chain(int cause) const;                              // the sentences behind a trouble

	/** What would change if this stood there, for the ghost under the cursor. */
	struct Guess { Breath at{}; Union unity = Union::None; bool homeland = false, wanted = true; std::string line; };
	Guess guess(int def, int x, int y, int turn) const;
	/** What whoever builds there should know first: that it closes the short way to the hearth. "": nothing. */
	std::string longer(int def, int x, int y, int turn) const;

	std::string save() const;
	bool load(const Defs& d, const Craft& c, const std::string& text);     // false: not a save, nothing changed. `lost` says whether all of it was understood
};
}
