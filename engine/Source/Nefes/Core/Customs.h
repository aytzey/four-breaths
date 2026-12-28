#pragma once
#include "Town.h"

/** How a people lives, decides and trusts: data/peoples.json and the rules that belong to it. Nothing else in the core may ask which people somebody belongs to (docs/WINTER.md, docs/CULTURES.md). Owner: zanaat. */
namespace nefes
{
/** A rule of this people in data/peoples.json, with its numbers. Those who do not have it get nothing back, and it does nothing. */
const Json& rule(const Town& t, const char* name);
void customsStart(Town& t);
void customsHour(Town& t);                         // orders that begin to hold, rites, quarrels, food that is hidden
void customsMorning(Town& t);                      // trust of the day before

/** The verbs: "" or why not. */
std::string customsDecide(Town& t, const Customs& to);
std::string customsAnswer(Town& t, int request, bool yes);

/** The rite that calls this person now, or a task that is None. Whoever has arrived when it ends was there. */
Task customsTask(const Town& t, const Person& p);
/** The dead had their fire and lie in their bed: the grief gets lighter, and the closing words are said. */
void farewell(Town& t, int grave);
/** Before somebody goes out of a household, by death or by leaving: what was hidden there comes into the open. */
void hiddenFound(Town& t, int person);
/** Trust goes up or down: with a line for the player and the cause. */
void trust(Town& t, float much, const std::string& text, int cause = -1);
/** Whether this person is at work at this hour, by the clock of the people, light and season. */
bool workTime(const Town& t, const Person& p);
/** The hour of the first light, and how long a working day is. */
float firstLight(double day);
float workHours(double day);
/** Portions of food due to somebody a day by these customs (Town::customs, or what the Keeper tries out) and by the stage of life. With Customs{}: a full bowl, and as much to drink, which no custom makes less. */
float rationOf(const Town& t, const Person& p, const Customs& so);
/** Whether a fire of this building is to burn through the night by these customs. */
bool keptAtNight(const Town& t, const Building& b, const Customs& so);
/** Building::id where those who live in this house sleep by the custom that holds: there, at a neighbor's, or around the Common Hearth. */
int nightHome(const Town& t, const Building& b);
/** Who sleeps by whose fire by the custom that holds, settled anew: every day at three, and when a household moves. */
void settleNights(Town& t);

// Rites.cpp
void ritesHour(Town& t);
Json ritesWrite(const Town& t);
void ritesRead(Town& t, const Json& j);

Json customsWrite(const Town& t);
void customsRead(Town& t, const Json& j);
}
