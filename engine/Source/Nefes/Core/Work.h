#pragma once
#include "Town.h"

/**
 * Who does what: finds everybody the next task, lets them walk, fetch, carry and do it (docs/WINTER.md, "Work"). Owner: sehir.
 *
 * Whoever is through with something looks, in this order: what the bell calls to; elementsTask when its urgency is 2 (whoever watches a fire by night); livesTask (the body, kin); elementsTask; in working hours the place they are asked to (yardsTask, or what a building needs),
 * then whatever is most urgent and near (building, bringing what somebody wants, tidying up), gatherTask; livesIdle. A task goes: to the heap (Task::pile), with the load to x, y, there for its hours, done.
 */
namespace nefes
{
void workStart(Town& t);
void workStep(Town& t, double days);               // everybody goes on; whoever is through looks for the next task
void workMinute(Town& t, int64_t minute);
void workWake(Town& t);                            // after loading
/** The ground changed in this rectangle: whoever walks through it looks for another way, whoever was in this building comes out. */
void workAside(Town& t, int x0, int y0, int x1, int y1, int building);

/** Gives a task to somebody now, in place of the one they have. False when it cannot be: nobody gets there, or what it takes is gone or promised. */
bool give(Town& t, Person& p, Task task);
/** Whoever falls ill, sleeps or dies gives back what they had: the load is laid down where they stand. */
void drop(Town& t, Person& p);
/** Whether somebody is about this tile already, whatever they do there. Costs nothing: ask it for every tile of a yard. */
bool held(const Town& t, int tile);
/** How many do this for a place, or (who) for a person; Do::None: anything but bringing something there. */
int doing(const Town& t, Do what, int place, int who = -1);
/** Loads of a good this workplace takes in one hour of work with the hands it has now (those still on their way to it count as one each). The length of a day of work is of Customs. */
float usesAnHour(const Town& t, const Building& b, int good);
/** Loads this person can carry at once; with a sledge (Person::sledge) three times that. */
float bears(const Person& p);

/** The verbs: "" or why not. */
std::string workAsk(Town& t, int place, int hands, int urgency);
std::string workRing(Town& t, float x, float y, Do what);

Json workWrite(const Town& t);
void workRead(Town& t, const Json& j);
}
