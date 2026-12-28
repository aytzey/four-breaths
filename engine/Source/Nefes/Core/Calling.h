#pragma once
#include "Town.h"

/** Calling: how breaths are moved (docs/CALLING.md). The town holds the state (Town::callings, called, old, scrolls); everything that happens to it is here. Views read, and call only Town::call and Town::mayCall. */
namespace nefes
{
void callingStart(Town& t);                // a new valley: where the old ones sleep and the scrolls lie, who of the elders calls
void callingMinute(Town& t, int64_t minute);   // rests go by, what was called ends, callers of the town show what they can
/** Whether this newcomer is a caller: from the seed, about one grown person in five. */
bool callingBorn(Town& t, const Person& p);
void callingEvent(Town& t, const char* what, int id);   // the same words as storyEvent: "built", "bond", "source" ...
/** An elder goes to the hearth and calls it there once, whether or not the Keeper knows it yet; an entry in Town::called with this person. For the story, before a lesson. */
void callingShow(Town& t, int person, int calling);
/** What a calling takes in the new game (docs/SURVIVAL.md: moves, never makes): from whom, from where, how much. The ghost shows it, and Town::mayCall says its `no`. */
struct Price
{
	int person = -1;                       // who calls: the Keeper only asks
	float strain = 0;                      // of what they have in them for a day, 0 to 1
	int building = -1;                     // whose fire, or where the jars stand
	Spot from{};                           // the place it is taken from
	int good = -1; float n = 0;            // loads that go from there
	std::string words, no;                 // two short sentences for the ghost; or why it does not go
};
/** `source` as in Town::call. Nothing in the calm game. */
Price callingPrice(const Town& t, int calling, const std::vector<Spot>& stroke, int source = -1);
/** A wind that was called and still blows here: how strong, and the degrees it comes from as in Weather. Leaves both alone when there is none. */
bool callingWind(const Town& t, float x, float y, float& strong, float& from);
void callingWarms(const Town& t, std::vector<float>& fire);     // warm hands, for Fields::fire
Json callingWrite(const Town& t);          // for the save, and back; an old save without it starts calling where it stands
void callingRead(Town& t, const Json& j);

// What Town.cpp and People.cpp ask, all of it read off Town::called:
/** How much faster a building works because of what the Keeper called there: 1, or more. */
float callingBoost(const Town& t, const Building& b);
bool callingKindled(const Town& t, const Building& b);     // its lamps and hearth were woken for this evening
void callingBreath(Town& t);               // adds springs and unions to the breath field
bool callingClears(const Town& t);         // a breeze has blown the mist away
bool callingIce(const Town& t, int x, int y);              // the water carries people here
void callingLook(Town& t, int x0, int y0, int x1, int y1); // the same for Walk
/** Whether there is something near this person that everybody comes out to see: where to stand, where to look, for how long. */
bool callingSee(Town& t, const Person& p, Spot& to, Spot& see, double& hours);
void callingArrive(Town& t, Person& p);    // Person::Call: is where it wanted to call

// ---- callers at work, in the new game (docs/CALLERS.md)
inline Folk breathOf(const Person& p) { return p.breath == Folk::Ortak ? p.folk : p.breath; }
/** Has the gift and is old enough for it. A child with the gift is only `caller`. */
inline bool calls(const Person& p) { return p.caller && p.stage >= Stage::Young; }
/** What is left in them for today, 0 to 1: the other side of the sum by which they say no. */
float callingLeft(const Town& t, const Person& p);
/** What this one is calling at this moment, or nullptr. */
const Called* callingNow(const Town& t, const Person& p);
/** So much of a day's strength goes: bread, sleep, and the cause when it was too much. */
void callingPays(Town& t, Person& p, float strain);
}
