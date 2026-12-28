#include "Customs.h"
#include "Because.h"
#include "Elements.h"
#include "Goods.h"
#include "Lives.h"
#include "People.h"
#include "Save.h"
#include <algorithm>
#include <cmath>

/** What people do together (data/rites.json): the Tally, Ember Night, the rows at sunrise, a quarrel and its end, the farewell to the dead. A rite has a place and an hour; whoever has arrived when it ends was there. */
namespace nefes
{
static const Json& entry(const Town& t, const std::string& key)
{
	static const Json Nothing;
	for (const Json& j : t.defs->file("rites")["rites"].list) if (j["id"].str() == key) return j;
	return Nothing;
}
/** The rite this people has for an occasion: "quarrel", "day:13", "feast:". */
static const Json& riteOn(const Town& t, const std::string& occasion)
{
	static const Json Nothing;
	for (const Json& j : t.defs->file("rites")["rites"].list) if (const std::string& on = j["on"].str(); j["folk"].str() == FolkIds[size_t(t.folk)] && (on == occasion || (occasion.back() == ':' && on.rfind(occasion, 0) == 0))) return j;
	return Nothing;
}
/** One of these lines with the names in it. */
static std::string words(Town& t, const Json& lines, const std::string& who, const std::string& other)
{
	if (lines.list.empty()) return "";
	std::string s = lines[size_t(t.dice.below(int(lines.size())))].str();
	setIn(s, "ad", who); setIn(s, "dost", other);
	return s;
}
static bool bell(const Town& t) { return t.ringing.what != Do::None && t.day < t.ringing.until; }
static std::string nameOf(const Town& t, int id) { const Person* p = t.person(id); return p ? p->name : tr("Somebody"); }

/** Where everybody stands: in a ring, those of one house side by side, the later ones in a second row; at sunrise in rows, all looking the same way. */
static Spot place(const Town& t, const Rite& r, const Person& p)
{
	int i = 0;
	for (const Household& h : t.households) { if (h.id == p.kin.household) { i += int(std::find(h.members.begin(), h.members.end(), p.id) - h.members.begin()); break; } i += int(h.members.size()); }
	if (r.key == "sunrise") return { r.x + float(i % 8) * 1.1f - 3.85f, r.y + float(i / 8) * 1.2f - 1.2f };
	if (r.person >= 0) { const float side = p.id == r.person ? -.5f : p.id == r.other ? .5f : 0; return { r.x + side, r.y + (side == 0 ? 1.f : 0) }; }
	const int row = i / 30;
	const float a = float(i % 30) / 30 * 6.2832f + .1f * float(row), far = 3.6f + float(row);
	return { r.x + std::cos(a) * far, r.y + std::sin(a) * far };
}
/** Open ground for so many people as near to `at` as there is, for the rows at sunrise the highest around. */
static Spot ground(const Town& t, Spot at, bool high)
{
	Spot best = at;
	float most = -1e9f;
	for (int y = int(at.y) - 14; y <= int(at.y) + 14; ++y)
		for (int x = int(at.x) - 14; x <= int(at.x) + 14; ++x)
		{
			if (!Land::inside(x - 4, y - 4) || !Land::inside(x + 4, y + 4)) continue;
			int open = 0;
			for (int b = -4; b <= 4; b += 2) for (int a = -4; a <= 4; a += 2) open += t.walk.open(x + a, y + b);
			const float good = float(open) * .8f - std::hypot(float(x) - at.x, float(y) - at.y) * .3f + (high ? t.land.height[Land::at(x, y)] : 0);
			if (good > most) most = good, best = { float(x) + .5f, float(y) + .5f };
		}
	return best;
}
/** Three who cannot stand each other: the one most on the ash side, the one most on the flame side, and the oldest of the others. */
static bool counts(const Town& t, const Person& p)
{
	const Person *ash = nullptr, *flame = nullptr, *old = nullptr;
	for (const Person& q : t.people) if (q.stage == Stage::Grown || q.stage == Stage::Old) { if (!ash || q.leaning < ash->leaning) ash = &q; if (!flame || q.leaning > flame->leaning) flame = &q; }
	for (const Person& q : t.people) if (&q != ash && &q != flame && (!old || q.born < old->born)) old = &q;
	return &p == ash || &p == flame || &p == old;
}
/** Somebody to read out the rules: the oldest one who is no part of it. */
static const Person* witness(const Town& t, const Rite& r)
{
	const Person* old = nullptr;
	for (const Person& q : t.people) if (q.id != r.person && q.id != r.other && (!old || q.born < old->born)) old = &q;
	return old;
}
static bool comes(const Town& t, const Rite& r, const Person& p)
{
	if (p.stage == Stage::New || p.body.strength < (r.key == "sunrise" ? .4f : .15f)) return false;      // hungry ones come, too; who can't stand is missed by nobody
	if (r.person < 0) return true;
	return p.id == r.person || p.id == r.other || witness(t, r) == &p;
}
Task customsTask(const Town& t, const Person& p)
{
	if (bell(t)) return {};
	for (const Rite& r : t.rites)
	{
		const double left = (r.until - t.day) * 24;
		const double way = std::min(4., .1 + std::hypot(p.x - r.x, p.y - r.y) / 6.);     // hours: they set out in time, and nobody stands in the cold for longer than it takes
		if ((r.from - t.day) * 24 > way || left < .02 || !comes(t, r, p)) continue;
		if (r.key == "kor_karar" && left > 1 + way && !counts(t, p)) continue;       // the others come when it is time to put the hand over the coals
		Task k;
		k.what = r.key == "sunrise" ? Do::Practice : r.key == "kor_karar" ? Do::Talk : r.person >= 0 ? p.id == r.person || p.id == r.other ? Do::Play : Do::Talk : Do::WarmUp;
		const Spot at = place(t, r, p);
		k.x = std::clamp(at.x, .5f, MapSize - .5f); k.y = std::clamp(at.y, .5f, MapSize - .5f);
		k.hours = float(left) + .1f;                                           // a little longer, so that they still stand there when it is looked who came
		k.urgency = 2;
		return k;
	}
	return {};
}
/** The part of those who could come that has come. */
static float present(const Town& t, const Rite& r)
{
	float n = 0, here = 0;
	const bool rows = r.key == "sunrise";                                      // there one takes part, elsewhere it is enough to be near and awake
	for (const Person& p : t.people)
		if (comes(t, r, p)) ++n, here += std::hypot(p.x - r.x, p.y - r.y) < 14 && (rows ? p.task.there && p.task.what == Do::Practice : p.task.what != Do::None && p.task.what != Do::Sleep);
	return n > 0 ? here / n : 0;
}
static int plan(Town& t, const std::string& key, double from, double until, Spot at, int person = -1, int other = -1)
{
	t.rites.push_back({ t.nextId++, key, person, other, at.x, at.y, from, until });
	return t.rites.back().id;
}
/** The Keeper is asked first and may say "not now". What nobody answers goes as it always did; only a quarrel needs somebody to read out the rules. */
static void askFor(Town& t, const Rite& r, const std::string& title, const std::string& text) { t.requests.push_back({ r.id, r.person >= 0 ? "quarrel" : "rite", title, text, r.person, -1, r.from }); }

/** Every pot stands beside another: whose fire is out gets a coal from the next house that has one, and both are coal-kin from then on. Answers how many. */
static int coldPots(Town& t)
{
	auto burns = [&](const Household& h) { const FireAt* f = fireOf(t, h.home); return f && f->state != FireAt::Out; };
	int n = 0;
	for (size_t i = 0; i < t.households.size(); ++i)
	{
		Household& h = t.households[i];
		if (!t.building(h.home) || nightHome(t, *t.building(h.home)) != h.home || burns(h)) continue;
		for (size_t k = 1; k < t.households.size(); ++k)
			if (Household& g = t.households[(i + k) % t.households.size()]; g.home != h.home && burns(g))
			{
				if (!elementsLight(t, h.home, g.home).empty()) break;
				if (std::find(h.coalKin.begin(), h.coalKin.end(), g.id) == h.coalKin.end()) h.coalKin.push_back(g.id), g.coalKin.push_back(h.id);
				++n;
				break;
			}
	}
	return n;
}
static void finish(Town& t, const Rite& r)
{
	const float share = present(t, r);
	for (Person& p : t.people) if (p.task.urgency == 2 && std::hypot(p.task.x - r.x, p.task.y - r.y) < 12 && (p.task.what == Do::WarmUp || p.task.what == Do::Talk || p.task.what == Do::Play || p.task.what == Do::Practice)) p.task.hours = 0;      // back to work, also for those who come too late
	if (r.key == "sunrise")
	{
		const Json& rows = rule(t, "sunrise");
		if (share > 0) trust(t, rows["trust"].num() * share, "The town practiced at sunrise.");
		for (Person& p : t.people)
		{
			if (p.task.what == Do::Practice && p.task.there) p.body.ill[size_t(Ill::Lung)] = std::max(0.f, p.body.ill[size_t(Ill::Lung)] + rows["lung"].num());
			else if (float& fire = p.skill[size_t(Skill::Fire)]; p.caller && fire > .1f) fire = std::max(.1f, fire + rows["caller_without"].num());      // fire follows breath, and breath wants practice
		}
		return;
	}
	const Json& e = entry(t, r.key);
	const std::string who = nameOf(t, r.person), other = nameOf(t, r.other);
	if (bell(t)) { trust(t, e["cut"]["trust"].num(), tr("{0} broke off.", e["name"].str())); return; }
	std::string end = words(t, e["end"], who, other);
	if (r.key == "kor_karar")
	{
		t.word = { t.word.since, t.customs.ration, std::floor(t.day) + 20 - std::floor(std::fmod(t.day, 20.)) };
		trust(t, e["gives"]["trust"].num() * share, "The town stood around its piles.");
	}
	else if (r.person >= 0) trust(t, e["gives"]["trust"].num(), "A quarrel ended with one flame.");
	else
	{
		spend(t, t.defs->good("odun"), e["takes"]["goods"]["odun"].num(), { r.x, r.y });
		if (std::none_of(t.fires.begin(), t.fires.end(), [](const FireAt& f) { return f.state != FireAt::Out; })) end = e["black"].str();
		else trust(t, e["gives"]["trust"].num() * share, "All the fires stood in one ring.");
		if (const int cold = coldPots(t)) end += " " + tr(cold == 1 ? "One pot was black. It isn't now." : "{0} pots were black. They aren't now.", cold);
	}
	tell(t, Notice::Festival, e["name"].str(), end, -1, r.person);
}
std::string customsAnswer(Town& t, int request, bool yes)
{
	const auto q = std::find_if(t.requests.begin(), t.requests.end(), [&](const Request& r) { return r.id == request; });
	if (q == t.requests.end()) return "They've stopped waiting for an answer.";
	const auto r = std::find_if(t.rites.begin(), t.rites.end(), [&](const Rite& k) { return k.id == request; });
	if (r == t.rites.end()) return "";                                         // shortcut: boats and other wishes answer for themselves as soon as somebody sends them
	if (yes) r->agreed = true;
	else
	{
		const Json& e = entry(t, r->key);
		tell(t, Notice::Say, e["name"].str(), words(t, e["no"], nameOf(t, r->person), nameOf(t, r->other)), -1, r->person);
		trust(t, e["refused"]["trust"].num(), r->person >= 0 ? "A quarrel went on." : tr("{0} didn't take place.", e["name"].str()));
		t.rites.erase(r);
	}
	t.requests.erase(q);
	return "";
}
/** Two who see it differently and live close to each other. */
static void quarrel(Town& t)
{
	const Json& e = riteOn(t, "quarrel");
	if (!e.size() || t.people.size() < 6 || std::any_of(t.rites.begin(), t.rites.end(), [](const Rite& r) { return r.person >= 0; })) return;
	if (t.dice.unit() > .12f * std::clamp(1 + (60 - t.trust) / 30, .5f, 2.5f)) return;
	const Person& a = t.people[size_t(t.dice.below(int(t.people.size())))];
	auto grown = [](const Person& p) { return p.stage == Stage::Grown || p.stage == Stage::Old; };
	if (!grown(a) || std::fabs(a.leaning) < .3f) return;
	const Person* b = nullptr;
	float near = 40;
	for (const Person& q : t.people)
		if (grown(q) && q.id != a.id && q.id != a.kin.mate && q.leaning * a.leaning < -.1f)
			if (const float d = std::hypot(q.x - a.x, q.y - a.y); d < near) near = d, b = &q;
	if (!b) return;
	const Person &ash = a.leaning < 0 ? a : *b, &flame = a.leaning < 0 ? *b : a;
	const Json& about = e["about"][t.customs.ration > 0 ? "bowls" : t.customs.hearths > 0 ? "hearths" : t.season() == 3 ? "winter" : "wood"];
	const Building* hearth = nullptr;
	for (const Building& h : t.buildings) if (h.done && t.def(h).id == "ocak") hearth = &h;
	const Spot m = hearth ? middle(t, *hearth) : Spot{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	const double from = std::floor(t.day) + 1 + 18 / 24.;
	plan(t, e["id"].str(), from, from + 1 / 24., { m.x, m.y + 3.5f }, ash.id, flame.id);
	askFor(t, t.rites.back(), tr("{0} and {1}", ash.name, flame.name), words(t, about, ash.name, flame.name) + " " + words(t, e["ask"], "", ""));
}
void ritesHour(Town& t)
{
	const double now = t.day + 1e-6;
	const int day = int(std::fmod(now, 20.)), h = int(std::fmod(now, 1.) * 24);
	for (size_t i = 0; i < t.rites.size();)
	{
		Rite& r = t.rites[i];
		if (r.from <= now && !r.begun)
		{
			r.begun = true;
			std::erase_if(t.requests, [&](const Request& q) { return q.id == r.id; });
			if (r.person >= 0 && (!r.agreed || !t.person(r.person) || !t.person(r.other)))
			{
				if (t.person(r.person) && t.person(r.other)) trust(t, entry(t, r.key)["refused"]["trust"].num(), "A quarrel went on.");
				t.rites.erase(t.rites.begin() + long(i));
				continue;
			}
			if (const Json& e = entry(t, r.key); e.size()) tell(t, Notice::Festival, e["name"].str(), words(t, e["begin"], nameOf(t, r.person), nameOf(t, r.other)), -1, r.person);
		}
		if (r.until > now) { ++i; continue; }
		const Rite over = r;
		t.rites.erase(t.rites.begin() + long(i));
		finish(t, over);
	}
	const Spot home{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	auto going = [&](const std::string& key) { return std::any_of(t.rites.begin(), t.rites.end(), [&](const Rite& r) { return r.key == key; }); };
	auto at = [&](int hour) { return std::floor(now) + hour / 24.; };
	if (h == 4 && rule(t, "sunrise").size() && !going("sunrise") && weatherAt(t.seed, at(7), t.hardness).wind < .75f)
	{
		const int from = std::max(5, int(std::floor(firstLight(t.day) - .4f)));
		plan(t, "sunrise", at(from), at(from + 1), ground(t, home, true));
	}
	if (h != 6 && h != 16) return;
	if (h == 16) { quarrel(t); return; }
	if (const Json& e = riteOn(t, "day:" + std::to_string(day + 1)); e.size() && !going(e["id"].str()))
	{
		Spot pile = home;
		float most = 0;
		for (const Pile& p : t.piles) if (t.defs->goods[size_t(p.good)].burns > 0 && p.n > most) most = p.n, pile = { p.x, p.y };
		plan(t, e["id"].str(), at(10), at(10 + int(e["takes"]["h"].num(3))), ground(t, pile, false));
		askFor(t, t.rites.back(), e["name"].str(), words(t, e["ask"], "", ""));
	}
	if (const Json& e = riteOn(t, "feast:"); e.size() && day + 1 == rule(t, "ember_night")["day"].whole() && !going(e["id"].str()))
	{
		plan(t, e["id"].str(), at(17), at(18), ground(t, home, false));
		askFor(t, t.rites.back(), e["name"].str(), words(t, e["ask"], "", ""));
	}
}
void farewell(Town& t, int grave)
{
	const auto g = std::find_if(t.graves.begin(), t.graves.end(), [&](const Grave& k) { return k.id == grave; });
	const Json& e = riteOn(t, "death");
	if (g == t.graves.end() || !e.size()) return;
	const float less = 1 - e["gives"]["grief"].num();
	const Household* own = household(t, g->household);
	const Person* near = nullptr;
	for (Person& p : t.people)
	{
		const bool same = p.kin.household == g->household;
		if (!same && !(own && std::find(own->coalKin.begin(), own->coalKin.end(), p.kin.household) != own->coalKin.end())) continue;
		p.body.ill[size_t(Ill::Grief)] *= less;
		if (same && (!near || (p.stage == Stage::Grown && near->stage != Stage::Grown))) near = &p;
	}
	trust(t, e["gives"]["trust"].num(), "The dead had their fire.");
	tell(t, Notice::Say, e["name"].str(), words(t, e["end"], g->name, near ? near->name : tr("A neighbor")), -1, near ? near->id : -1);
}
Json ritesWrite(const Town& t)
{
	Json all = Json::array();
	for (const Rite& r : t.rites) all.push(Json::object().set("id", r.id).set("key", r.key).set("person", r.person).set("other", r.other).set("x", r.x).set("y", r.y).set("from", r.from).set("until", r.until).set("begun", r.begun).set("agreed", r.agreed));
	return all;
}
void ritesRead(Town& t, const Json& j)
{
	t.rites.clear();
	for (const Json& q : j.list) t.rites.push_back({ saved::id(q["id"]), q["key"].str(), q["person"].whole(-1), q["other"].whole(-1), std::clamp(q["x"].num(), 0.f, MapSize - .01f), std::clamp(q["y"].num(), 0.f, MapSize - .01f), q["from"].number, q["until"].number, q["begun"].yes(), q["agreed"].yes() });
	saved::order(t.rites, t.nextId);
}
}
