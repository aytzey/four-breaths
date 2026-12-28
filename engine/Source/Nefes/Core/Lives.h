#pragma once
#include "Town.h"

/** Bodies, households, births, leaving, death (docs/WINTER.md, "Bodies"). Owner: ocak. */
namespace nefes
{
void livesStart(Town& t);                          // the twenty-four of the first morning, their families, what they know
void livesMinute(Town& t, int64_t minute);         // somebody of the people looks for a home, meets a friend: a few each minute, never all
void livesHour(Town& t);                           // bodies: fed, watered, warm, rested, ills and their causes
void livesMorning(Town& t);                        // births, birthdays of the stages
void livesEvening(Town& t);                        // who packs: they say so in the evening and go in the morning

/** What a household wants to have at home: water, food. */
void livesWant(const Town& t, const Building& b, std::vector<Want>& out);
/** What the body or kin of this person asks for now, before any work: Eat, Drink, Sleep, WarmUp, Nurse, Mourn, Bury, Leave; or a task that is None. */
Task livesTask(const Town& t, const Person& p);
/** The verb Town::toFire: "" or why not. */
std::string livesToFire(Town& t, int person);
/** What somebody does who has nothing to do: Talk, Play, sit by a fire. */
Task livesIdle(const Town& t, const Person& p);
/** "Six have gone to look for food.": of those who belong to this yard or building; "" when nobody has. */
std::string goneForFood(const Town& t, int place);
void livesDone(Town& t, Person& p, const Task& task);
/** How fast this person does something that takes this skill: strength x skill, 0 lies down, about 1 usual, 2 a master. */
float handsOf(const Person& p, Skill s);
void learn(Town& t, Person& p, Skill s, float hours);

/** Somebody new, at this place; the household takes them in (-1: a new one). */
Person& arrive(Town& t, Stage stage, int household, Spot at);
/** The end of a life here, by death (with the cause) or by leaving. The person is gone from Town::people afterwards: do not call it while walking through them. */
void die(Town& t, int person, int cause);
void leave(Town& t, int person, int cause);
/** Somebody lies on this tile, before or after the fire: nothing is built, laid or drawn here, apart from a burial ground. */
bool liesHere(const Town& t, int x, int y);
int longRain(Town& t);                             // the cause "long_rain", with how long it has been raining
Household* household(Town& t, int id);
const Household* household(const Town& t, int id);

Json livesWrite(const Town& t);
void livesRead(Town& t, const Json& j);
}
