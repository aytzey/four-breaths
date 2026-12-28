#include "People.h"
#include "Calling.h"
#include "Story.h"
#include "Work.h"
#include <algorithm>
#include <cmath>

/** How people live: their day, their needs, who comes and who works where. */
namespace nefes
{
constexpr float Radian = 3.14159265f / 180;
struct Place { float x, y, face; };        // face: degrees, as Person::dir
static const char* const ElderIds[4] = { "orukan", "nuvali", "dumae", "pemso" };
static const char* const FolkWords[4] = { "Emberfolk", "Tidefolk", "Stonefolk", "Windfolk" };

static Spot hearth(const Town& t) { return { t.land.hearthX + 2.5f, t.land.hearthY + 2.5f }; }
static float between(Spot a, Spot b) { return std::hypot(a.x - b.x, a.y - b.y); }
static Spot spot(const Person& p) { return { p.x, p.y }; }
static float toward(Spot from, Spot to) { return std::atan2(to.y - from.y, to.x - from.x) / Radian; }
/** -0.5 to 0.5: so much earlier or later than others this one is all day. */
static float habit(const Person& p) { return float(p.id * 37 % 64) / 64 - .5f; }
static bool child(const Person& p) { return p.look == 2; }

// ---- places

/** The k-th step along the outside of a building, looking at it; the next free one if that is taken. */
static Place beside(const Town& t, const Building& b, int k)
{
	auto good = [&](Spot s) { return t.walk.open(int(std::floor(s.x)), int(std::floor(s.y))) && (!t.winter || !t.walk.shut(s)); };      // a nook between houses is no place to stand
	const int w = Town::width(t.def(b), b.turn), e = Town::depth(t.def(b), b.turn), n = 2 * (w + e);
	const Spot m = middle(t, b);
	Place best{ m.x, b.y + e + .5f, -90 };
	for (int i = 0; i < n; ++i)
	{
		const int q = (k + i) % n;
		const Spot s = q < w ? Spot{ b.x + q + .5f, b.y + e + .5f } : q < w + e ? Spot{ b.x - .5f, b.y + (q - w) + .5f } : q < 2 * w + e ? Spot{ b.x + (q - w - e) + .5f, b.y - .5f } : Spot{ float(b.x + w) + .5f, b.y + (q - 2 * w - e) + .5f };
		if (!i) best = { s.x, s.y, toward(s, m) };
		if (good(s)) return { s.x, s.y, toward(s, m) };
	}
	return best;
}
/** Before the door: models look south, a turn is a quarter to the right. If something stands there, as near to it as may be. */
static Place door(const Town& t, const Building& b)
{
	const float w = float(Town::width(t.def(b), b.turn)), e = float(Town::depth(t.def(b), b.turn));
	const Spot m = middle(t, b);
	static const int out[4][2] = { { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 0 } };
	const Spot s{ m.x + out[b.turn][0] * (w + 1) / 2, m.y + out[b.turn][1] * (e + 1) / 2 };
	if (t.walk.open(int(std::floor(s.x)), int(std::floor(s.y))) && (!t.winter || t.walk.room(s) > MapSize * 8)) return { s.x, s.y, toward(s, m) };
	Place best{ s.x, s.y, 0 };
	float near = 1e9f;
	int room = 0;                                                          // the side with the most ground before it: there the others are
	if (t.winter) for (int k = 0; k < int(2 * (w + e)); ++k) if (const Place p = beside(t, b, k); t.walk.open(int(std::floor(p.x)), int(std::floor(p.y)))) room = std::max(room, t.walk.room({ p.x, p.y }));
	for (int k = 0; k < int(2 * (w + e)); ++k)
		if (const Place p = beside(t, b, k); t.walk.open(int(std::floor(p.x)), int(std::floor(p.y))) && (!t.winter || t.walk.room({ p.x, p.y }) == room) && between({ p.x, p.y }, s) < near) near = between({ p.x, p.y }, s), best = p;
	return best;
}
Spot peopleDoor(const Town& t, const Building& b) { const Place p = door(t, b); return { p.x, p.y }; }
Spot peopleBeside(const Town& t, const Building& b, int k) { const Place p = beside(t, b, k); return { p.x, p.y }; }
/** The k-th place to stand around the hearth: first four on its stones, between the benches, then circles around it. */
static Place ring(const Town& t, int k)
{
	constexpr float Gaps[] = { 55, 147, 245, 332 };
	const Spot m = hearth(t);
	Place p{ m.x, m.y + 4, -90 };
	for (int tries = 0; tries < 60; ++tries, ++k)
	{
		if (k < 4) { const float a = Gaps[k]; p = { m.x + std::cos(a * Radian) * 2, m.y + std::sin(a * Radian) * 2, a + 180 }; break; }
		int in = k - 4, circle = 0;
		for (int n; in >= (n = int((4.1f + float(circle)) * 5.6f)); ++circle) in -= n;
		const float r = 4.1f + float(circle), n = std::floor(r * 5.6f), a = (float(in) + (circle & 1) * .5f) / n * 360 * Radian;
		p = { m.x + std::cos(a) * r, m.y + std::sin(a) * r, 0 };
		p.face = toward({ p.x, p.y }, m);
		if (t.walk.open(int(p.x), int(p.y))) break;
	}
	return p;
}
/** Whether somebody stands there already, or is on the way to it. */
static bool crowded(const Town& t, const Person& me, Spot s)
{
	return std::any_of(t.people.begin(), t.people.end(), [&](const Person& p) { return &p != &me && !p.inside && between(p.way.empty() ? spot(p) : p.way.back(), s) < .6f; });
}
constexpr int Seats = 8;
/** The four benches of the hearth have room for two each. Where they stand is measured on the model. */
static Place seat(const Town& t, int k)
{
	const Spot m = hearth(t);
	constexpr float Middles[] = { 288, 93, 202, 16 };
	const float a = Middles[k & 3] + (k & 4 ? 11.f : -11.f);
	return { m.x + std::cos(a * Radian) * 1.85f, m.y + std::sin(a * Radian) * 1.85f, a + 180 };
}
/** Somewhere beside a building, or on the first `places` around the hearth (no building), where nobody stands. */
static Place loose(Town& t, const Person& me, const Building* b, int places = 40)
{
	Place p{};
	for (int i = 0; i < 12; ++i) if (p = b ? beside(t, *b, t.dice.below(64)) : ring(t, t.dice.below(places)); !crowded(t, me, { p.x, p.y })) break;
	return p;
}
/** Where goods are laid down: the nearest barn, or the hearth. */
static const Building* depot(const Town& t, Spot from)
{
	const Building* best = nullptr;
	float near = 1e9f;
	for (const Building& b : t.buildings)
		if (b.done && (t.def(b).kind == "ambar" || t.def(b).id == "ocak")) if (const float d = between(middle(t, b), from); d < near) near = d, best = &b;
	return best;
}
/** Whoever is waiting for a good nearby, otherwise the store. */
static const Building* taker(const Town& t, const Building& from, int good)
{
	const Spot m = middle(t, from);
	const Building* best = depot(t, m);
	float near = best ? between(middle(t, *best), m) : 1e9f;
	for (const Building& b : t.buildings)
	{
		const std::vector<Recipe>& r = t.def(b).recipes;
		if (!b.done || &b == &from || b.recipe < 0 || b.recipe >= int(r.size()) || std::none_of(r[size_t(b.recipe)].in.begin(), r[size_t(b.recipe)].in.end(), [&](const Amount& a) { return a.good == good; })) continue;
		if (const float d = between(middle(t, b), m); d < near) near = d, best = &b;
	}
	return best;
}
/** One of the buildings within reach that `want` likes, by chance; the nearer the likelier. */
template <class F> static const Building* some(Town& t, Spot from, float reach, F want)
{
	const Building* best = nullptr;
	float least = 1e9f;
	for (const Building& b : t.buildings)
		if (b.done && want(b, t.def(b))) if (const float d = awayFrom(t, b, from.x, from.y); d < reach) if (const float s = d + t.dice.unit() * reach; s < least) least = s, best = &b;
	return best;
}

// ---- words

static const std::string& pick(Town& t, const Json& list) { return list[size_t(t.dice.below(int(list.size())))].str(); }
/** A thought from names.json, with {dost}, {is} and {esya} filled in. */
void peopleSay(Town& t, Person& p, const std::string& key, const std::string& thing)
{
	const Json& list = t.defs->file("names")["thoughts"][key];
	if (!list.size()) return;
	const Person* friend_ = t.person(p.friendId);
	const Building* job = t.building(p.job);
	const std::pair<const char*, std::string> words[] = { { "dost", friend_ ? friend_->name : "" }, { "is", job ? t.def(*job).name : "" }, { "esya", thing } };
	for (int tries = 0; tries < 4; ++tries)
	{
		std::string s = pick(t, list);
		bool whole = s != p.thought;
		for (const auto& [mark, word] : words)
			if (word.empty()) whole = whole && s.find("{" + std::string(mark)) == std::string::npos; else setIn(s, mark, word);
		if (whole) { p.thought = std::move(s); return; }
	}
}
static void think(Town& t, Person& p)
{
	static const char* const doing[10] = { "evde", "yolda", "isinde", "tasiyor", "geziyor", "oturuyor", "sohbette", "uyuyor", "senlikte", "cagiriyor" };
	static const char* const seasons[4] = { "ilkbahar", "yaz", "sonbahar", "kis" };
	if (p.doing == Doing::Uyuyor || p.doing == Doing::Senlikte || p.doing == Doing::Cagiriyor) { peopleSay(t, p, doing[size_t(p.doing)]); return; }
	const int worst = int(std::min_element(p.needs.begin(), p.needs.end()) - p.needs.begin());
	const float u = t.dice.unit();
	if (p.needs[size_t(worst)] < .4f && u < .4f && !child(p)) peopleSay(t, p, NeedIds[worst]);
	else if (child(p) && u < .7f) peopleSay(t, p, "cocuk");
	else if (!p.elder.empty() && u < .65f) peopleSay(t, p, p.elder);
	else if (p.joy > 82 && u < .55f) peopleSay(t, p, "mutlu");
	else if (u < .7f) peopleSay(t, p, p.errand == Person::Gather || p.errand == Person::Bring ? "toplayan" : doing[size_t(p.doing)]);
	else if (u < .85f) peopleSay(t, p, FolkIds[size_t(p.folk)]);
	else if (const Sky s = t.sky(); s == Sky::Sis || (s == Sky::Yagis && t.season() != 3)) peopleSay(t, p, s == Sky::Sis ? "sis" : "yagis");
	else peopleSay(t, p, seasons[t.season()]);
}

// ---- going somewhere

constexpr int Bench = -2;                  // Person::at: a seat by the fire, no building
static void arrive(Town& t, Person& p);
/** Sends somebody off. The route is found once, here; whoever is there already just starts. */
static void go(Town& t, Person& p, Person::Errand errand, Place to, int at, double hours)
{
	p.errand = errand; p.at = at; p.face = to.face; p.until = hours / 24;                // until arriving it is only how long to stay
	if (between(spot(p), { to.x, to.y }) < .2f) { p.way.clear(); p.step = 0; arrive(t, p); return; }
	const Spot aside{ float(p.id * 29 % 32) / 64 - .25f, float(p.id * 13 % 32) / 64 - .25f };
	p.way = t.walk.find(spot(p), { to.x, to.y }, aside);
	p.step = 0;
	p.inside = false;
	p.doing = p.carries >= 0 ? Doing::Tasiyor : errand == Person::Stroll || errand == Person::Play ? Doing::Geziyor : Doing::Yolda;
}
static void go(Town& t, Person& p, Person::Errand errand, const Building& b, bool in, double hours)
{
	go(t, p, errand, in ? door(t, b) : loose(t, p, &b), b.id, hours);
}
static void befriend(Town& t, Person& p, Person& q)
{
	if (p.friendId >= 0 && q.friendId >= 0) return;
	if (p.friendId < 0) p.friendId = q.id;
	if (q.friendId < 0) q.friendId = p.id;
	p.joy = std::min(100.f, p.joy + 5); q.joy = std::min(100.f, q.joy + 5);
	if (p.folk == q.folk) return;
	t.closer(int(p.folk), .3f); t.closer(int(q.folk), .3f);
	tell(t, Notice::Joy, tr("{0} and {1}", p.name, q.name), pick(t, t.defs->file("names")["friends"]), -1, p.id);
}
static void arrive(Town& t, Person& p)
{
	Building* b = t.building(p.at);
	const bool in = b && (p.errand == Person::Home || (p.errand == Person::Work && !t.def(*b).outside) || (p.errand == Person::Meal && (p.id + int(t.day)) % 2));
	p.until += t.day; p.speed = 0;
	switch (p.errand)
	{
	case Person::Home: p.doing = p.until - t.day > .12 ? Doing::Uyuyor : Doing::Evde; break;
	case Person::Work: case Person::Gather: p.doing = Doing::Isinde; break;
	case Person::Bring: if (const Building* o = t.building(p.at)) for (const Recipe& r : t.def(*o).recipes) if (!r.out.empty() && r.out[0].good == p.carries) gain(t, r.out); [[fallthrough]];
	case Person::Haul: p.carries = -1; p.until = t.day + .003; break;
	case Person::Stroll: p.doing = p.at == Bench || (b && (p.id + p.at) % 3) ? Doing::Oturuyor : Doing::Geziyor; break;
	case Person::Meal: p.doing = Doing::Oturuyor; break;
	case Person::Talk:
		p.doing = Doing::Sohbette;
		if (Person* q = t.person(p.with); q && q->with == p.id && q->errand == Person::Talk && q->way.empty()) { p.face = toward(spot(p), spot(*q)); q->face = p.face + 180; q->until = p.until; befriend(t, p, *q); }
		break;
	case Person::Play: p.doing = Doing::Geziyor; break;
	case Person::Feast: p.doing = p.at == Bench ? Doing::Oturuyor : Doing::Senlikte; break;
	case Person::Call: p.doing = Doing::Cagiriyor; callingArrive(t, p); break;
	case Person::Nothing: break;
	}
	p.inside = in;
	if (t.dice.unit() < .3f) think(t, p);
}

// ---- what to do now

/** Somebody without work at the moment looks for what the town has least of. */
static bool gather(Town& t, Person& p)
{
	const Building* o = depot(t, hearth(t));
	for (const Building& b : t.buildings) if (t.def(b).id == "ocak") o = &b;
	if (!o) return false;
	const std::vector<Recipe>& r = t.def(*o).recipes;
	int which = o->recipe > 0 && o->recipe < int(r.size()) ? o->recipe : -1;
	if (which < 0)
	{
		float least = .55f;                // nobody runs for what there is plenty of
		for (size_t i = 0; i < r.size(); ++i)
			if (!r[i].out.empty())
			{
				const int g = r[i].out[0].good;
				const float has = t.store[size_t(g)] / (t.room(g) * r[i].out[0].n / 4);
				if (const float s = has * t.dice.between(.6f, 1.4f); s < least) least = s, which = int(i);
			}
	}
	if (which < 0 || r[size_t(which)].out.empty() || t.store[size_t(r[size_t(which)].out[0].good)] >= t.room(r[size_t(which)].out[0].good)) return false;
	const int good = r[size_t(which)].out[0].good;
	const Good& g = t.defs->goods[size_t(good)];
	const Spot from = hearth(t);
	Place to{ from.x, from.y + 5, 0 };
	float near = 1e9f;
	const bool wood = g.family == "ahsap", stone = g.family == "tas";
	for (int i = 0; i < 70; ++i)
	{
		Spot s, look;
		if (wood || stone)
		{
			if (t.land.plants.empty()) break;
			const Plant& q = t.land.plants[size_t(t.dice.below(int(t.land.plants.size())))];
			if (q.gone || nefes::stone(q) != stone) continue;
			look = { q.x, q.y };
			const float d = std::max(.1f, between(look, from));
			s = { q.x + (from.x - q.x) / d * .8f, q.y + (from.y - q.y) / d * .8f };
		}
		else
		{
			const float a = t.dice.unit() * 360 * Radian, d = t.dice.between(7, 30);
			s = { from.x + std::cos(a) * d, from.y + std::sin(a) * d }; look = { s.x + std::cos(a), s.y + std::sin(a) };
			if (g.family == "su" && !(Land::inside(int(look.x), int(look.y)) && t.land.wet(int(look.x), int(look.y)))) continue;
		}
		const float d = between(s, from) + t.dice.unit() * 8;
		if (d < near && t.walk.open(int(s.x), int(s.y)) && !t.land.wet(int(s.x), int(s.y))) near = d, to = { s.x, s.y, toward(s, look) };
	}
	p.with = good;                         // what to come back with
	go(t, p, Person::Gather, to, -1, t.dice.between(.4f, .8f));
	return true;
}
/** Two who have time meet somewhere between them. */
static bool talk(Town& t, Person& p)
{
	auto free = [&](const Person* q) { return q && q != &p && child(*q) == child(p) && q->carries < 0 && (q->errand == Person::Stroll || q->errand == Person::Nothing || (q->errand == Person::Home && q->doing == Doing::Evde) || (q->errand == Person::Play && child(p))); };
	Person* q = t.person(p.friendId);
	if (!free(q) || t.dice.unit() < .3f)
	{
		q = nullptr;
		float near = 25;
		for (int i = 0; i < 10; ++i)
			if (Person* o = &t.people[size_t(t.dice.below(int(t.people.size())))]; free(o) && between(spot(*o), spot(p)) < near) near = between(spot(*o), spot(p)), q = o;
	}
	if (!q) return false;
	const Building* b = some(t, spot(*q), 14, [](const Building&, const BuildingDef& d) { return d.kind == "sus" || d.kind == "hizmet" || d.kind == "anit"; });
	const Place one = loose(t, p, b);
	Place two = one;
	for (int k = 0; k < 64 && (between({ one.x, one.y }, { two.x, two.y }) < .6f || between({ one.x, one.y }, { two.x, two.y }) > 1.5f); ++k) two = b ? beside(t, *b, k) : ring(t, k);
	const double hours = t.dice.between(.6f, 1.2f);
	p.with = q->id; q->with = p.id;
	go(t, p, Person::Talk, { one.x, one.y, toward({ one.x, one.y }, { two.x, two.y }) }, b ? b->id : -1, hours);
	go(t, *q, Person::Talk, { two.x, two.y, toward({ two.x, two.y }, { one.x, one.y }) }, b ? b->id : -1, hours);
	return true;
}
static void stroll(Town& t, Person& p)
{
	const Building* b = some(t, spot(p), 22, [](const Building&, const BuildingDef& d) { return d.kind == "sus" || d.kind == "anit" || d.kind == "liman" || d.kind == "hizmet"; });
	if (b && t.dice.unit() < .75f && t.def(*b).id != "ocak") go(t, p, Person::Stroll, *b, false, t.dice.between(.3f, .9f));
	else go(t, p, Person::Stroll, loose(t, p, nullptr), -1, t.dice.between(.3f, .9f));
}
/** Sits down by the fire, if there is room on a bench. */
static bool rest(Town& t, Person& p, Person::Errand errand, double hours)
{
	if (between(spot(p), hearth(t)) > 45) return false;
	for (int i = 0, k = t.dice.below(Seats); i < Seats; ++i)
		if (const Place s = seat(t, (k + i) % Seats); !crowded(t, p, { s.x, s.y })) { go(t, p, errand, s, Bench, hours); return true; }
	return false;
}
static void home(Town& t, Person& p, double hours)
{
	const Building* b = t.building(p.home);
	if (!b || !b->done) { const Place s = ring(t, p.id * 7 % 22); go(t, p, Person::Stroll, s, -1, hours); if (p.way.empty()) p.doing = Doing::Oturuyor; return; }
	if (p.errand == Person::Home && p.inside && p.at == b->id) { p.until = t.day + hours / 24; p.doing = hours > 3 ? Doing::Uyuyor : Doing::Evde; return; }
	go(t, p, Person::Home, *b, true, hours);
}
static void decide(Town& t, Person& p)
{
	const float h = t.hour(), late = habit(p);
	const float wake = (child(p) ? 7.2f : 6.4f) + late, bed = (child(p) ? 20.f : 21.6f) + late;
	if (p.with >= 0 && p.errand == Person::Gather)
	{
		// The basket is full.
		p.carries = p.with; p.with = -1;
		for (const Building& b : t.buildings)
			if (t.def(b).id == "ocak") { const Building* d = depot(t, spot(p)); const Place to = loose(t, p, d); go(t, p, Person::Bring, to, b.id, 0); return; }
	}
	p.with = -1; p.carries = -1;
	if (!t.festival.empty() && h > 9 + late && h < 23.7f + late * .5f)
	{
		if (p.errand == Person::Feast && t.dice.unit() < .7f) { p.until = t.day + t.dice.between(.5f, 1.5f) / 24; return; }
		if (t.dice.unit() < .15f && rest(t, p, Person::Feast, t.dice.between(.5f, 1.5f))) return;
		const Place to = loose(t, p, nullptr, int(t.people.size()) + 20);
		go(t, p, Person::Feast, to, -1, t.dice.between(.5f, 1.5f));
		return;
	}
	double hours;
	if (Spot to, see; callingSee(t, p, to, see, hours)) { go(t, p, Person::Stroll, { to.x, to.y, toward(to, see) }, -1, hours); return; }
	if (h >= bed || h < wake) { home(t, p, (h >= bed ? 24 - h : -h) + wake); return; }
	const bool rain = t.sky() == Sky::Yagis;
	if (h >= 12.2f + late && h < 13 + late && p.errand != Person::Meal)
	{
		const Building* b = some(t, spot(p), 20, [](const Building& s, const BuildingDef& d) { return (d.serves == "sofra" || d.serves == "icecek") && (!d.jobs || !s.people.empty()); });
		const Building* own = t.building(p.home), *job = t.building(p.job);
		const float rest = std::max(.5f, 13 + late - h);
		if (b) go(t, p, Person::Meal, *b, rain, rest);
		else if (own && between(middle(t, *own), spot(p)) < 12) home(t, p, rest);
		else if (job && !rain) go(t, p, Person::Meal, *job, false, rest);          // out of the basket, before the workshop
		else home(t, p, rest);
		return;
	}
	if (child(p))
	{
		const Building* b = t.building(p.home);
		if (h < 8.2f + late) { home(t, p, 8.2f + late - h); return; }
		if (rain && t.dice.unit() < .6f) { home(t, p, 1); return; }
		if (const Building* school = h < 12 && t.dice.unit() < .3f ? some(t, spot(p), 24, [](const Building&, const BuildingDef& d) { return d.serves == "ustalik"; }) : nullptr) { go(t, p, Person::Meal, *school, true, 1.5); return; }
		if (t.dice.unit() < .15f && talk(t, p)) return;
		// Children run after each other, or around whatever is near.
		Spot c = b ? middle(t, *b) : hearth(t);
		for (int i = 0; i < 6; ++i) if (const Person& q = t.people[size_t(t.dice.below(int(t.people.size())))]; &q != &p && child(q) && !q.inside && between(spot(q), spot(p)) < 16) c = q.way.empty() ? spot(q) : q.way.back();
		for (int i = 0; i < 12; ++i)
		{
			const Spot s{ c.x + t.dice.between(-4, 4), c.y + t.dice.between(-4, 4) };
			if (!t.walk.open(int(s.x), int(s.y))) continue;
			go(t, p, Person::Play, { s.x, s.y, t.dice.unit() * 360 }, -1, t.dice.between(.03f, .35f));
			return;
		}
		stroll(t, p);
		return;
	}
	if (h < 7.4f + late) { home(t, p, 7.4f + late - h); return; }
	if (h < 17.3f + late)
	{
		const Building* b = t.building(p.job);
		// Where there is nothing to do, hands are free for something else.
		if (b && b->done && (t.def(*b).recipes.empty() || b->busy || !working(t)))
		{
			const bool pause = t.dice.unit() < .12f && !rain;
			if (pause) go(t, p, Person::Stroll, *b, false, .3);
			else go(t, p, Person::Work, *b, !t.def(*b).outside, std::min(h < 12 ? 12.2f + late - h : 9, t.def(*b).outside ? t.dice.between(.4f, 1) : t.dice.between(1.5f, 4)));
			return;
		}
		if (gather(t, p)) return;
		if (t.dice.unit() < .4f && talk(t, p)) return;
		stroll(t, p);
		return;
	}
	if (!rain && h < bed - .5f && t.dice.unit() < .35f && rest(t, p, Person::Stroll, std::min(bed - h, t.dice.between(.8f, 2)))) return;
	const float u = t.dice.unit();
	if (h > 20.1f + late || (rain && u < .5f)) { home(t, p, std::min(bed - h, t.dice.between(1, 3))); return; }
	if (u < .4f && talk(t, p)) return;
	if (u < .65f) if (const Building* b = some(t, spot(p), 24, [](const Building&, const BuildingDef& d) { return !d.serves.empty() && d.id != "ocak"; })) { go(t, p, Person::Meal, *b, rain, t.dice.between(.5f, 1.3f)); return; }
	stroll(t, p);
}

// ---- every step

void peopleTurn(Person& p, float to, float s)
{
	const float d = std::remainder(to - p.dir, 360.f);
	p.dir = std::remainder(p.dir + std::clamp(d, -420 * s, 420 * s), 360.f);
}
static void walk(Town& t, Person& p, float s)
{
	const bool path = t.path[Land::at(std::clamp(int(p.x), 0, MapSize - 1), std::clamp(int(p.y), 0, MapSize - 1))];
	p.speed = (p.errand == Person::Play ? 1.5f : child(p) ? 1.1f : p.stage == Stage::Old || p.look == 3 ? .75f : .95f) * (path ? 1.25f : 1) * (p.carries >= 0 ? .85f : 1) * (p.errand == Person::Stroll ? .75f : 1);
	if (peopleAlong(p, s)) arrive(t, p);
}
bool peopleAlong(Person& p, float s)
{
	float left = p.speed * s, to = p.dir;
	while (left > 0 && p.step < p.way.size())
	{
		const Spot w = p.way[p.step];
		const float d = between(spot(p), w);
		if (d > .001f) to = toward(spot(p), w);
		if (d <= left) p.x = w.x, p.y = w.y, left -= d, ++p.step;
		else p.x += (w.x - p.x) / d * left, p.y += (w.y - p.y) / d * left, left = 0;
	}
	peopleTurn(p, to, s);
	if (p.step < p.way.size()) return false;
	p.way.clear(); p.step = 0;
	return true;
}
void peopleMove(Town& t, double days)
{
	const float s = float(days * 360);
	t.walk.left = 1500;                    // looking for ways takes time: when this is used up, the others stand a moment longer
	for (Person& p : t.people)
	{
		if (!p.way.empty()) { walk(t, p, s); continue; }
		if (!p.inside && p.errand != Person::Nothing) peopleTurn(p, p.face, s);
		// More than half a day to wait: the clock was moved.
		if ((t.day >= p.until || p.until - t.day > .5) && t.walk.left > 0) decide(t, p);
	}
}
void peopleCarry(Town& t, const Building& b, int good)
{
	if (good < 0 || t.dice.unit() < .4f) return;
	for (int id : b.people)
		if (Person* p = t.person(id); p && p->errand == Person::Work && p->way.empty())
		{
			const Building* d = taker(t, b, good);
			if (!d) return;
			p->carries = good;
			go(t, *p, Person::Haul, *d, false, 0);
			return;
		}
}
void peopleAside(Town& t, int x0, int y0, int x1, int y1, int building)
{
	if (t.winter) { workAside(t, x0, y0, x1, y1, building); return; }
	auto within = [&](Spot s) { return s.x > x0 - .1f && s.y > y0 - .1f && s.x < x1 + .1f && s.y < y1 + .1f; };
	for (Person& p : t.people)
	{
		if (building >= 0 && p.at == building) { p.errand = p.errand == Person::Bring || p.errand == Person::Gather ? p.errand : Person::Nothing; if (p.errand == Person::Nothing) { p.inside = false; p.way.clear(); p.step = 0; p.until = t.day; continue; } }
		if (p.way.empty()) { if (!p.inside && within(spot(p))) p.until = std::min(p.until, t.day); continue; }
		if (std::none_of(p.way.begin() + long(p.step), p.way.end(), within)) continue;
		if (const Spot end = p.way.back(); within(end)) { p.way.clear(); p.step = 0; p.until = t.day; if (p.errand != Person::Gather) p.errand = Person::Nothing; }
		else p.way = t.walk.find(spot(p), end), p.step = 0;
	}
}

// ---- needs

/** What people take from the store for a need: they like what is good, what their folk makes, and what they did not have the last times. */
static void use(Town& t, Person& p, int n, const Json& need)
{
	std::array<int, 3>& had = p.had[size_t(n)];
	float best = 0, worth = 0, amount = 0;
	int what = 0;
	Item* item = nullptr;
	auto fresh = [&](int k) { return had[0] == k ? 0.f : had[1] == k ? .1f : had[2] == k ? .2f : .3f; };
	for (const auto& [id, j] : need["goods"].fields)
	{
		const int g = t.defs->good(id);
		if (g < 0 || t.store[size_t(g)] < j[1].num() + storyAsks(t, g)) continue;                      // what a wish asks for is left alone
		const float w = j[size_t(0)].num() + (t.defs->goods[size_t(g)].folk == p.folk ? .1f : 0);
		if (const float s = w + fresh(g + 1) + t.dice.unit() * .15f; s > best) best = s, worth = w, amount = j[1].num(), what = g + 1;
	}
	for (Item& i : t.items)
	{
		if (i.stock < .1f || i.blueprint < 0) continue;
		const Blueprint& b = t.craft->blueprints[size_t(i.blueprint)];
		if (b.serves != NeedIds[n]) continue;
		const float w = .45f + i.quality * .006f + (p.folk == Folk::Ortak ? 0 : i.love[size_t(p.folk)] * .15f);
		if (const float s = w + fresh(-i.id) + t.dice.unit() * .15f; s > best) best = s, worth = w, amount = b.eaten ? .3f : .1f, what = -i.id, item = &i;
	}
	float& treat = p.treat[size_t(n)];
	if (!what) { treat *= .6f; return; }
	if (what < 0) item->stock = std::max(0.f, item->stock - amount); else t.store[size_t(what - 1)] = std::max(0.f, t.store[size_t(what - 1)] - amount);
	if (std::find(had.begin(), had.end(), what) == had.end()) had = { what, had[0], had[1] };
	else if (had[0] != what) { if (had[1] == what) std::swap(had[0], had[1]); else had = { what, had[0], had[1] }; }
	const int kinds = int(std::count_if(had.begin(), had.end(), [](int k) { return k != 0; }));
	treat = treat * .4f + .6f * (worth * .6f + .13f * float(kinds));
}
/** Once an hour everybody looks at how life is. */
static void live(Town& t, Person& p)
{
	const int hour = int(t.hour());
	const Json& needs = t.defs->file("needs");
	for (int n = 1; n < 6; ++n)
		for (const Json& h : needs[NeedIds[n]]["hours"].list) if (h.whole() == hour) use(t, p, n, needs[NeedIds[n]]);
	const Building* home = t.building(p.home), *job = t.building(p.job);
	const Spot here = home ? middle(t, *home) : hearth(t), there = job ? middle(t, *job) : here;
	std::array<float, 6> served{};
	float green = 0;
	for (const Building& b : t.buildings)
	{
		const BuildingDef& d = t.def(b);
		if (!b.done || (d.serves.empty() && d.joy <= 0 && b.show < 0)) continue;
		const float away = awayFrom(t, b, here.x, here.y);
		if (const int n = needOf(d.serves); n >= 0)
		{
			const bool far = n == int(Need::Huzur) && (b.unity == Union::Yanki || b.unity == Union::Four);
			if (std::min(away, awayFrom(t, b, there.x, there.y)) < d.reach * (far ? 1.6f : 1)) served[size_t(n)] = std::max(served[size_t(n)], std::min(b.power, 1.2f));
		}
		if (d.kind == "sus" || d.kind == "anit") green += d.joy * .07f * std::max(0.f, 1 - away / 9) * callingBoost(t, b);
		if (const Item* i = t.item(b.show); i && away < 12) green += (.1f + i->quality * .002f + (p.folk == Folk::Ortak ? 0 : i->love[size_t(p.folk)] * .06f)) * (1 - away / 12);
	}
	const Union u = home ? home->unity : Union::None;
	auto in = [&](Union w) { return u == w || u == Union::Four; };
	std::array<float, 6> to{};
	const bool own = home && t.land.region[Land::at(int(here.x), int(here.y))] == p.folk;
	to[0] = !home ? (p.elder.empty() ? .1f : .3f) : (t.def(*home).homes > 6 ? .9f : t.def(*home).homes > 3 ? .8f : .65f) + (own ? .1f : 0);
	to[1] = .1f + p.treat[1] * .7f + served[1] * .3f;
	to[2] = .1f + p.treat[2] * .7f + served[2] * .3f;
	to[3] = (t.season() == 3 ? .1f : t.season() == 1 ? .35f : .2f) + p.treat[3] * .4f + served[3] * .35f + (in(Union::Buhar) ? .3f : 0) + (home && callingKindled(t, *home) ? .2f : 0) + (home ? std::min(home->at[0], 4.f) * .06f : 0);
	to[4] = .1f + std::min(green, .45f) + p.treat[4] * .3f + served[4] * .3f + (in(Union::Sis) || in(Union::Buhar) ? .2f : 0);
	to[5] = (child(p) || !p.elder.empty() ? .4f : job ? .4f + (t.def(*job).folk == p.folk ? .2f : 0) + (job->tool >= 0 ? .15f : 0) : .2f) + p.treat[5] * .3f + served[5] * .3f + ((job && (job->unity == Union::Kivilcim || job->unity == Union::Four)) || in(Union::Kivilcim) ? .2f : 0);
	static const float weight[6] = { .24f, .22f, .13f, .13f, .16f, .12f };
	float all = 0;
	for (size_t n = 0; n < 6; ++n) { p.needs[n] += (std::clamp(to[n], 0.f, 1.f) - p.needs[n]) * .3f; all += p.needs[n] * weight[n]; }
	const float target = 30 + 72 * all + (p.friendId >= 0 ? 4 : 0) + (t.festival.empty() ? 0 : 8);
	p.joy = std::clamp(p.joy + (target - p.joy) * .06f, 0.f, 100.f);
	think(t, p);
}

// ---- who lives and works where

static void settle(Town& t)
{
	for (Person& p : t.people)
	{
		if (p.home >= 0) continue;
		Building* best = nullptr;
		float near = 1e9f;
		for (Building& b : t.buildings)
			if (const BuildingDef& d = t.def(b); b.done && d.kind == "ev" && d.folk == p.folk && int(b.people.size()) < d.homes && between(middle(t, b), spot(p)) < near) near = between(middle(t, b), spot(p)), best = &b;
		if (best) p.home = best->id, best->people.push_back(p.id);
	}
}
static void hire(Town& t)
{
	static const char* const trades[4] = { "kor_camci", "akar_tekne", "kaya_asevi", "esin_ucurtma" };
	int grown = 0, idle = 0;
	for (const Person& p : t.people) if (!child(p)) ++grown, idle += p.job < 0;
	const int keep = std::max(2, grown / 6);                               // somebody always has a hand free for wood and stone
	for (int round = 0; round < 2; ++round)
		for (Building& b : t.buildings)
		{
			const BuildingDef& d = t.def(b);
			if (!d.jobs || !b.done) continue;
			if (!d.recipes.empty() && b.recipe < 0 && b.pattern < 0)
			{
				for (int id : b.people) if (Person* p = t.person(id)) p->job = -1, p->until = std::min(p->until, t.day);
				b.people.clear();
				continue;
			}
			// First one for everybody, then the second.
			while (int(b.people.size()) < (round ? d.jobs : 1) && idle > keep)
			{
				Person* best = nullptr;
				float most = -1e9f;
				for (Person& p : t.people)
				{
					if (child(p) || p.job >= 0) continue;
					float s = -between(middle(t, b), p.home >= 0 ? middle(t, *t.building(p.home)) : spot(p));
					if (p.folk == d.folk) s += 60;
					if (!p.elder.empty()) s += d.id == trades[size_t(p.folk)] ? 200 : -30;
					if (s > most) most = s, best = &p;
				}
				if (!best) break;
				best->job = b.id; b.people.push_back(best->id); --idle;
			}
		}
}
Spot peopleRound(const Town& t, const Person& me, const Building& b)
{
	const float w = float(Town::width(t.def(b), b.turn)), e = float(Town::depth(t.def(b), b.turn)), x = float(b.x), y = float(b.y), all = 2 * (w + e);
	const int n = int(all / .62f);                                             // shoulder to shoulder
	Spot best = peopleDoor(t, b);
	float near = 1e9f;
	for (int i = 0; i < n; ++i)
	{
		const float q = (float(i) + .5f) * all / float(n);
		const Spot s = q < w ? Spot{ x + q, y + e + .5f } : q < w + e ? Spot{ x - .5f, y + q - w } : q < 2 * w + e ? Spot{ x + q - w - e, y - .5f } : Spot{ x + w + .5f, y + q - 2 * w - e };
		if (!t.walk.open(int(std::floor(s.x)), int(std::floor(s.y)))) continue;
		if (const float d = between(spot(me), s) + (crowded(t, me, s) ? 100.f : 0.f); d < near) near = d, best = s;
	}
	return best;
}
Spot peopleRoom(Town& t, const Person& me, Spot m, float from, float to)
{
	Spot best = spot(me);
	for (int i = 0; i < 24; ++i)
	{
		const float a = t.dice.unit() * 360 * Radian, r = t.dice.between(from, to) * (1 + float(i) * .03f);
		const Spot s{ m.x + std::cos(a) * r, m.y + std::sin(a) * r };
		if (!t.walk.open(int(std::floor(s.x)), int(std::floor(s.y)))) continue;
		best = s;
		if (!crowded(t, me, s)) break;
	}
	return best;
}
void peopleCall(Town& t, Person& p, Spot to, Spot see, int at, int calling, double hours)
{
	p.with = calling; p.carries = -1;
	go(t, p, Person::Call, { to.x, to.y, toward(to, see) }, at, hours);
}
void peopleStir(Town& t, Spot m, float reach)
{
	for (Person& p : t.people)
		if (p.carries < 0 && p.errand != Person::Gather && p.errand != Person::Call && p.errand != Person::Feast && between(spot(p), m) < reach) p.way.clear(), p.step = 0, p.until = std::min(p.until, t.day);
}
void peopleMinute(Town& t, int64_t m)
{
	if (m % 15 == 0) settle(t), hire(t);
	for (size_t i = 0; i < t.people.size(); ++i) if (t.people[i].id % 60 == m % 60) live(t, t.people[i]);
}
/** Where strangers step into the valley. */
static Place gate(const Town& t)
{
	for (const Building& b : t.buildings) if (b.done && t.def(b).kind == "liman") return door(t, b);
	return ring(t, 28);
}
static Person& join(Town& t, Folk f, int look, Place at)
{
	const Json& names = t.defs->file("names");
	std::vector<std::string> left;
	for (const Json& n : names["names"][FolkIds[size_t(f)]].list) if (std::none_of(t.people.begin(), t.people.end(), [&](const Person& p) { return p.name == n.str(); })) left.push_back(n.str());
	Person p;
	p.id = t.nextId++; p.folk = f; p.look = look;
	p.name = !left.empty() ? left[size_t(t.dice.below(int(left.size())))] : tr("{0} the Second", pick(t, names["names"][FolkIds[size_t(f)]]));
	p.nature = pick(t, names["natures"][FolkIds[size_t(f)]]);
	p.x = at.x + t.dice.between(-.4f, .4f); p.y = at.y + t.dice.between(-.4f, .4f); p.dir = at.face + 180; p.joy = 60; p.doing = Doing::Geziyor;
	p.until = t.day + t.dice.between(.02f, .1f) / 24;
	p.caller = callingBorn(t, p);
	t.people.push_back(std::move(p));
	return t.people.back();
}
/** In the morning, where there is room and life is pleasant, one to three families come. */
void peopleMorning(Town& t)
{
	settle(t);
	const float joy = t.calm();
	const int families = t.people.size() < 14 ? 3 : joy < 48 ? 1 : joy < 62 ? 2 : 3;
	const Json& words = t.defs->file("names")["joined"];
	const int line = t.dice.below(64);
	for (int k = 0; k < families; ++k)
	{
		std::array<int, 4> free{};
		int all = 0;
		for (size_t f = 0; f < 4; ++f) all += free[f] = t.homesFree(Folk(f));
		if (!all) return;
		int f = 0;
		for (int u = t.dice.below(all); u >= free[size_t(f)]; ++f) u -= free[size_t(f)];
		const int size = std::min(free[size_t(f)], t.dice.unit() < .5f ? 1 : t.dice.unit() < .55f ? 2 : 3);
		std::string names;
		int first = -1;
		for (int i = 0; i < size; ++i)
		{
			const bool small = i == 2 || (i == 1 && t.dice.unit() < .3f);
			const Person& p = join(t, Folk(f), small ? 2 : t.dice.unit() < .08f ? 3 : i & 1 ? 1 - t.people.back().look % 2 : t.dice.below(2), gate(t));
			names = !i ? p.name : i + 1 == size ? tr("{0} and {1}", names, p.name) : names + ", " + p.name;
			if (!i) first = p.id;
			storyEvent(t, "joined", p.id);
		}
		const bool young = size > 1 && child(t.people.back()) && t.dice.unit() < .5f;
		const Json& said = words[young ? "cocuk" : FolkIds[f]];
		tell(t, Notice::Joined, tr(size > 1 ? "{0} of the {1} arrive" : "{0} of the {1} arrives", names, FolkWords[f]), said[size_t(line + k) % std::max<size_t>(1, said.size())].str(), -1, first);
		settle(t);
	}
}
void peopleStart(Town& t)
{
	static const char* const names[4] = { "Orukan", "Nuvali", "Dumae", "Pemso" }, *const natures[4] = { "fussy", "calm", "generous", "absent-minded" };
	for (int i = 0; i < 4; ++i)
	{
		Person p;
		p.id = t.nextId++; p.name = names[i]; p.nature = natures[i]; p.elder = ElderIds[i]; p.folk = Folk(i); p.look = 3; p.joy = 52; p.doing = Doing::Oturuyor;
		const Place s = seat(t, i);
		p.x = s.x; p.y = s.y; p.dir = p.face = s.face; p.until = t.day + (i + 1) * .006;
		peopleSay(t, p, p.elder);
		t.people.push_back(std::move(p));
	}
}
}
