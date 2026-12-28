#include "Elements.h"
#include "Because.h"
#include "Calling.h"
#include "Customs.h"
#include "Goods.h"
#include "Hours.h"
#include "Lives.h"
#include "People.h"
#include "Save.h"
#include "Work.h"
#include <algorithm>
#include <cmath>

namespace nefes
{
namespace
{
constexpr int N = MapSize, All = N * N;
constexpr float Tau = 6.2831853f;
float smooth(float a, float b, float x) { x = std::clamp((x - a) / (b - a), 0.f, 1.f); return x * x * (3 - 2 * x); }
/** The valley's own habits, by seed. Drawing a plan takes too long for every frame and every day of the Count, so the last few are kept. */
const Climate& climateOf(uint32_t seed)
{
	struct Kept { uint32_t seed = 0; bool is = false; Climate year; };
	static thread_local std::array<Kept, 16> all;
	Kept& k = all[seed % 16];
	if (!k.is || k.seed != seed) { Plan p; p.draw(seed); k = { seed, true, p.year }; }
	return k.year;
}
/** Cold of the season alone, at each day of the year: coldest on day 18, mildest on day 8. The frost leaves within a day and a half, so that there is a thaw. */
float season(float d)
{
	static constexpr float By[21] = { .52f, .42f, .35f, .29f, .24f, .19f, .14f, .11f, .10f, .13f, .18f, .23f, .28f, .35f, .44f, .54f, .65f, .75f, .80f, .72f, .52f };
	const int i = std::clamp(int(d), 0, 19);
	return By[i] + (By[i + 1] - By[i]) * (d - float(i));
}
/** 0 to 1 and back, over so many days of the year. */
float within(float d, float from, float to) { return smooth(from, from + 1.5f, d) * smooth(to, to - 1.5f, d); }
}
// ---- 1 weather

Year yearOf(uint32_t seed, int year, int hardness)
{
	const Climate& c = climateOf(seed);
	Dice dice(seed * 2654435761u ^ uint32_t(year + 1) * 2246822519u);
	for (int k = 0; k < 4; ++k) dice.next();
	Year y;
	float* const all[] = { &y.hard, &y.dry, &y.early, &y.still, &y.wet };
	for (float* v : all) *v = dice.between(.15f, .65f);
	const float much = dice.between(.8f, 1);
	*all[size_t(dice.below(5))] = much;                                    // one thing people will tell of
	y.dry += (c.dry - .5f) * .3f; y.hard += (c.frost - .5f) * .3f; y.early += (c.frost - .5f) * .2f; y.wet += (c.snow - .5f) * .2f;
	const float more = .16f * float(hardness - 1);
	y.hard += more * 1.5f; y.early += more; y.dry += more * .6f;
	for (float* v : all) *v = std::clamp(*v, 0.f, 1.f);
	return y;
}
Weather weatherAt(uint32_t seed, double day, int hardness)
{
	const Climate& c = climateOf(seed);
	const Year y = yearOf(seed, int(std::floor(day / 20)), hardness);
	const float d = float(std::fmod(day, 20.)), hour = float((day - std::floor(day)) * 24);
	auto wave = [&](double often, uint32_t salt) { return noise(float(std::fmod(day * often, 4096.)), float(salt) + .5f, seed ^ (salt * 77)); };
	const float front = wave(.7, 3), shower = wave(5, 5), gust = wave(7, 11), spell = wave(.55, 13);
	const float summer = within(d, 4, 11), autumn = within(d, 9, 15.5f), winter = smooth(14, 16, d) * smooth(20, 19.4f, d);

	Weather x;
	// Rain comes with a front that is mild for the season; clear nights are the cold ones.
	const float dry = .16f + summer * (.18f + .5f * (y.dry - .5f)) + winter * .1f * (1 - 2 * c.snow) - autumn * .5f * std::max(0.f, y.wet - .5f);
	x.rain = std::clamp((-front + .35f * shower - dry) * 1.7f, 0.f, 1.f);
	const float clear = smooth(.1f, -.35f, -front - dry);
	const float noon = std::cos((hour - 4) / 24 * Tau);                    // 1 before dawn, -1 in the afternoon
	x.cold = season(d) + (.07f + .06f * clear) * noon + front * (.05f + .06f * (1 - summer))
		+ (y.hard - .5f) * .2f * smooth(13, 16.5f, d) * smooth(20, 19, d) + std::max(0.f, y.early - .5f) * .4f * within(d, 10, 14.5f);
	x.cold = std::clamp(x.cold + .03f * float(hardness - 1), 0.f, 1.f);
	// Wind: by hours and by days. A still winter hardly breathes; storms belong to autumn and winter.
	x.wind = c.wind * .9f + .28f * gust + .34f * spell - .05f * noon + .1f * std::max(autumn, winter) - .08f * summer + .04f * float(hardness - 1);
	x.wind = std::clamp(x.wind, 0.f, 1.f) * (1 - winter * 1.5f * std::max(0.f, y.still - .5f));
	const float turn = wave(.6, 23);
	x.from = c.from + 20 * wave(4, 29) + (turn < 0 ? -140 : 140) * smooth(c.steady * .42f, c.steady * .42f + .2f, std::fabs(turn));
	x.from -= 360 * std::floor(x.from / 360);
	// As long as the day is: from half past seven to half past four in the middle of winter, from half past five to eight in summer.
	const float dark = std::cos((d - 17.5f) / 20 * Tau), up = 6.5f + dark, down = 18.25f - 1.75f * dark;
	x.sun = std::max(0.f, std::sin(std::clamp((hour - up) / (down - up), 0.f, 1.f) * Tau / 2)) * (.85f - .15f * dark) * (.25f + .75f * clear) * (1 - .8f * std::min(1.f, x.rain * 3));
	return x;
}
bool streamOpen(float cold) { return cold < .92f; }

// ---- places

namespace
{
size_t tileOf(float x, float y) { return Land::at(std::clamp(int(x), 0, N - 1), std::clamp(int(y), 0, N - 1)); }
/** The Common Hearth burns under the sky. */
bool open(const BuildingDef& d) { return d.lee <= 0; }
struct Foot { int x0, y0, x1, y1; };                                       // x1 and y1 are the first tiles outside
Foot footOf(const Town& t, const Building& b) { const BuildingDef& d = t.def(b); return { b.x, b.y, b.x + Town::width(d, b.turn), b.y + Town::depth(d, b.turn) }; }
/** How much of the wind comes to its walls, 0 to 1. Its own lee is part of the field, therefore more than the mean of the tiles around it. */
float windOn(const Town& t, const Building& b)
{
	const Foot f = footOf(t, b);
	float sum = 0;
	int n = 0;
	for (int y = f.y0 - 1; y <= f.y1; ++y)
		for (int x = f.x0 - 1; x <= f.x1; ++x)
			if ((y < f.y0 || y >= f.y1 || x < f.x0 || x >= f.x1) && Land::inside(x, y)) sum += 1 - t.fields.lee[Land::at(x, y)], ++n;
	return n ? std::min(1.f, 1.4f * sum / float(n)) : 1;
}
/** How much faster it burns: up to twice as fast in a draft. */
float draftOf(const Town& t, const Building& b, float wind) { return 1 + std::min(1.f, .6f * wind * windOn(t, b) + .4f * b.wear); }

// ---- fires

constexpr float Gives[5] = { 0, .15f, .4f, .8f, 1.2f };                    // by state; docs/WINTER.md, step 2
constexpr float ALoad[5] = { 1, 24, 12, 6, 3 };                            // hours a load of dry wood lasts, by state; step 3. Embers: under ash
constexpr float Glow = .35f;                                               // of a load: what glows on when the fuel is burnt
constexpr float Morning = 6, Evening = 20;                                 // between them a fire is to burn; people sit up until they go to bed
constexpr float Calm = .25f;                                               // so much of the wind comes to a house behind a slope, a wood or another house
constexpr float Bitter = .45f;                                             // so cold that a household sees to its own fire before anything else
bool byDay(const Town& t) { const float h = t.hour(); return h >= Morning && h < Evening; }
/** By day, against so much cold. */
FireAt::State against(float cold) { return cold < .3f ? FireAt::Low : cold <= .7f ? FireAt::Burning : FireAt::Fierce; }
/** The mean cold of this day: a fire is kept by that and not by the hour, as the Count reckons with it. */
float coldToday(const Town& t)
{
	float sum = 0;
	for (int k = 0; k < 6; ++k) sum += weatherAt(t.seed, std::floor(t.day) + (2 + 4 * k) / 24., t.hardness).cold / 6;
	return sum;
}
bool lodges(const BuildingDef& d) { return d.beds > 0 || open(d); }        // people warm themselves at it; elsewhere it works
bool awake(const Person& p) { return p.task.what != Do::Sleep && p.stage != Stage::New; }
/** Those who belong to this workshop are at it: also while they fetch what it needs, and between two pieces of work. */
bool atWork(const Town& t, const Building& b)
{
	return b.hands > 0 && std::any_of(t.people.begin(), t.people.end(), [&](const Person& p) { return p.job == b.id && workTime(t, p) && (b.busy || (p.task.place == b.id && p.task.what != Do::Feed)); });
}
bool fuel(const Town& t, int good) { return good >= 0 && t.defs->goods[size_t(good)].burns > 0; }
/** All that could be burnt, in loads of wood. */
float allFuel(const Town& t) { float n = 0; for (size_t g = 0; g < t.store.size(); ++g) n += t.store[g] * t.defs->goods[g].burns; return n; }
/** Loads this fire burns on a day of so much cold, kept like this by night. */
float eats(const Town& t, const Building& b, float cold, FireAt::State night)
{
	const BuildingDef& d = t.def(b);
	if (!b.done || !d.hearth) return 0;
	if (night == FireAt::Out && d.kind == "ev") return 0;                  // its people are at the neighbors'
	const float draft = draftOf(t, b, .42f);                               // in an ordinary wind
	if (!lodges(d)) return b.hands > 0 ? draft * 9 / ALoad[FireAt::Burning] : 0;       // while somebody works there
	return draft * (Evening - Morning) / ALoad[against(cold)] + (night == FireAt::Out ? 0 : (24 - Evening + Morning) / ALoad[night]);
}
/** By night: embers. But nobody sleeps warm by them under the open sky in the frost: where a quarter of the town lies around the Common Hearth, it burns low, if the wood lasts until the thaw all the same. */
FireAt::State underAsh(const Town& t, const Building& b, float cold)
{
	if (cold <= Bitter || !open(t.def(b))) return FireAt::Embers;
	const auto out = std::count_if(t.people.begin(), t.people.end(), [&](const Person& p) { const Building* h = t.building(p.home); return !h || nightHome(t, *h) == b.id; });
	if (size_t(out) * 4 < t.people.size()) return FireAt::Embers;
	float day = 0;
	for (const Building& f : t.buildings) day += eats(t, f, cold, !keptAtNight(t, f, t.customs) ? FireAt::Out : open(t.def(f)) ? FireAt::Low : FireAt::Embers);
	return allFuel(t) >= day * float(20 - std::fmod(t.day, 20.)) ? FireAt::Low : FireAt::Embers;
}
/** How the fire of this building should burn at this hour. */
FireAt::State wanted(const Town& t, const Building& b, float cold)
{
	const BuildingDef& d = t.def(b);
	if (!lodges(d)) return atWork(t, b) ? FireAt::Burning : FireAt::Out;
	if (!open(d))
	{
		const bool used = d.kind == "ev" ? std::any_of(t.households.begin(), t.households.end(), [&](const Household& h) { return h.home == b.id; }) : b.hands > 0;
		if (!used || (d.kind == "ev" && !keptAtNight(t, b, t.customs))) return FireAt::Out;          // whoever sleeps by the neighbors' fire eats and sits there, too: that is what the order saves
	}
	return byDay(t) ? against(cold) : keptAtNight(t, b, t.customs) ? underAsh(t, b, cold) : FireAt::Out;
}
/** The Common Hearth, and the pot of coal before there is one: nobody's job and everybody's. It goes before every order, and it goes out only when there is nothing left to burn or nobody left who can carry it. */
bool everybodys(const Town& t, const FireAt& f) { const Building* b = t.building(f.building); return b ? t.def(*b).id == "ocak" : f.building < 0; }
/** The heap somebody takes from for this fire: what lies by it, else the nearest they can get to, however far. Forges ask for charcoal, everybody else for wood, and takes what there is. */
const Pile* heapFor(const Town& t, const FireAt& f, const Person* who = nullptr)
{
	const Building* b = t.building(f.building);
	const bool forge = b && !lodges(t.def(*b));
	const Pile* best = nullptr;
	float least = 1e9f;
	for (const Pile& p : t.piles)
	{
		if (!fuel(t, p.good)) continue;
		const float away = b && p.building == b->id ? -30 : std::hypot(p.x - f.x, p.y - f.y), burns = t.defs->goods[size_t(p.good)].burns;
		float d = away + 12 * p.wet + (burns < 1 ? 8 : burns > 1 && !forge ? 25 : 0);
		if (d >= least || p.n < .2f) continue;
		const float n = p.n - promised(t, p.id);
		if (d += 25 * std::max(0.f, .8f - n); n < .2f || d >= least) continue;       // rather a few steps more than a second walk
		if (who) { const Building* in = t.building(p.building); if (t.walk.piece(in ? peopleDoor(t, *in) : Spot{ p.x, p.y }) != t.walk.piece({ who->x, who->y })) continue; }
		least = d; best = &p;
	}
	return best;
}
/** What lies on it is mixed with what comes. */
void lay(const Town& t, FireAt& f, const Load& l)
{
	const float burns = t.defs->goods[size_t(l.good)].burns, n = l.n * std::min(1.f, burns), all = f.fuel + n;       // charcoal counts double by `coal`
	if (all <= 0) return;
	f.green = (f.green * f.fuel + (l.wet > .3f ? n * std::min(1.f, l.wet * 1.3f) : 0)) / all;
	f.coal = (f.coal * f.fuel + (burns > 1 ? n : 0)) / all;
	f.fuel = all;
}
/** Less than this lies on it: somebody has to put more. In the evening enough for the night. */
bool hungry(const Town& t, const FireAt& f)
{
	if (f.want == FireAt::Out || f.state == FireAt::Out) return false;
	if (f.state == FireAt::Embers && f.want > FireAt::Embers) return true;  // the ash has to come off in the morning, or bare coals need a log
	const float h = t.hour(), hours = byDay(t) ? 3 : 2 + Morning - h + (h >= Evening ? 24 : 0);
	return f.fuel * (1 - .5f * f.green + f.coal) < std::max(hours / ALoad[f.want], h >= Evening - 2 ? .6f : 0.f);
}
bool at(const FireAt& f, const Task& k) { return f.building >= 0 ? k.place == f.building : k.place < 0 && k.tile == int(tileOf(f.x, f.y)); }
bool isTaken(const Town& t, Do what, const FireAt& f) { return std::any_of(t.people.begin(), t.people.end(), [&](const Person& p) { return p.task.what == what && at(f, p.task); }); }
/** Enough lies on a cold hearth, or under ash that is to come off: whoever comes needs no log. */
bool ready(const FireAt& f) { return (f.state == FireAt::Out || (f.state == FireAt::Embers && f.banked && f.want > FireAt::Embers)) && f.fuel * (1 - .5f * f.green) > .3f; }
bool able(const Person& p) { return p.stage >= Stage::Young && p.body.strength > 0; }
/** Is it this one who sees to everybody's fire? Whoever is near and awake; from farther away only when nobody is; a child when none of the grown ones can stand. */
bool turnOf(const Town& t, const Person& p, const FireAt& f)
{
	if (p.stage == Stage::Child) return std::none_of(t.people.begin(), t.people.end(), able);
	return std::hypot(p.x - f.x, p.y - f.y) < 25 || std::none_of(t.people.begin(), t.people.end(), [&](const Person& q) { return able(q) && awake(q) && std::hypot(q.x - f.x, q.y - f.y) < 25; });
}
/** Where this one stands to see to that fire; false when they cannot get there. */
bool standBy(const Town& t, const Person& p, const FireAt& f, Spot& at)
{
	const int mine = t.walk.piece({ p.x, p.y });
	if (const Building* b = t.building(f.building)) return at = peopleDoor(t, *b), t.walk.piece(at) == mine;
	for (int k = 0; k < 16; ++k)
	{
		const float a = float(k % 8) * Tau / 8, r = k < 8 ? 1.f : 2.f;
		at = { std::clamp(f.x + r * std::cos(a), .01f, N - .01f), std::clamp(f.y + r * std::sin(a), .01f, N - .01f) };
		if (t.walk.piece(at) == mine) return true;
	}
	return false;
}
FireAt* fireFor(Town& t, const Task& k) { for (FireAt& f : t.fires) if (at(f, k)) return &f; return nullptr; }

// ---- why: what was decisive, and of several what the Keeper could have changed (docs/WINTER.md, "Causes")

/** What the orders say: all at one place, asked for at too many, free and never sent. Few only when nearly everybody had something to do. */
int whyOrders(Town& t)
{
	int grown = 0, most = 0, asked = 0;
	for (const Person& p : t.people) grown += p.stage >= Stage::Young;
	Cause c{ .key = "hands_away" };
	for (const Yard& y : t.yards) asked += y.hands;
	for (const Building& b : t.buildings) asked += b.hands;
	for (const Yard& y : t.yards) if (y.kind != YardKind::Wood && y.hands > most) most = y.hands, c.yard = y.id, c.building = -1;
	for (const Building& b : t.buildings) if (b.hands > most) most = b.hands, c.building = b.id, c.yard = -1;
	if (most * 3 >= grown && most) return because(t, c);
	return because(t, { .key = asked >= grown ? "hands_spread" : grown - asked >= std::max(3, grown / 4) ? "hands_free" : "hands_few" });
}
/** Why nobody did it today. */
int whyHands(Town& t)
{
	int grown = 0, sick = 0, weak = 0;
	for (const Person& p : t.people)
		if (p.stage >= Stage::Young)
		{
			const bool lies = std::max({ p.body.ill[size_t(Ill::Lung)], p.body.ill[size_t(Ill::Belly)], p.body.ill[size_t(Ill::Fever)], p.body.ill[size_t(Ill::Wound)] }) > .5f;
			++grown; sick += lies; weak += !lies && p.body.strength < .4f;
		}
	if (sick * 3 > grown) return because(t, { .key = "hands_ill" });
	if ((sick + weak) * 2 <= grown) return whyOrders(t);
	const auto empty = std::find_if(t.causes.rbegin(), t.causes.rend(), [](const Cause& c) { return c.key == "store_empty"; });
	return because(t, { .key = "hands_weak", .because = t.customs.ration > 0 ? because(t, { .key = "bowls_thin" }) : empty != t.causes.rend() ? empty->id : -1 });
}
/** What all the fires that are wanted now eat in a day like this. */
float aDay(const Town& t)
{
	const float cold = coldToday(t);
	float all = 0;
	for (const FireAt& f : t.fires) if (const Building* b = t.building(f.building); b && f.want != FireAt::Out) all += eatsADay(t, *b, cold, keptAtNight(t, *b, t.customs));
	return all;
}
/** Loads of what burns at least so well: what lies in unfinished houses, or all the rest. */
float fuelIn(const Town& t, bool sites, float least = 0)
{
	float n = 0;
	for (const Pile& p : t.piles)
		if (const float burns = t.defs->goods[size_t(p.good)].burns; burns > 0 && burns >= least)
			if (const Building* b = t.building(p.building); (b && !b->done) == sites) n += p.n * burns;
	return n;
}
int whyShort(Town& t)
{
	float homes = 0, works = 0, blown = 0;
	int many = 0, windy = -1;
	for (const FireAt& f : t.fires) { const Building* b = t.building(f.building); if (b && !lodges(t.def(*b))) works += f.ate; else homes += f.ate, many += f.ate > 1; }
	for (const FireAt& f : t.fires) if (blown += f.blown; f.building >= 0 && (windy < 0 || f.blown > fireOf(t, windy)->blown)) windy = f.building;
	int why = -1;
	if (const float in = fuelIn(t, true, 1); in > 1 && in + fuelIn(t, false, 1) > aDay(t)) why = because(t, { .key = "wood_in_sites", .much = in });
	else if (t.season() == 3 && std::none_of(t.yards.begin(), t.yards.end(), [](const Yard& y) { return y.kind == YardKind::Wood; })) why = because(t, { .key = "wood_frozen" });      // they lived on brushwood
	else if (works > 10 && works > homes * .7f) why = because(t, { .key = "kilns_ate", .much = works });
	else if (windy >= 0 && blown > 3 && blown > .12f * (homes + works)) why = because(t, { .key = "wind_ate", .much = blown, .because = because(t, { .key = "windy_spot", .building = windy }) });
	else if (t.customs.hearths == 0 && many > 3 && t.season() >= 2) why = because(t, { .key = "hearths_many" });
	else if (std::any_of(t.yards.begin(), t.yards.end(), [](const Yard& y) { return y.kind == YardKind::Wood && !y.spare; }) && yearOf(t.seed, int(t.day / 20), t.hardness).hard > .75f && t.season() == 3) why = because(t, { .key = "wood_tight", .because = because(t, { .key = "hard_winter" }) });
	else why = because(t, { .key = "wood_uncut", .because = std::any_of(t.yards.begin(), t.yards.end(), [](const Yard& y) { return y.spare; }) ? because(t, { .key = "woods_spared" }) : whyOrders(t) });
	return because(t, { .key = fuelIn(t, false) < 1 ? "wood_short" : "wood_brush", .because = why });
}
int whyWet(Town& t)
{
	const bool rained = std::any_of(t.piles.begin(), t.piles.end(), [&](const Pile& p) { return fuel(t, p.good) && p.building < 0 && p.wet > .5f; });
	return because(t, { .key = "wood_wet", .because = rained ? because(t, { .key = "wood_open" }) : because(t, { .key = "cut_late", .because = whyOrders(t) }) });
}
int whyUnminded(Town& t)
{
	const bool night = !byDay(t);
	const int why = night && t.customs.watch == 0 ? because(t, { .key = "watch_off" }) : night && t.customs.watch == 1 && t.hour() < Morning ? because(t, { .key = "watch_half" }) : -1;
	if (why >= 0) return because(t, { .key = "no_watch", .because = why });
	const int hands = whyHands(t);
	const Cause* c = causeAt(t, hands);
	return because(t, { .key = "no_watch", .because = c && c->key == "hands_ill" ? hands : -1 });
}
/** The nearest wood is so many steps off that somebody weak is gone for half a day: out and back at six tiles an hour. */
bool tooFar(Town& t, const FireAt& f)
{
	const Pile* p = heapFor(t, f);
	const Building* b = t.building(f.building);
	if (!p || (b && p->building == b->id)) return false;
	const Building* in = t.building(p->building);
	const Spot from = in ? peopleDoor(t, *in) : Spot{ p->x, p->y }, to = b ? peopleDoor(t, *b) : Spot{ f.x, f.y };
	float way = 0;
	Spot was = from;
	for (const Spot& s : t.walk.find(from, to)) way += std::hypot(s.x - was.x, s.y - was.y), was = s;
	return way > 24;
}
/** It is lower than it should be, or out. */
int whyLow(Town& t, const FireAt& f, const Weather& w)
{
	const bool out = f.state == FireAt::Out, sky = f.building < 0 || open(t.def(*t.building(f.building)));
	int why = -1;
	if (fuelIn(t, false) < 1 || fuelIn(t, false, 1) < aDay(t)) why = whyShort(t);
	else if (tooFar(t, f)) why = because(t, { .key = "wood_far" });
	else if (!out) why = -1;
	else if (f.green > .5f) why = whyWet(t);
	else if (sky && w.wind > .8f) why = because(t, { .key = "storm" });
	else if (!byDay(t) && std::none_of(t.people.begin(), t.people.end(), [](const Person& p) { return p.task.what == Do::Watch && p.task.there; })) why = whyUnminded(t);
	else if (std::none_of(t.people.begin(), t.people.end(), [&](const Person& p) { return able(p) && std::hypot(p.x - f.x, p.y - f.y) < 25; })) why = whyHands(t);
	else why = because(t, { .key = "wood_late" });
	return because(t, { .key = out ? "fire_out" : "fire_low", .building = f.building, .x = f.x, .y = f.y, .because = why });
}

/** Fuel for somebody who lights a fire with what lies near: this heap, or none. */
const Pile* nearHeap(const Town& t, const FireAt& f) { const Pile* p = heapFor(t, f); return p && std::hypot(p->x - f.x, p->y - f.y) < 15 ? p : nullptr; }
/** The nearest fire that burns, to take coal from; by building, -1: none, or the coal in the open. */
int nearestCoal(const Town& t, const FireAt& to)
{
	int best = -1;
	float near = 60;
	for (const FireAt& f : t.fires) if (f.state != FireAt::Out && f.id != to.id) if (const float d = std::hypot(f.x - to.x, f.y - to.y); d < near) near = d, best = f.building;
	return best;
}
/** One hour of one fire. */
void burn(Town& t, FireAt& f, const Weather& w, float cold, bool watched)
{
	const Building* b = t.building(f.building);
	const float wind = b ? 1 : 1 - t.fields.lee[tileOf(f.x, f.y)];
	f.want = b ? wanted(t, *b, cold) : byDay(t) ? against(cold) : FireAt::Embers;
	if (!byDay(t) && f.want == FireAt::Low && hungry(t, f) && !nearHeap(t, f)) f.want = FireAt::Embers;      // nobody walks through a night of frost for it
	if (f.want == FireAt::Out) f.asked = false;
	float strong = 0, comes = 0;
	const bool called = callingWind(t, f.x, f.y, strong, comes);
	// Somebody who is awake and sits by it, or the Watch on its way around.
	f.minder = -1;
	for (const Person& p : t.people) if (awake(p) && (b ? awayFrom(t, *b, p.x, p.y) : std::hypot(p.x - f.x, p.y - f.y) - 2) < 1.5f) { f.minder = p.id; break; }
	const bool minded = f.minder >= 0 || watched;

	const FireAt::State was = f.state;
	if (f.state != FireAt::Out)
	{
		const float draft = (f.banked ? 1 : b ? draftOf(t, *b, w.wind) : 1 + std::min(1.f, .8f * w.wind * wind)) * (called ? 1.5f : 1);
		const float rate = draft / ALoad[f.state] / (1 - .5f * f.green + f.coal), much = std::min(f.fuel, rate);
		f.fuel -= much; f.ate += much;
		if (!f.banked) f.blown += much * std::max(0.f, 1 - (b ? 1 + std::min(1.f, .6f * w.wind * Calm + .4f * b->wear) : 1 + .8f * w.wind * Calm) * (called ? 1.5f : 1) / draft);
		if (f.fuel <= .001f)
		{
			if (f.state > FireAt::Embers) f.state = FireAt::Embers, f.fuel = Glow, f.green = 0, f.coal = 0; else f.state = FireAt::Out, f.fuel = 0;
			f.banked = false;
		}
		else if (minded)
		{
			// What nobody needs is put out, and what lies on it is kept for the next time.
			// Bare coals do not flare up by themselves: that takes a log.
			f.state = f.want == FireAt::Out ? FireAt::Out : f.want > f.state && (f.fuel < .1f || (f.state == FireAt::Embers && !f.banked)) ? f.state : f.want;
			f.banked = f.state == FireAt::Embers;
		}
	}
	const bool bad = f.want != FireAt::Out && !f.asked && (f.state == FireAt::Out ? was != FireAt::Out : f.state < f.want && f.fuel < 1);
	if (f.state >= f.want) f.why = -1;
	else if (bad && cold > .2f) f.why = whyLow(t, f, w);
}
}
FireAt* fireOf(Town& t, int b) { for (FireAt& f : t.fires) if (b >= 0 && f.building == b) return &f; return nullptr; }
const FireAt* fireOf(const Town& t, int b) { for (const FireAt& f : t.fires) if (b >= 0 && f.building == b) return &f; return nullptr; }
float hoursLeft(const FireAt& f) { return f.state == FireAt::Out ? 0 : f.fuel * ALoad[f.state] * (1 - .5f * f.green + f.coal); }
float eatsADay(const Town& t, const Building& b, float cold, bool kept) { return eats(t, b, cold, kept ? underAsh(t, b, cold) : FireAt::Out); }

/** A fire for this building, still out. */
static FireAt& laid(Town& t, const Building& b)
{
	if (FireAt* f = fireOf(t, b.id)) return *f;
	const Spot m = middle(t, b);
	FireAt f;
	f.id = t.nextFire++; f.building = b.id; f.x = m.x; f.y = m.y;
	t.fires.push_back(f);
	return t.fires.back();
}
float elementsTake(Town& t, FireAt& f, float n)
{
	n = std::min(n, f.fuel);
	f.fuel -= n; f.banked = false;
	if (f.fuel > .1f) f.state = std::min(f.state, FireAt::Low); else f.state = FireAt::Out, f.fuel = 0;
	f.why = because(t, { .key = f.state == FireAt::Out ? "fire_out" : "fire_low", .building = f.building, .x = f.x, .y = f.y, .because = because(t, { .key = "called_away", .building = f.building, .x = f.x, .y = f.y }) });
	return n;
}
bool elementsCold(const Town& t, const Building& b)
{
	const FireAt* f = fireOf(t, b.id);
	if (!b.done || !t.def(b).hearth || (f && f->state != FireAt::Out)) return false;
	const Spot m = middle(t, b);
	FireAt here; here.building = b.id; here.x = m.x; here.y = m.y;
	return (f && f->fuel > .3f) || nearHeap(t, here);
}
bool elementsKindle(Town& t, int id, int from)
{
	const Building* b = t.building(id);
	if (!b || !elementsCold(t, *b)) return false;
	FireAt& f = laid(t, *b);
	if (f.fuel <= .3f) lay(t, f, take(t, nearHeap(t, f)->id, .5f));
	f.state = FireAt::Low; f.asked = false; f.from = from; f.why = -1;
	return f.fuel > 0;
}
static void sparks(Town& t, const FireAt& f, const Weather& w);
static void roofs(Town& t);
void elementsHour(Town& t)
{
	const Weather w = t.weather();
	const float cold = coldToday(t);
	const bool watched = std::any_of(t.people.begin(), t.people.end(), [](const Person& p) { return p.task.what == Do::Watch && p.task.there; });
	const float h = t.hour();
	std::erase_if(t.fires, [&](const FireAt& f) { return f.building >= 0 && !t.building(f.building); });
	if (std::fmod(t.day, 20.) < 1. / 24) for (FireAt& f : t.fires) f.ate = f.blown = 0;

	// A hearth that is finished around a fire in the open takes it in: that is how the coal of the first morning gets its place.
	for (const Building& b : t.buildings)
	{
		if (!b.done || !t.def(b).hearth) continue;
		// The pot of coal is carried to the Common Hearth from anywhere near, to any other only when it stands around it.
		if (const FireAt* has = fireOf(t, b.id); !has || has->state == FireAt::Out)
		{
			const int empty = has ? has->id : -1;
			for (FireAt& f : t.fires)
				if (f.building < 0 && f.state != FireAt::Out && awayFrom(t, b, f.x, f.y) < (t.def(b).id == "ocak" ? 40 : 1))
				{
					const Spot m = middle(t, b);
					f.building = b.id; f.x = m.x; f.y = m.y;
					std::erase_if(t.fires, [&](const FireAt& g) { return g.id == empty; });
					break;
				}
		}
		// Where people live or are to work, the fire is lit again without a word, as long as there is something to light: from the nearest coal, unless the Keeper says from whose.
		const FireAt* f = fireOf(t, b.id);
		if (f && (f->state != FireAt::Out || f->asked)) continue;
		if (((h >= Morning - 1 && h < Evening) || w.cold > Bitter || t.def(b).id == "ocak") && allFuel(t) >= .5f && wanted(t, b, cold) != FireAt::Out) { FireAt& n = laid(t, b); n.asked = true; n.from = nearestCoal(t, n); }
	}
	for (FireAt& f : t.fires) burn(t, f, w, cold, watched);
	static const std::string Far = "The wood lies too far off for tired legs.";
	for (const FireAt& f : t.fires)
		if (Building* b = t.building(f.building))
		{
			const Cause* low = causeAt(t, f.why);
			const Cause* c = low ? causeAt(t, low->because) : nullptr;
			if (c && c->key == "wood_far") b->says = Far; else if (b->says == Far) b->says.clear();
		}
	// When everybody sleeps and everybody's fire wants something, the nearest one gets up.
	for (const FireAt& f : t.fires)
	{
		if (!everybodys(t, f) || !((f.asked && f.state == FireAt::Out) || hungry(t, f)) || std::any_of(t.people.begin(), t.people.end(), [](const Person& p) { return able(p) && awake(p); })) continue;
		Person* up = nullptr;
		for (Person& p : t.people) if (able(p) && (!up || std::hypot(p.x - f.x, p.y - f.y) < std::hypot(up->x - f.x, up->y - f.y))) up = &p;
		if (up && heapFor(t, f, up)) drop(t, *up);
	}
	if (!watched) for (const FireAt& f : t.fires) sparks(t, f, w);

	// The stone foot takes in half of what is more than anybody needs and gives it back over eight hours. Walls wear, faster in frost and storm.
	for (Building& b : t.buildings)
	{
		if (!b.done) continue;
		const BuildingDef& d = t.def(b);
		const Spot m = middle(t, b);
		const float over = t.fields.fire[tileOf(m.x, m.y)] - std::max(.35f, .8f * w.cold);
		b.heat = d.hearth && !open(d) ? std::min(4.f, b.heat * .875f + std::max(0.f, over) * .5f) : 0;
		b.wear = std::min(1.f, b.wear + d.wear / 480 * (.4f + .6f * d.burns) * (1 + 3 * float(w.cold > .55f) + 4 * std::max(0.f, t.fields.damp[tileOf(m.x, m.y)] - .6f)) + (w.wind > .8f ? .0015f * windOn(t, b) : 0));
	}
	roofs(t);
}

int elementsShort(Town& t) { return whyShort(t); }
std::string elementsMayLight(const Town& t, int id, int from)
{
	const Building* b = t.building(id);
	if (!b || !t.def(*b).hearth) return "There's no hearth to light here.";
	if (!b->done) return "The hearth isn't finished yet.";
	if (const FireAt* f = fireOf(t, id); f && f->state != FireAt::Out) return "It's burning already.";
	if (const FireAt* f = fireOf(t, from); from >= 0 && (!f || f->state == FireAt::Out)) return "There's no coal left to carry over from there.";
	if (from == id) return "It can't light itself.";
	if (wanted(t, *b, coldToday(t)) == FireAt::Out) return !lodges(t.def(*b)) ? "Nobody is at work there." : t.def(*b).kind == "ev" && std::any_of(t.households.begin(), t.households.end(), [&](const Household& h) { return h.home == id; }) ? "They keep warm at the neighbors', as you ordered." : "Nobody lives there.";
	return "";
}
std::string elementsLight(Town& t, int id, int from)
{
	if (const std::string why = elementsMayLight(t, id, from); !why.empty()) return why;
	FireAt& f = laid(t, *t.building(id));
	f.asked = true; f.from = from;
	return "";
}
void elementsWant(const Town& t, const Building& b, std::vector<Want>& out)
{
	const BuildingDef& d = t.def(b);
	const FireAt* f = fireOf(t, b.id);
	if (!b.done || !d.hearth || (lodges(d) && f && f->want == FireAt::Out && !f->asked && byDay(t))) return;
	if (!f && lodges(d) && !open(d) && wanted(t, b, .5f) == FireAt::Out) return;
	const float day = eatsADay(t, b, t.weather().cold, true);
	if (day <= 0) return;
	const int wood = t.defs->good("odun"), coal = t.defs->good("komur");
	const bool forge = !lodges(d) && coal >= 0 && t.store[size_t(coal)] > 1;
	const float n = std::clamp(1.5f * day, 1.f, d.room > 0 ? .7f * float(d.room) : 8.f);       // for a day and a half
	const float has = lies(t, b.id, wood) + (coal >= 0 ? 2 * lies(t, b.id, coal) : 0) + (f ? f->fuel : 0);
	out.push_back({ forge ? coal : wood, forge ? n / 2 : n, has < .3f * day && t.weather().cold > .35f ? 2 : 1 });
}
Task elementsTask(const Town& t, const Person& p)
{
	Task k;
	if (p.stage == Stage::New) return k;
	const bool child = p.stage == Stage::Child;
	const float hour = t.hour();
	const bool night = hour >= Evening + 2 || hour < 5;
	const Fields& all = t.fields;
	if (!all.burns.empty() && p.body.strength > .3f && !child)
	{
		// A loose fire goes before everything: whoever is near, or hears the iron. One to a tile, with water when there is some, else with a wet sack and a broom.
		int tile = -1;
		float near = t.ringing.what == Do::Quench ? 60.f : 30.f;
		for (int i : all.burns)
		{
			float d = std::hypot(float(i % N) + .5f - p.x, float(i / N) + .5f - p.y), next = 0;
			for (int n = 0; n < 4; ++n) if (const int x = i % N + (n == 0) - (n == 1), y = i / N + (n == 2) - (n == 3); Land::inside(x, y) && all.blaze[Land::at(x, y)] <= 0) next = std::max(next, all.fuel[Land::at(x, y)]);
			if (next < .1f) d += 8;                                            // where it finds nothing more it goes out by itself
			if (d < near && !held(t, i)) near = d, tile = i;
		}
		if (tile >= 0)
		{
			const float x = float(tile % N) + .5f, y = float(tile / N) + .5f, d = std::max(.1f, std::hypot(p.x - x, p.y - y));
			k.what = Do::Quench; k.tile = tile; k.place = t.taken[size_t(tile)]; k.urgency = 2; k.hours = .08f; k.cause = blazeWhy(t, x, y);
			k.x = std::clamp(x + (p.x - x) / d * 1.4f, .01f, N - .01f); k.y = std::clamp(y + (p.y - y) / d * 1.4f, .01f, N - .01f);
			float least = 20;
			for (const Pile& q : t.piles) if (q.good == t.defs->good("su")) if (const float e = std::hypot(q.x - x, q.y - y); e < least && q.n - promised(t, q.id) > .1f) least = e, k.pile = q.id, k.good = q.good, k.n = std::min(.5f, q.n - promised(t, q.id));
			return k;
		}
	}
	// The nearest fire that needs somebody; one that glows before one that only wants more.
	const FireAt* best = nullptr;
	bool first = false;                                                    // before every order, and before lying down
	const bool bitter = t.weather().cold > Bitter;
	float least = night ? 45.f : 25.f;
	Spot stand, s;
	for (const FireAt& f : t.fires)
	{
		const bool light = f.asked && f.state == FireAt::Out;
		if ((!light && !hungry(t, f)) || !standBy(t, p, f, s)) continue;
		if (everybodys(t, f) && !isTaken(t, light ? Do::Light : Do::Feed, f) && turnOf(t, p, f)) { best = &f; stand = s; first = true; break; }
		if (child) continue;
		const bool own = f.building >= 0 && f.building == p.home;
		const float d = own && bitter ? -99 : std::hypot(p.x - f.x, p.y - f.y) - (own ? 10 : 0) - (f.state < f.want ? 6 : 0);
		if (d < least && !isTaken(t, light ? Do::Light : Do::Feed, f)) least = d, best = &f, stand = s, first = own && bitter;
	}
	if (best)
		if (const Pile* heap = ready(*best) ? nullptr : heapFor(t, *best, &p); heap || ready(*best))
		{
			const bool light = best->state == FireAt::Out;
			const FireAt* from = fireOf(t, best->from);
			const bool coal = (from && from->state != FireAt::Out) || std::any_of(t.fires.begin(), t.fires.end(), [](const FireAt& f) { return f.building < 0 && f.state != FireAt::Out; });
			k.what = light ? Do::Light : Do::Feed; k.place = best->building; k.skill = Skill::Fire;
			if (k.place < 0) k.tile = int(tileOf(best->x, best->y)), k.x = stand.x, k.y = stand.y;
			if (heap) k.pile = heap->id, k.good = heap->good, k.n = std::min(light && heap->building == best->building ? .5f : 1.f, heap->n - promised(t, heap->id));      // whoever has to go somewhere for it brings a whole load
			// shortcut: the way to the other hearth is counted as time, nobody is seen carrying the coal; two ways once Task knows two places
			k.hours = !light ? .1f : coal ? .2f + (from ? std::hypot(from->x - best->x, from->y - best->y) / 60 : .1f) : 1.5f;
			k.urgency = first || (best->state < FireAt::Low && best->want > FireAt::Embers) ? 2 : 1; k.cause = best->why;
			return k;
		}
	if (child) return k;
	// Snow on the roofs.
	if (!night)
		for (const Building& b : t.buildings)
			if (b.done && !open(t.def(b)) && awayFrom(t, b, p.x, p.y) < 25)
				if (const Spot m = middle(t, b); all.snow[tileOf(m.x, m.y)] > .3f && std::none_of(t.people.begin(), t.people.end(), [&](const Person& q) { return q.task.what == Do::Shovel && q.task.place == b.id; }))
				{
					k.what = Do::Shovel; k.place = b.id; k.hours = .06f * float(t.def(b).w * t.def(b).d); k.urgency = all.snow[tileOf(m.x, m.y)] > .5f ? 2 : 1;
					return k;
				}
	// The Watch: one for each dozen fires, another one every night, until midnight or until the morning.
	if (!night || t.customs.watch == 0 || (t.customs.watch == 1 && hour < 5)) return k;
	const int fires = int(std::count_if(t.fires.begin(), t.fires.end(), [](const FireAt& f) { return f.state != FireAt::Out; }));
	int able = 0, mine = -1;
	auto fit = [](const Person& q) { return (q.stage == Stage::Grown || q.stage == Stage::Young) && q.body.strength > .5f; };
	for (const Person& q : t.people) if (fit(q)) { if (q.id == p.id) mine = able; ++able; }
	if (mine < 0 || !fires || able < 4) return k;
	const int need = 1 + (fires - 1) / 12, tonight = int(t.day + .5) * need % able;
	const int turn = (mine - tonight + able) % able;
	if (turn >= need) return k;
	const FireAt& next = t.fires[size_t((int(hour) * 7 + turn * 5) % int(t.fires.size()))];
	k.what = Do::Watch; k.place = next.building; k.skill = Skill::Fire; k.hours = .8f; k.urgency = 1;
	if (k.place < 0) k.tile = int(tileOf(next.x, next.y)), k.x = std::clamp(next.x + 1, .01f, N - .01f), k.y = next.y;
	return k;
}
void elementsDone(Town& t, Person& p, const Task& task)
{
	Fields& all = t.fields;
	if (task.what == Do::Shovel) { if (const Building* b = t.building(task.place)) { const Foot o = footOf(t, *b); for (int y = o.y0; y < o.y1; ++y) for (int x = o.x0; x < o.x1; ++x) all.snow[Land::at(x, y)] = std::min(all.snow[Land::at(x, y)], .02f); } return; }
	if (task.what == Do::Quench)
	{
		if (task.tile < 0) return;
		const float water = p.load.good == t.defs->good("su") ? std::min(1.f, 2 * p.load.n) : 0, much = water > 0 ? 1.2f * water : .4f;
		for (int n = 0; n < 5; ++n)
			if (const int x = task.tile % N + (n == 1) - (n == 2), y = task.tile / N + (n == 3) - (n == 4); Land::inside(x, y))
				if (const size_t i = Land::at(x, y); all.blaze[i] > 0 || !n) all.blaze[i] = std::max(.01f, all.blaze[i] - much * (n ? .5f : 1.f)), all.damp[i] = std::min(1.f, all.damp[i] + (.1f + .6f * water) * (n ? .5f : 1.f));      // the next turn of the fire sees what is left of it
		if (t.taken[size_t(task.tile)] < 0) all.fuel[size_t(task.tile)] = std::max(0.f, all.fuel[size_t(task.tile)] - .2f);
		if (water > 0) p.load = {};
		return;
	}
	learn(t, p, Skill::Fire, std::max(.1f, task.hours));
	if (task.what != Do::Feed && task.what != Do::Light) return;
	FireAt* f = fireFor(t, task);
	const bool log = f && fuel(t, p.load.good) && p.load.n > 0;            // Work puts down what is left on the back
	if (!f || (!log && !ready(*f))) return;
	if (f->state == FireAt::Out)                                           // also when it went out while somebody was on the way with a log
	{
		// Whose coal it was is remembered on both sides.
		for (Household& h : t.households) for (Household& g : t.households)
			if (f->building >= 0 && f->from >= 0 && f->from != f->building && h.home == f->building && g.home == f->from)
			{
				if (std::find(h.coalKin.begin(), h.coalKin.end(), g.id) == h.coalKin.end()) h.coalKin.push_back(g.id);
				if (std::find(g.coalKin.begin(), g.coalKin.end(), h.id) == g.coalKin.end()) g.coalKin.push_back(h.id);
			}
		f->state = FireAt::Low; f->asked = false;
	}
	if (log) lay(t, *f, p.load), p.load = {};
	if (f->state != FireAt::Out && f->want > f->state) f->state = f->want, f->banked = f->state == FireAt::Embers;
	if (f->state >= f->want) f->why = -1;
	f->minder = p.id;
}

// ---- 2 fields. Each has its turn every twelve minutes, the loose fire every six. Everything spreads to the four neighbors only, by a fixed share.

namespace
{
constexpr float Turn12 = .2f;                                               // hours between two turns
/** Metres of the ground, by tile. */
const std::vector<float>& heights(const Town& t)
{
	static thread_local std::vector<float> h;
	h.resize(size_t(All));
	const std::vector<float>& c = t.land.height;
	for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) { const size_t k = size_t(y) * (N + 1) + size_t(x); h[Land::at(x, y)] = (c[k] + c[k + 1] + c[k + N + 1] + c[k + N + 2]) / 4; }
	return h;
}
/** 1 where water stands or runs, or where the clouds are, as the ground is now. */
const std::vector<uint8_t>& waters(const Town& t)
{
	static thread_local std::vector<uint8_t> all;
	const std::vector<float>& h = heights(t);
	all.resize(size_t(All));
	for (size_t i = 0; i < size_t(All); ++i) all[i] = t.land.pond[i] || h[i] < .05f;
	return all;
}
/** How much stands on a tile that shades it, holds its soil and can burn: 0 none, 1 a tree. */
const std::vector<float>& trees(const Town& t)
{
	static thread_local std::vector<float> all;
	all.assign(size_t(All), 0);
	for (const Plant& p : t.land.plants) if (!p.gone && !stone(p)) { float& v = all[tileOf(p.x, p.y)]; v = std::min(1.f, v + (tree(p) ? .8f : .2f) * p.size); }
	return all;
}
void eachTile(const Foot& f, auto&& what) { for (int y = std::max(0, f.y0); y < std::min(N, f.y1); ++y) for (int x = std::max(0, f.x0); x < std::min(N, f.x1); ++x) what(Land::at(x, y)); }
/** The snow that melts in one turn, metres. */
float melting(const Weather& w) { return (std::max(0.f, .5f - w.cold) * .16f + (w.cold < .5f ? .02f * w.rain : 0)) * Turn12; }
/** How much higher the river stands than usual, metres: rain of the last three days, and all the snow that melts just now. */
float highWater(const Town& t, const Weather& w)
{
	float rain = 0, snow = 0;
	for (int k = 0; k < 24; ++k) if (const double day = t.day - k / 8.; day > 0) if (const Weather q = weatherAt(t.seed, day, t.hardness); q.cold < .5f) rain += q.rain / 8 * std::exp(-float(k) / 10);
	const float melt = melting(w);
	for (float v : t.fields.snow) snow += std::min(v, melt);
	return std::clamp((rain - .32f) * 1.5f, 0.f, .8f) + std::min(.8f, snow / float(All) / Turn12 * 30);
}
}
float thawing(const Weather& w) { return melting(w) / Turn12; }

