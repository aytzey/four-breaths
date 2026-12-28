#pragma once
#include "Town.h"

/** What Town.cpp and People.cpp know of each other; nobody else needs it. */
namespace nefes
{
/** How far a point is from the outer wall of a building, in tiles; 0 inside. */
float awayFrom(const Town& t, const Building& b, float x, float y);
Spot middle(const Town& t, const Building& b);
void tell(Town& t, Notice::Kind kind, std::string title, std::string text, int building = -1, int person = -1);
/** Some goods arrive in the store, or leave it. */
void gain(Town& t, const std::vector<Amount>& what, float times = 1);
int needOf(const std::string& id);         // Need, -1: none
struct Batch { std::vector<Amount> in, out; float hours = 4; Item* item = nullptr; };
Batch batchOf(Town& t, const Building& b);  // what its recipe or pattern takes and gives
bool working(const Town& t);               // whether it is time to work
/** The breath field, made anew. */
void feel(Town& t);
/** What a tile takes to walk over, after something changed there; what was called counts, too. */
void look(Town& t, int x0 = 0, int y0 = 0, int x1 = MapSize - 1, int y1 = MapSize - 1);
void dig(Town& t, int corner, float to);   // moves one corner of the ground, so that the save knows it
void clearPlants(Town& t, float x0, float y0, float x1, float y1);
bool grows(const Town& t, const Building& b);      // a field or a garden: what it makes just now has roots
std::string missing(const Town& t, const std::vector<Amount>& what);       // "Still missing: 5 wood.", or empty
/** After loading: works out all that follows from the rest and is not saved (breath, plants, ways). */
void townWake(Town& t);

/** Before the door of a building, and the k-th step along its outside: where one can stand. */
Spot peopleDoor(const Town& t, const Building& b);
Spot peopleBeside(const Town& t, const Building& b, int k);
/** One step along the way with the speed the person has; true when it has come to the end of it. */
bool peopleAlong(Person& p, float seconds);
void peopleTurn(Person& p, float to, float seconds);

void peopleStart(Town& t);                 // the four elders
void peopleMove(Town& t, double days);     // everybody's next steps
void peopleMinute(Town& t, int64_t minute);
void peopleMorning(Town& t);               // newcomers
/** A batch is ready: one of those who work there takes some to the store. */
void peopleCarry(Town& t, const Building& b, int good);
/** The ground changed in this rectangle: whoever walks through it looks for another way, whoever was in this building comes out. */
void peopleAside(Town& t, int x0, int y0, int x1, int y1, int building = -1);
/** The nearest place close along the walls of a building where nobody is: the weak take an hour for two steps, and whoever has to go round to the other side freezes on the way. */
Spot peopleRound(const Town& t, const Person& me, const Building& b);
/** A place around `m` where one can stand and nobody does. */
Spot peopleRoom(Town& t, const Person& me, Spot m, float from, float to);
/** Goes to `to`, looks at `see` and calls; `calling` -1: an everyday one. */
void peopleCall(Town& t, Person& p, Spot to, Spot see, int at, int calling, double hours);
/** Something is to be seen: whoever is near and has empty hands thinks again (callingSee). */
void peopleStir(Town& t, Spot m, float reach);
void peopleSay(Town& t, Person& p, const std::string& key, const std::string& thing = {});
}
