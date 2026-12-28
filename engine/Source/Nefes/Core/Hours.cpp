#include "Hours.h"
#include "Calling.h"
#include "Because.h"
#include "Cistern.h"
#include "Count.h"
#include "Customs.h"
#include "Elements.h"
#include "Goods.h"
#include "Lives.h"
#include "Save.h"
#include "Work.h"
#include "Yards.h"
#include <algorithm>

namespace nefes
{
const char* const NotYet = "Nobody here has learned that yet.";

void hoursStart(Town& t)
{
	const size_t tiles = size_t(MapSize) * MapSize;
	t.yardOf.assign(tiles, -1); t.sown.assign(tiles, {});
	callingStart(t);
	customsStart(t);
	yardsStart(t);
	goodsStart(t);
	elementsStart(t);
	livesStart(t);
	workStart(t);
	countMorning(t);
}
/** The order of docs/WINTER.md. The weather (1) is a function and needs no turn, the fields (2) have one each minute; causes (6) are written by each part in the moment a state turns bad. */
static void hour(Town& t, int h)
{
	elementsHour(t);                       // 3 the fires eat
	goodsHour(t);                          // 4 the goods age
	cisternsHour(t);
	yardsHour(t);
	if (t.ending.day >= 0) return;
	livesHour(t);                          // 5 the bodies
	countHour(t);
	customsHour(t);
	// What is due once a day, each at an hour of its own, so that no step has more to do than another.
	if (h == 3) causesKeep(t);
	if (h == 4) livesMorning(t);
	if (h == 5) customsMorning(t);
	if (h == 6) countMorning(t);
	if (h == 18) livesEvening(t);
}
void hoursStep(Town& t, double days)
{
	const int64_t m = int64_t(t.day * 1440);
	t.day += days;
	workStep(t, days);
	for (int64_t k = m + 1; k <= int64_t(t.day * 1440); ++k)
	{
		elementsMinute(t, k);
		workMinute(t, k);
		livesMinute(t, k);
		callingMinute(t, k);
		if (k % 60 == 0) hour(t, int(k / 60 % 24));
	}
}
Json hoursWrite(const Town& t)
{
	Json j = Json::object();
	j.set("people", FolkIds[size_t(t.folk)]).set("landing", t.landing).set("hardness", t.hardness);
	j.set("yards", yardsWrite(t)).set("goods", goodsWrite(t)).set("elements", elementsWrite(t)).set("customs", customsWrite(t)).set("lives", livesWrite(t)).set("work", workWrite(t)).set("ending", endingWrite(t)).set("causes", causesWrite(t));
	return j;
}
void hoursRead(Town& t, const Json& j)
{
	// In this order: heaps lie in yards, tasks are about heaps.
	yardsRead(t, j["yards"]);
	goodsRead(t, j["goods"]);
	elementsRead(t, j["elements"]);
	customsRead(t, j["customs"]);
	livesRead(t, j["lives"]);
	workRead(t, j["work"]);
	causesRead(t, j["causes"]);
	endingRead(t, j["ending"]);
	goodsWake(t);
	workWake(t);
}

// ---- the verbs. In the calm game nobody understands them.

std::string Town::draw(YardKind kind, const std::vector<int>& tiles, int into) { return winter ? yardsDraw(*this, kind, tiles, into) : NotYet; }
std::string Town::rub(const std::vector<int>& tiles) { return winter ? yardsRub(*this, tiles) : NotYet; }
std::string Town::setCrop(int y, int crop) { return winter ? yardsCrop(*this, y, crop) : NotYet; }
std::string Town::setSpare(int y, bool yes) { return winter ? yardsSpare(*this, y, yes) : NotYet; }
std::string Town::setTakes(int y, const std::vector<uint8_t>& goods) { return winter ? yardsTakes(*this, y, goods) : NotYet; }
std::string Town::setFirst(int yard, int good) { return winter ? yardsFirst(*this, yard, good) : NotYet; }
std::string Town::setKeep(int yard, int loads) { return winter ? yardsKeep(*this, yard, loads) : NotYet; }
std::string Town::ask(int place, int hands, int urgency) { return winter ? workAsk(*this, place, hands, urgency) : NotYet; }
std::string Town::decide(const Customs& to) { return winter ? customsDecide(*this, to) : NotYet; }
std::string Town::light(int b, int from) { return winter ? elementsLight(*this, b, from) : NotYet; }
std::string Town::toFire(int person) { return winter ? livesToFire(*this, person) : NotYet; }
std::string Town::ring(float x, float y, Do what) { return winter ? workRing(*this, x, y, what) : NotYet; }
std::string Town::answer(int request, bool yes) { return winter ? customsAnswer(*this, request, yes) : NotYet; }
Reckoning Town::count(const Customs& so) const { return winter ? countNow(*this, so) : Reckoning{}; }
std::vector<Part> Town::why(const std::string& what, int id) const { return winter ? whyOf(*this, what, id) : std::vector<Part>{}; }
std::vector<Part> Town::chain(int cause) const { return chainOf(*this, cause); }
Weather Town::weather() const { return weatherAt(seed, day, hardness); }
}