/** What gives lee: how high it stands above the ground. */
static void leeField(Town& t, const Weather& w)
{
	static thread_local std::vector<float> top;
	const std::vector<float>& ground = heights(t);
	top = ground;
	for (const Plant& p : t.land.plants) if (!p.gone && p.size > .5f && !stone(p)) if (const size_t i = tileOf(p.x, p.y); top[i] < ground[i] + 6) top[i] += 2.5f;
	for (const Building& b : t.buildings) if (b.built > .5f) eachTile(footOf(t, b), [&](size_t i) { top[i] += 4 * t.def(b).lee; });
	shelter(ground, top, w.from, t.fields.lee);
}
/** Snow falls when it is colder than .5, deepest in the lee, and thaws below; it lies on roofs as well, a little less on those with a fire beneath. */
static void snowField(Town& t, const Weather& w)
{
	Fields& f = t.fields;
	const std::vector<uint8_t>& wet = waters(t);
	const float falls = w.cold > .5f ? .022f * w.rain * Turn12 : 0, melt = melting(w);
	for (int i = 0; i < All; ++i)
	{
		const size_t k = size_t(i);
		float& s = f.snow[k];
		if (s <= 0 && falls <= 0) continue;
		if (wet[k]) { s = 0; continue; }                                       // water takes it
		const float warm = .03f * (t.land.lie.warm[k] > .4f) + .012f * std::max(0.f, f.fire[k] - .35f), gone = std::min(s, melt + warm * Turn12);
		s = std::min(2.f, s - gone + falls * (.8f + .5f * f.lee[k]));
		f.damp[k] = std::min(1.f, f.damp[k] + gone * 1.5f);
	}
}
/** Rain and thaw make it damp, sun and wind take it, frost keeps it; it goes downhill and seeps away, fast through black rock. Roofs keep it off, as far as they are whole. */
static void dampField(Town& t, const Weather& w)
{
	Fields& f = t.fields;
	const Lie& l = t.land.lie;
	const std::vector<uint8_t>& wet = waters(t);
	static thread_local std::vector<float> was, more;
	was = f.damp; more.assign(size_t(All), 0);
	const float rain = w.cold < .55f ? .1f * w.rain * Turn12 : 0, ice = w.cold > .55f ? .15f : 1;
	for (int y = 0; y < N; ++y)
		for (int x = 0; x < N; ++x)
		{
			const size_t i = Land::at(x, y);
			if (wet[i]) { f.damp[i] = 1; continue; }
			float d = was[i];
			const float near = (was[x ? i - 1 : i] + was[x < N - 1 ? i + 1 : i] + was[y ? i - N : i] + was[y < N - 1 ? i + N : i]) / 4;
			d += (near - d) * .06f + rain;
			d -= ((.005f + .02f * w.sun + .012f * w.wind * (1 - f.lee[i])) * (1.15f - w.cold) * d + .03f * l.leak[i] * std::max(0.f, d - .3f) + .03f * std::max(0.f, d - .6f)) * ice * Turn12;
			if (const float over = std::max(0.f, d - .7f) * .12f * std::min(1.f, l.fall[i] * 2) * ice; over > 0 && l.down[i] >= 0) d -= over, more[size_t(l.down[i])] += over;
			if (d > 1) f.water[i] = std::min(3.f, f.water[i] + (d - 1) * .05f), d = 1;
			f.damp[i] = std::max(0.f, d);
		}
	for (size_t i = 0; i < size_t(All); ++i) if (more[i] > 0) f.damp[i] = std::min(1.f, f.damp[i] + more[i]);
	for (const Building& b : t.buildings)
	{
		if (!b.done || open(t.def(b))) continue;
		const float roof = rain * (.95f - .7f * b.wear);
		eachTile(footOf(t, b), [&](size_t i) { if (!wet[i]) f.damp[i] = std::clamp(f.damp[i] - roof - .05f * f.fire[i] * Turn12, .05f, 1.f); });
	}
}
/** Too deep to wade through, by nature or while the stream is in flood. */
bool elementsDeep(const Town& t, int x, int y)
{
	const size_t i = Land::at(x, y);
	return !t.land.pond[i] && t.land.heightAt(float(x) + .5f, float(y) + .5f) - (i < t.fields.water.size() ? t.fields.water[i] : 0) < -Walk::Deep;
}
/** Water beside the river and the pools: it rises there and finds its own way over the land, one tile each turn. */
static void waterField(Town& t, const Weather& w)
{
	Fields& f = t.fields;
	const Lie& l = t.land.lie;
	const std::vector<uint8_t>& wet = waters(t);
	const std::vector<float>& h = heights(t);
	static thread_local std::vector<float> top, more;
	top.resize(size_t(All)); more.assign(size_t(All), 0);
	const float rise = highWater(t, w);
	for (size_t i = 0; i < size_t(All); ++i)
	{
		if (wet[i]) f.water[i] += ((l.fresh[i] ? rise : .3f * rise) - f.water[i]) * .15f;
		top[i] = (wet[i] ? 0 : h[i]) + f.water[i];
	}
	for (const Pool& p : t.land.pools)
		for (int y = std::max(0, int(p.y - p.r) - 1); y < std::min(N, int(p.y + p.r) + 2); ++y) for (int x = std::max(0, int(p.x - p.r) - 1); x < std::min(N, int(p.x + p.r) + 2); ++x)
			if (const size_t i = Land::at(x, y); t.land.pond[i] && std::hypot(float(x) + .5f - p.x, float(y) + .5f - p.y) < p.r + 1.5f) f.water[i] *= .5f, top[i] = p.z + f.water[i];
	auto flow = [&](size_t a, size_t b)
	{
		const float d = top[a] - top[b];
		const size_t from = d > 0 ? a : b, to = d > 0 ? b : a;
		if (wet[from] ? (wet[to] || f.water[from] < .02f) : f.water[from] <= 0) return;
		const float much = std::min(.22f * std::fabs(d), wet[from] ? f.water[from] : f.water[from] * .24f);
		if (!wet[from]) more[from] -= much;
		if (!wet[to]) more[to] += much;
	};
	for (int y = 0; y < N; ++y) for (int x = 0; x < N; ++x) { const size_t i = Land::at(x, y); if (x < N - 1) flow(i, i + 1); if (y < N - 1) flow(i, i + N); }
	for (size_t i = 0; i < size_t(All); ++i)
	{
		if (wet[i] || (f.water[i] <= 0 && more[i] <= 0)) continue;
		float& v = f.water[i];
		v = std::min(3.f, v + more[i]);
		if (v > .01f) f.damp[i] = std::min(1.f, f.damp[i] + .15f), f.strength[i] = std::min(1.f, f.strength[i] + .0004f);      // the river leaves silt
		v = std::max(0.f, v - (.004f + .02f * l.leak[i] + .01f * w.sun) * Turn12 * 5);
	}
	// What could be waded through may be too deep now, and the other way round.
	bool turned = false;
	for (size_t i = 0; i < size_t(All); ++i)
		if (float& c = t.walk.cost[i]; wet[i] && t.taken[i] < 0 && (c == Walk::Wade || c == 60))
			if (const float now = elementsDeep(t, int(i) % N, int(i) / N) ? 60 : Walk::Wade; c != now) c = now, turned = true;
	t.walk.version += turned;
}
/** From the chimneys with the wind; when the air is still it sinks into the hollows and stays. Green wood smokes five times as much as dry, charcoal hardly at all. */
static void smokeField(Town& t, const Weather& w)
{
	Fields& f = t.fields;
	const Lie& l = t.land.lie;
	static thread_local std::vector<float> was;
	for (const FireAt& q : t.fires)
	{
		if (q.state == FireAt::Out) continue;
		const Building* b = t.building(q.building);
		const float much = 1.1f * Turn12 / ALoad[q.state] * (1 + 4 * q.green) * (1 - .9f * q.coal) * (q.banked ? .5f : 1);
		eachTile(b ? footOf(t, *b) : Foot{ int(q.x), int(q.y), int(q.x) + 1, int(q.y) + 1 }, [&](size_t i) { f.smoke[i] = std::min(1.f, f.smoke[i] + much); });
	}
	for (int k : f.burns) if (const size_t i = size_t(k); true) f.smoke[i] = std::min(1.f, f.smoke[i] + .3f * f.blaze[i]);
	was = f.smoke;
	const float r = w.from * Tau / 360, u = -std::cos(r), v = -std::sin(r), all = std::fabs(u) + std::fabs(v), share = std::fabs(u) / all, still = smooth(.2f, .05f, w.wind), thins = .05f + .22f * w.wind + .3f * w.rain;
	const int dx = u > 0 ? 1 : -1, dy = v > 0 ? 1 : -1;
	for (int y = 0; y < N; ++y)
		for (int x = 0; x < N; ++x)
		{
			const size_t i = Land::at(x, y);
			const float s = was[i];
			if (s <= 0) continue;
			const float goes = std::min(.9f, .06f + 1.1f * w.wind * (1 - .6f * f.lee[i])), sinks = still * .25f * float(l.down[i] >= 0) * std::min(1.f, l.fall[i] * 2);
			f.smoke[i] -= s * goes + s * sinks * (1 - goes);
			if (x + dx >= 0 && x + dx < N) f.smoke[Land::at(x + dx, y)] += s * goes * share;
			if (y + dy >= 0 && y + dy < N) f.smoke[Land::at(x, y + dy)] += s * goes * (1 - share);
			if (l.down[i] >= 0) f.smoke[size_t(l.down[i])] += s * sinks * (1 - goes);
		}
	for (size_t i = 0; i < size_t(All); ++i) { float& s = f.smoke[i]; s = std::min(1.f, s * (1 - thins * (1 - .6f * still * smooth(.2f, 1.5f, l.hollow[i])))); if (s < .002f) s = 0; }
}
/** From the sick, from wash water and from what rots; down with the water, along the river, and gone in five days. */
static void foulField(Town& t, const Weather& w)
{
	Fields& f = t.fields;
	const Lie& l = t.land.lie;
	const std::vector<uint8_t>& wet = waters(t);
	auto comes = [&](size_t i, float much) { f.foul[i] = std::min(1.f, f.foul[i] + much); };
	for (const Person& p : t.people)
	{
		const float ill = std::max(p.body.ill[size_t(Ill::Belly)], p.body.ill[size_t(Ill::Fever)]);
		comes(tileOf(p.x, p.y), .0012f + (ill > .3f ? .012f * ill : 0));
	}
	for (const Pile& p : t.piles) if (p.fresh < .15f && t.defs->goods[size_t(p.good)].keeps > 0) comes(tileOf(p.x, p.y), .004f * std::min(3.f, p.n));
	static thread_local std::vector<float> was;
	was = f.foul;
	const float washes = w.cold > .6f ? .005f : .02f + .2f * w.rain;
	for (size_t i = 0; i < size_t(All); ++i)
	{
		if (was[i] <= 0) continue;
		const bool river = wet[i] || l.stream[i] >= 0;
		const int to = l.stream[i] >= 0 ? l.stream[i] : wet[i] ? -1 : l.down[i];
		if (!river && to < 0) continue;                                       // a hollow keeps it
		const float goes = river ? .6f : washes * std::min(1.f, .1f + l.fall[i]) * f.damp[i];
		f.foul[i] -= was[i] * goes;
		if (to >= 0) f.foul[size_t(to)] += was[i] * goes * (!river && wet[size_t(to)] ? .5f : .95f);      // the river makes it thin
	}
	for (float& v : f.foul) { v = std::min(1.f, v * .9952f); if (v < .001f) v = 0; }
}
/** A slope of loose ground comes down after long rain or thaw, and takes along what stands below. */
static void slide(Town& t, int from)
{
	Fields& f = t.fields;
	const Lie& l = t.land.lie;
	const float much = f.depth[size_t(from)] * .6f;
	f.depth[size_t(from)] -= much;
	int at = from, hit = -1;
	for (int k = 0; k < 9 && l.down[size_t(at)] >= 0; ++k)
	{
		at = l.down[size_t(at)];
		if (const int b = t.taken[size_t(at)]; b >= 0 && b != hit)
		{
			hit = b;
			Building& q = *t.building(b);
			q.wear = std::min(1.f, q.wear + .3f);
			const int why = l.wood[size_t(from)] > .3f ? because(t, { .key = "slope_bare" }) : because(t, { .key = "built_under", .building = b });
			const int c = because(t, { .key = "slide", .building = b, .because = why });
			tell(t, Notice::Say, "A slope came down", causeSays(t, *causeAt(t, c)), b);
		}
		if (l.fall[size_t(at)] < .3f) break;
	}
	f.depth[size_t(at)] = std::min(1.f, f.depth[size_t(at)] + much * .7f);
}
/** Hard rain carries the soil of bare slopes to the lower neighbor, storm the dust of bare dry ground out of the valley: for good. */
static void depthField(Town& t, const Weather& w)
{
	Fields& f = t.fields;
	const Lie& l = t.land.lie;
	const float rain = w.cold < .5f ? std::max(0.f, w.rain - .4f) : 0, storm = std::max(0.f, w.wind - .7f);
	const bool soaked = (rain > .1f || melting(w) > .002f) && w.cold < .5f;
	if (rain <= 0 && storm <= 0 && !soaked) return;
	const std::vector<uint8_t>& wet = waters(t);
	const std::vector<float>& tree = trees(t);
	int slides = -1;
	for (int i = 0; i < All; ++i)
	{
		const size_t k = size_t(i);
		if (wet[k] || l.down[k] < 0 || f.depth[k] <= .02f || t.taken[k] >= 0 || t.path[k]) continue;
		const Sown& s = t.sown[k];
		const float cover = f.snow[k] > .05f ? 1 : std::min(1.f, tree[k] + (s.tilled ? .5f * s.grown : t.land.ground[k] == Ground::Cimen ? .85f : t.land.ground[k] == Ground::Asi || t.land.ground[k] == Ground::Solgun ? .6f : .3f));
		if (cover >= 1) continue;
		const float bare = 1 - cover, washed = rain * .006f * Turn12 * smooth(.15f, .9f, l.fall[k]) * bare * f.depth[k], blown = storm * .01f * Turn12 * (1 - f.lee[k]) * smooth(.4f, .15f, f.damp[k]) * bare;
		f.depth[k] = std::max(0.f, f.depth[k] - washed - blown);
		float& to = f.depth[size_t(l.down[k])];
		if (washed > 0 && !wet[size_t(l.down[k])]) to = std::min(1.f, to + washed * .7f), f.strength[size_t(l.down[k])] = std::min(1.f, f.strength[size_t(l.down[k])] + washed * .4f);
		if (soaked && slides < 0 && bare > .45f && l.fall[k] > .9f && f.damp[k] > .93f && f.depth[k] > .3f && t.dice.unit() < .0004f) slides = i;
	}
	if (slides >= 0) slide(t, slides);
}
/** What a loose fire would find. Dryness is felt at once; what has burnt grows back in days. */
static void fuelField(Town& t, int x0 = 0, int y0 = 0, int x1 = N, int y1 = N, bool now = false)
{
	Fields& f = t.fields;
	const std::vector<uint8_t>& wet = waters(t);
	const std::vector<float>& tree = trees(t);
	eachTile({ x0, y0, x1, y1 }, [&](size_t i)
	{
		if (t.taken[i] >= 0) return;
		const Ground g = t.land.ground[i];
		float has = 0;
		if (!wet[i])
		{
			const float grass = t.path[i] ? 0 : t.sown[i].tilled ? .5f * t.sown[i].grown : g == Ground::Solgun ? .6f : g == Ground::Cimen || g == Ground::Asi ? .5f : g == Ground::Bazalt ? .1f : 0;
			has = grass * smooth(.5f, .12f, f.damp[i]) * (f.snow[i] < .03f) + .6f * tree[i] * smooth(.65f, .2f, f.damp[i]) * (t.path[i] ? 0 : 1);
		}
		has = std::min(has, 1.f);
		f.fuel[i] = now ? has : std::min(has, f.fuel[i] + .006f);
	});
	for (const Pile& p : t.piles)
		if (const float burns = t.defs->goods[size_t(p.good)].burns; burns > 0 && p.building < 0) { float& v = f.fuel[tileOf(p.x, p.y)]; v = std::max(v, std::min(.7f, .1f * p.n * burns) * (1 - .8f * p.wet)); }
	for (const Building& b : t.buildings) eachTile(footOf(t, b), [&](size_t i) { f.fuel[i] = f.blaze[i] > 0 ? f.fuel[i] : b.built < .2f ? 0 : t.def(b).burns * (.5f + .4f * (1 - f.damp[i])) * (1 - .3f * std::min(1.f, 4 * f.snow[i])); });
}

