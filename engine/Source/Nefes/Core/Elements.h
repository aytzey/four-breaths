#pragma once
#include "Town.h"

/** Fire, water, earth and wind: the weather, the fields on the land, the fires (docs/WINTER.md, steps 1 to 3 of the hour). Owner: vadi. */
namespace nefes
{
/** Cold, wind, rain and sun follow the year, with a character drawn for each year from the seed. The same for the same seed and day, always; asked for by views in every frame, so it has to be cheap. */
Weather weatherAt(uint32_t seed, double day, int hardness = 1);

/** What kind of a year it is, drawn from the seed: 0 to 1, .4 an ordinary one, from .8 on people will tell of it. One of them always is. For the causes hard_winter, dry_summer, early_frost, still_air, long_rain. */
struct Year { float hard = .4f, dry = .4f, early = .4f, still = .4f, wet = .4f; };
Year yearOf(uint32_t seed, int year, int hardness = 1);
/** Whether water can be drawn from the stream when it is so cold. */
bool streamOpen(float cold);
/** Metres of snow that melt in an hour. */
float thawing(const Weather& w);
bool elementsDeep(const Town& t, int x, int y);
/** Loads of dry wood the fire of this building goes through in a day and a night when the mean of the day is so cold; `kept`: it is banked for the night, not left to go out. The fires, elementsWant and the Count all reckon with it. */
float eatsADay(const Town& t, const Building& b, float cold, bool kept);

void elementsStart(Town& t);                       // the fields as they are on the first morning: soil, damp, fuel of the land
void elementsMinute(Town& t, int64_t minute);      // one whole field, in turn
void elementsHour(Town& t);                        // the fires eat, change their state, throw sparks; stone feet take in and give back
/** The ground, a building, a path or the plants changed in this rectangle. */
void elementsLook(Town& t, int x0, int y0, int x1, int y1);

FireAt* fireOf(Town& t, int building);             // the hearth of a building, or none
const FireAt* fireOf(const Town& t, int building);
float hoursLeft(const FireAt& f);                  // how long what lies on it lasts, as it burns now
/** The verb: `from` is the building whose coal it is, -1 a struck fire. "" or why not. */
/** The last `blaze` or `jumped` near a place, for whoever comes to harm in it; -1: none. */
int blazeWhy(const Town& t, float x, float y);
/** Writes down why there is too little to burn; the id of the cause. */
int elementsShort(Town& t);
std::string elementsLight(Town& t, int building, int from);
/** What it would answer. */
std::string elementsMayLight(const Town& t, int building, int from);
/** How much fuel is to lie by the fire of a building. */
void elementsWant(const Town& t, const Building& b, std::vector<Want>& out);
/** Something the elements need of this person now (Quench, Feed, Light, Shovel, Watch), or a task that is None. */
Task elementsTask(const Town& t, const Person& p);
/** That task is done; a Feed has the fuel in Person::load. */
void elementsDone(Town& t, Person& p, const Task& task);

// For the callings, which only move what is here already.
/** So many loads go from this fire; answers how much there was. It burns low after that, or goes out. */
float elementsTake(Town& t, FireAt& f, float n);
/** The hearth of this building is lit on the spot, with wood that lies near it. */
bool elementsKindle(Town& t, int building, int from);
/** Whether elementsKindle would do it. */
bool elementsCold(const Town& t, const Building& b);
/** Something that glows falls on this tile: dry grass and thatch catch fire. */
bool elementsSpark(Town& t, int tile, int why);

Json elementsWrite(const Town& t);
void elementsRead(Town& t, const Json& j);
}