// ---- the loose fire

/** Why it could get across to this building: the first that is true of those in data/causes.json. */
static int whyJumped(Town& t, const Building& b, int from, const Weather& w)
{
	int why = -1;
	if (const int next = t.taken[size_t(from)]; next >= 0 && next != b.id) why = because(t, { .key = "houses_close" });
	else if (w.wind > .8f) why = because(t, { .key = "storm" });
	else why = because(t, { .key = "dry_grass", .building = b.id, .because = yearOf(t.seed, int(t.day / 20), t.hardness).dry > .6f && t.season() == 1 ? because(t, { .key = "dry_summer" }) : -1 });
	return because(t, { .key = "jumped", .building = b.id, .because = why });
}
int blazeWhy(const Town& t, float x, float y)
{
	for (size_t i = t.causes.size(); i-- > 0;)
		if (const Cause& c = t.causes[i]; (c.key == "blaze" || c.key == "jumped") && t.day - c.day < 2 && std::hypot(c.x - x, c.y - y) < 25) return c.id;
	return -1;
}
/** Fire where it should not be. `from`: the tile it comes from, -1: a spark of a hearth. */
static void catches(Town& t, int tile, int from, const Weather& w)
{
	Fields& f = t.fields;
	const int id = t.taken[size_t(tile)];
	bool fresh = false;
	if (Building* b = t.building(id)) { fresh = true; eachTile(footOf(t, *b), [&](size_t i) { fresh = fresh && f.blaze[i] <= 0; }); }
	if (const auto at = std::lower_bound(f.burns.begin(), f.burns.end(), tile); at == f.burns.end() || *at != tile) f.burns.insert(at, tile);
	f.blaze[size_t(tile)] = std::max(f.blaze[size_t(tile)], .3f);
	if (fresh && from >= 0) { const int c = whyJumped(t, *t.building(id), from, w); tell(t, Notice::Say, "Fire!", causeSays(t, *causeAt(t, c)), id); }
}
bool elementsSpark(Town& t, int tile, int why)
{
	Fields& f = t.fields;
	const size_t i = size_t(tile);
	if (f.blaze[i] > 0 || f.fuel[i] < .3f || f.damp[i] > .4f || f.snow[i] > .02f || f.water[i] > .02f) return false;
	catches(t, tile, -1, t.weather());
	because(t, { .key = "blaze", .building = t.taken[i], .x = float(tile % N) + .5f, .y = float(tile / N) + .5f, .because = why });
	return true;
}
/** A house that nothing holds up any more. What was in it lies on its ground, if it did not burn; what it was made of is gone. */
static void fallsIn(Town& t, int id, int why, const char* text)
{
	Building* b = t.building(id);
	if (!b) return;
	const Foot o = footOf(t, *b);
	for (Person& p : t.people)
		if (p.x >= float(o.x0) && p.x < float(o.x1) && p.y >= float(o.y0) && p.y < float(o.y1)) p.body.ill[size_t(Ill::Wound)] = std::max(p.body.ill[size_t(Ill::Wound)], .75f), p.body.why[size_t(Ill::Wound)] = why;
	const std::string name = t.def(*b).name;
	b->done = false;                                                       // nothing of it is given back
	if (!t.remove(id).empty()) { b->done = true; b->wear = .9f; return; }      // the Common Hearth is never lost
	t.notices.back().title = name; t.notices.back().text = text;
}
/** It takes the fuel of its tile and jumps to what can burn, downwind first; over bare ground only one tile, over two when it storms. */
static void blazeField(Town& t, const Weather& w)
{
	Fields& f = t.fields;
	if (f.burns.empty()) return;
	constexpr float Hours = Turn12 / 2;
	std::vector<std::pair<int, int>> next;                                 // tile, from
	std::vector<int> ruined;
	const std::vector<int> now = f.burns;
	for (int i : now)
	{
		const size_t k = size_t(i);
		float& b = f.blaze[k];
		Building* house = t.building(t.taken[k]);
		const float most = f.water[k] > .03f || f.snow[k] > .25f ? 0 : std::min(1.f, f.fuel[k] * 2.4f) * (1 - .55f * w.rain) * smooth(.95f, .5f, f.damp[k]);
		b += (most - b) * .45f;
		f.damp[k] = std::max(.05f, f.damp[k] - .08f * b);
		f.fuel[k] = std::max(0.f, f.fuel[k] - b * Hours * (house ? .12f : t.land.ground[k] == Ground::Cimen ? .7f : .9f));
		if (house)
		{
			const BuildingDef& d = t.def(*house);
			house->wear = std::min(1.f, house->wear + b * Hours * .3f * d.burns / float(d.w * d.d) * 2);
			if (house->wear >= 1 && std::find(ruined.begin(), ruined.end(), house->id) == ruined.end()) ruined.push_back(house->id);
		}
		if (b > .2f)
			for (size_t p = t.piles.size(); p-- > 0;) if (const Pile q = t.piles[p]; (house ? q.building == house->id : q.building < 0 && tileOf(q.x, q.y) == k) && (t.defs->goods[size_t(q.good)].burns > 0 || t.defs->goods[size_t(q.good)].keeps > 0)) take(t, q.id, std::max(.05f, q.n * .1f * b));
		if (b < .05f)
		{
			b = 0;
			if (!house && f.fuel[k] < .1f)
			{
				f.strength[k] = std::min(1.f, f.strength[k] + .08f); t.sown[k].grown = 0;                        // ash
				for (Plant& p : t.land.plants) if (!p.gone && tileOf(p.x, p.y) == k && !stone(p)) p.gone = p.away = true, ++t.version;
			}
			continue;
		}
		const int x = i % N, y = i / N;
		float wind = w.wind, comes = w.from;
		callingWind(t, float(x) + .5f, float(y) + .5f, wind, comes);          // a wind that was called here is the stronger one
		const float r = comes * Tau / 360, u = -std::cos(r), v = -std::sin(r);
		const int far = wind > .8f ? 3 : 2;
		for (int dy = -far; dy <= far; ++dy)
			for (int dx = -far; dx <= far; ++dx)
			{
				const float d = std::hypot(float(dx), float(dy));
				if (d < .5f || d > float(far) || !Land::inside(x + dx, y + dy)) continue;
				const size_t j = Land::at(x + dx, y + dy);
				if (f.blaze[j] > 0 || f.fuel[j] < .1f || f.water[j] > .03f) continue;
				const float down = (float(dx) * u + float(dy) * v) / d;
				if (d > 1.1f && (down < .5f || wind < .3f)) continue;            // only the wind carries it further than next door
				const float chance = b * f.fuel[j] * (.06f + 1.2f * wind * std::max(0.f, down)) * (d > 1.1f ? .35f : 1.f) * (1 - .7f * w.rain);
				if (t.dice.unit() < chance) next.push_back({ int(j), i });
			}
	}
	for (const auto& [to, from] : next) if (f.blaze[size_t(to)] <= 0) catches(t, to, from, w);
	std::erase_if(f.burns, [&](int i) { return f.blaze[size_t(i)] <= 0; });
	for (int id : ruined) fallsIn(t, id, blazeWhy(t, middleOf(t, id).x, middleOf(t, id).y), "Burnt down to the stone foot.");
}
/** Burning high with nobody by it: now and then a spark lands where it should not. */
static void sparks(Town& t, const FireAt& f, const Weather& w)
{
	const Building* b = t.building(f.building);
	if (!b || f.state < FireAt::Burning || f.minder >= 0) return;
	const BuildingDef& d = t.def(*b);
	const float chance = (f.state == FireAt::Fierce ? .003f : .0008f) * (1 + 2 * w.wind * windOn(t, *b)) * (open(d) ? 1.5f : .4f + .8f * d.burns) * (1 - .3f * f.coal);
	if (t.dice.unit() >= chance) return;
	// Into its own house, or with the wind over the wall.
	const Foot o = footOf(t, *b);
	std::vector<int> may;
	const float r = w.from * Tau / 360;
	for (int y = o.y0 - 2; y < o.y1 + 2; ++y)
		for (int x = o.x0 - 2; x < o.x1 + 2; ++x)
			if (Land::inside(x, y)) if (const size_t i = Land::at(x, y); t.fields.fuel[i] > .12f && t.fields.damp[i] < .8f && (t.taken[i] == b->id || -std::cos(r) * (float(x) + .5f - f.x) - std::sin(r) * (float(y) + .5f - f.y) > 0)) may.push_back(int(i));
	if (may.empty()) return;
	const int tile = may[size_t(t.dice.below(int(may.size())))];
	const bool inside = t.taken[size_t(tile)] == b->id;
	const int why = inside || t.fields.damp[size_t(tile)] > .3f ? because(t, { .key = "left_alone", .building = b->id, .because = !byDay(t) ? whyUnminded(t) : whyHands(t) }) : because(t, { .key = "dry_grass", .building = b->id });
	const int c = because(t, { .key = "blaze", .building = b->id, .because = why });
	tell(t, Notice::Say, "Fire!", causeSays(t, *causeAt(t, c)), b->id);
	catches(t, tile, -1, w);
}
/** Roofs under snow: a hand deep is nothing, half a metre bends the beams. */
static void roofs(Town& t)
{
	std::vector<std::pair<int, int>> down;
	for (Building& b : t.buildings)
	{
		if (!b.done || open(t.def(b))) continue;
		const float snow = t.fields.snow[tileOf(middle(t, b).x, middle(t, b).y)];
		if (snow > .45f) b.wear = std::min(1.f, b.wear + (snow - .45f) * .04f);
		if (b.wear < 1) continue;
		int why = -1;
		if (snow > .3f) why = because(t, { .key = "snow_left", .building = b.id, .because = whyHands(t) });
		else why = because(t, { .key = "worn", .building = b.id, .because = whyHands(t) });
		down.push_back({ b.id, because(t, { .key = "roof_fell", .building = b.id, .because = why }) });
	}
	for (const auto& [id, why] : down) fallsIn(t, id, why, "The roof came down.");
}
/** Most of something around a place: all of it up to one tile, a third at two, nothing at five. */
static void ringOf(std::vector<float>& field, const Foot& f, float much, float reach, auto&& falls)
{
	const int r = int(std::ceil(reach));
	for (int y = std::max(0, f.y0 - r); y < std::min(N, f.y1 + r); ++y)
		for (int x = std::max(0, f.x0 - r); x < std::min(N, f.x1 + r); ++x)
		{
			const float d = std::hypot(float(std::max({ f.x0 - x, 0, x - f.x1 + 1 })), float(std::max({ f.y0 - y, 0, y - f.y1 + 1 })));
			float& v = field[Land::at(x, y)];
			v = std::max(v, much * falls(d));
		}
}
static void fireField(Town& t, const Weather& w)
{
	std::vector<float>& fire = t.fields.fire;
	for (size_t i = 0; i < fire.size(); ++i) fire[i] = std::max(.3f * t.land.lie.warm[i], std::min(1.2f, t.fields.blaze[i] * 1.2f));
	for (const FireAt& f : t.fires)
	{
		const Building* b = t.building(f.building);
		if (b && !open(t.def(*b))) continue;
		const size_t i = tileOf(f.x, f.y);
		const float much = Gives[f.state] * (1 - .3f * w.wind * (1 - t.fields.lee[i])) * (1 - .4f * w.rain);
		ringOf(fire, b ? footOf(t, *b) : Foot{ int(f.x), int(f.y), int(f.x) + 1, int(f.y) + 1 }, much, 5, [](float d) { return d <= 1 ? 1 : d <= 2 ? 1 - .67f * (d - 1) : std::max(0.f, .33f * (5 - d) / 3); });
	}
	for (const Building& b : t.buildings)
	{
		if (!b.done || !t.def(b).hearth || open(t.def(b))) continue;
		const FireAt* f = fireOf(t, b.id);
		const float loss = std::min(.75f, .15f * w.cold + .35f * w.wind * windOn(t, b) + .35f * b.wear), much = ((f ? Gives[f->state] : 0) + b.heat / 8) * (1 - loss);
		const Foot o = footOf(t, b);
		for (int y = o.y0; y < o.y1; ++y) for (int x = o.x0; x < o.x1; ++x) if (Land::inside(x, y)) fire[Land::at(x, y)] = std::max(fire[Land::at(x, y)], much);
	}
	callingWarms(t, fire);
}
/** What one can still work by when it is dark: open fires, windows, lantern posts, and a house that burns. */
static void lightField(Town& t)
{
	std::vector<float>& light = t.fields.light;
	std::fill(light.begin(), light.end(), 0.f);
	auto shine = [&](const Foot& f, float much, float reach) { ringOf(light, f, much, reach, [&](float d) { return std::max(0.f, 1 - d / (reach + .5f)); }); };
	static constexpr float Reach[5] = { 0, 1.5f, 4, 7, 9 };
	for (const FireAt& f : t.fires)
	{
		if (f.state == FireAt::Out) continue;
		const Building* b = t.building(f.building);
		if (b && !open(t.def(*b))) { if (f.state >= FireAt::Low) shine(footOf(t, *b), .55f, 3); }
		else shine(b ? footOf(t, *b) : Foot{ int(f.x), int(f.y), int(f.x) + 1, int(f.y) + 1 }, std::min(1.f, .3f + .25f * float(f.state)), Reach[f.state]);
	}
	for (const Building& b : t.buildings) if (b.done && t.def(b).id.ends_with("_direk")) shine(footOf(t, b), .8f, 5);
	for (int i = 0; i < All; ++i) if (t.fields.blaze[size_t(i)] > .2f) shine({ i % N, i / N, i % N + 1, i / N + 1 }, t.fields.blaze[size_t(i)], 4);
}
void elementsStart(Town& t)
{
	Fields& f = t.fields;
	const Lie& l = t.land.lie;
	f.burns.clear();
	for (std::vector<float>* v : { &f.fire, &f.light, &f.blaze, &f.fuel, &f.damp, &f.water, &f.snow, &f.foul, &f.depth, &f.strength, &f.smoke, &f.lee }) v->assign(size_t(All), 0);
	f.depth = l.depth; f.strength = l.strength;
	for (size_t i = 0; i < size_t(All); ++i)
	{
		f.damp[i] = t.land.wet(int(i) % N, int(i) / N) ? 1 : std::clamp(.75f - .2f * l.leak[i] + .05f * l.hollow[i], .3f, .9f);
	}
	// The coal they came with, in its pot: embers in the open.
	FireAt coal;
	coal.id = t.nextFire++; coal.state = FireAt::Embers; coal.fuel = .5f; coal.x = t.land.hearthX + 2.5f; coal.y = t.land.hearthY + 2.5f; coal.banked = true;
	t.fires.push_back(coal);
	const Weather w = t.weather();
	fuelField(t, 0, 0, N, N, true); leeField(t, w); fireField(t, w); lightField(t);
}
void elementsMinute(Town& t, int64_t minute)
{
	const Weather w = t.weather();
	switch (minute % 12)
	{
	case 0: leeField(t, w); break;
	case 1: snowField(t, w); break;
	case 2: dampField(t, w); break;
	case 3: fireField(t, w); break;
	case 4: waterField(t, w); break;
	case 5: case 11: blazeField(t, w); break;
	case 6: lightField(t); break;
	case 7: smokeField(t, w); break;
	case 8: foulField(t, w); break;
	case 9: fuelField(t); break;
	case 10: depthField(t, w); break;
	default: break;
	}
}
void elementsLook(Town& t, int x0, int y0, int x1, int y1)
{
	if (x0 > 0 || y0 > 0 || x1 < N - 1 || y1 < N - 1) fuelField(t, x0, y0, x1 + 1, y1 + 1, true);
	std::erase_if(t.fires, [&](const FireAt& f) { return f.building >= 0 && !t.building(f.building); });
}

/** All of them: also what follows from the rest is some minutes old, and a town that is loaded again goes on exactly as it would have. */
static std::array<std::pair<const char*, std::vector<float> Fields::*>, 12> kept() { return { { { "blaze", &Fields::blaze }, { "fuel", &Fields::fuel }, { "damp", &Fields::damp }, { "water", &Fields::water }, { "snow", &Fields::snow }, { "foul", &Fields::foul }, { "depth", &Fields::depth }, { "strength", &Fields::strength }, { "fire", &Fields::fire }, { "light", &Fields::light }, { "smoke", &Fields::smoke }, { "lee", &Fields::lee } } }; }
Json elementsWrite(const Town& t)
{
	Json fields = Json::object(), fires = Json::array(), feet = Json::array();
	for (const auto& [name, field] : kept()) fields.set(name, saved::pack(t.fields.*field));
	for (const FireAt& f : t.fires)
		fires.push(Json::object().set("id", f.id).set("building", f.building).set("state", int(f.state)).set("x", f.x).set("y", f.y).set("fuel", f.fuel).set("green", f.green).set("coal", f.coal).set("banked", f.banked).set("minder", f.minder).set("from", f.from).set("why", f.why).set("want", int(f.want)).set("asked", f.asked).set("ate", f.ate).set("blown", f.blown));
	for (const Building& b : t.buildings) if (b.heat != 0 || b.wear != 0) feet.push(Json::array().push(b.id).push(b.heat).push(b.wear));
	return Json::object().set("fields", fields).set("fires", fires).set("next", t.nextFire).set("feet", feet);
}
void elementsRead(Town& t, const Json& j)
{
	for (const auto& [name, field] : kept()) saved::unpack(j["fields"][name], t.fields.*field, 0, 10);
	t.fires.clear();
	for (const Json& q : j["fires"].list)
	{
		FireAt f;
		f.id = saved::id(q["id"]); f.building = q["building"].whole(-1); f.state = FireAt::State(std::clamp(q["state"].whole(), 0, 4)); f.x = std::clamp(q["x"].num(64), 0.f, MapSize - .01f); f.y = std::clamp(q["y"].num(64), 0.f, MapSize - .01f);
		f.fuel = std::clamp(q["fuel"].num(), 0.f, 1000.f); f.green = std::clamp(q["green"].num(), 0.f, 1.f); f.coal = std::clamp(q["coal"].num(), 0.f, 1.f); f.banked = q["banked"].yes(); f.minder = q["minder"].whole(-1); f.from = q["from"].whole(-1); f.why = q["why"].whole(-1);
		f.want = FireAt::State(std::clamp(q["want"].whole(), 0, 4)); f.asked = q["asked"].yes(); f.ate = std::clamp(q["ate"].num(), 0.f, 100000.f); f.blown = std::clamp(q["blown"].num(), 0.f, f.ate);
		if (f.building >= 0 && !t.building(f.building)) { ++t.lost; continue; }
		t.fires.push_back(f);
	}
	t.nextFire = std::max(1, j["next"].whole(1));
	saved::order(t.fires, t.nextFire);
	for (const Json& q : j["feet"].list) if (Building* b = t.building(q[size_t(0)].whole(-1))) b->heat = std::clamp(q[1].num(), 0.f, 100.f), b->wear = std::clamp(q[2].num(), 0.f, 1.f);
	t.fields.burns.clear();
	for (int i = 0; i < All; ++i) if (t.fields.blaze[size_t(i)] > 0) t.fields.burns.push_back(i);
}
}
