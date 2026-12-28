#include "Lives.h"
#include "Because.h"
#include "Calling.h"
#include "Count.h"
#include "Customs.h"
#include "Elements.h"
#include "Cistern.h"
#include "Goods.h"
#include "People.h"
#include "Save.h"
#include "Story.h"
#include "Work.h"
#include "Yards.h"
#include <algorithm>
#include <cmath>

namespace nefes
{
const char* const SkillIds[8] = { "fire", "wood", "field", "gather", "oven", "build", "craft", "care" };
static auto found(auto& all, int id) -> decltype(all.data())
{
	const auto i = std::lower_bound(all.begin(), all.end(), id, [](const Household& h, int k) { return h.id < k; });
	return i != all.end() && i->id == id ? &*i : nullptr;
}
Household* household(Town& t, int id) { return found(t.households, id); }
const Household* household(const Town& t, int id) { return found(t.households, id); }

// ---- the years of a life

constexpr double Year = 20;
constexpr float Pyre = 6;                                                  // loads of wood
static constexpr float From[5] = { 0, 1, 4, 6, 14 };                       // years at which a stage begins, by Stage
static bool small(const Person& p) { return p.stage == Stage::New || p.stage == Stage::Child; }
static bool minds(const Person& p) { return p.stage == Stage::Grown || p.stage == Stage::Old; }      // can keep a household
static bool lying(const Person& p) { return p.body.strength <= 0; }
static float& ill(Person& p, Ill i) { return p.body.ill[size_t(i)]; }
static float ill(const Person& p, Ill i) { return p.body.ill[size_t(i)]; }
static Spot spot(const Person& p) { return { p.x, p.y }; }
static float between(Spot a, Spot b) { return std::hypot(a.x - b.x, a.y - b.y); }
static int stageAt(double years) { int s = 4; while (s > 0 && years < From[s]) --s; return s; }
/** A number from 0 to 1 that is always the same for this person at this time: for whatever only reads the town and may not use its dice. */
static float whim(const Town& t, const Person& p, int k) { Dice d(t.seed * 2654435761u ^ uint32_t(p.id) * 40503u ^ uint32_t(k) * 69069u); d.next(); d.next(); return d.unit(); }
static const Json& looksOf(const Town& t, const Person& p) { return t.defs->file("peoples")["peoples"][FolkIds[size_t(p.folk)]]["looks"]; }
static bool woman(const Town& t, const Person& p) { return std::any_of(looksOf(t, p).list.begin(), looksOf(t, p).list.end(), [&](const Json& l) { return l["look"].whole() == p.look && l["woman"].yes(); }); }
/** Which model of their people somebody is, by "looks" in data/peoples.json: "stage" and "trade" (SkillIds) it is for, whether it "calls", is a "woman", has something on the "head". One look for each stage of life, and nobody becomes a man or a woman by growing older. */
static void looks(const Town& t, Person& p)
{
	static constexpr const char* Stages[5] = { "child", "child", "young", "grown", "old" };
	const Json& all = looksOf(t, p);
	if (small(p)) { p.look = 2; return; }
	if (!p.elder.empty() || !all.size()) { p.look = !p.elder.empty() ? 0 : p.stage == Stage::Old ? 3 : whim(t, p, 3) < .5f; return; }      // elders have models of their own
	const size_t best = size_t(std::max_element(p.skill.begin(), p.skill.end()) - p.skill.begin());
	const bool known = p.look >= 0 && p.look != 2, she = known && woman(t, p);
	int high = known ? 0 : -1;
	std::vector<int> among;
	for (const Json& l : all.list)
	{
		const bool fits = std::any_of(l["stage"].list.begin(), l["stage"].list.end(), [&](const Json& s) { return s.str() == Stages[size_t(p.stage)]; }), calls = p.caller && l["calls"].yes();
		if (l["look"].whole() == 2 || (p.caller && l["head"].yes()) || (!fits && !calls) || (known && l["woman"].yes() != she)) continue;
		if (fits && l["look"].whole() == p.look) return;
		const int score = 1 + (fits ? 4 : 0) + (fits && calls ? 8 : 0) + (!l.has("trade") ? 1 : l["trade"].str() == SkillIds[best] ? 2 : 0);
		if (score > high) high = score, among.clear();
		if (score == high) among.push_back(l["look"].whole());
	}
	if (!among.empty()) p.look = among[std::min(among.size() - 1, size_t(whim(t, p, 3) * float(among.size())))];      // none: as before, only older
}
/** The mother is the one who looks it. */
static void parents(const Town& t, Person& c)
{
	const Person* m = t.person(c.kin.mother), *f = t.person(c.kin.father);
	if (!looksOf(t, c).size()) return;
	if ((m || f) && !(m && woman(t, *m)) && (!f || woman(t, *f))) std::swap(c.kin.mother, c.kin.father);
}

Person& arrive(Town& t, Stage stage, int family, Spot at)
{
	const Json& names = t.defs->file("names");
	std::vector<std::string> left;
	for (const Json& n : names["names"][FolkIds[size_t(t.folk)]].list) if (std::none_of(t.people.begin(), t.people.end(), [&](const Person& p) { return p.name == n.str(); })) left.push_back(n.str());
	const Json& natures = names["natures"][FolkIds[size_t(t.folk)]];
	Person p;
	p.id = t.nextId++; p.folk = t.folk; p.stage = stage;
	p.name = left.empty() ? "Somebody" : left[size_t(t.dice.below(int(left.size())))];
	p.nature = natures.size() ? natures[size_t(t.dice.below(int(natures.size())))].str() : "";
	static constexpr float Years[5][2] = { { 0, .5f }, { 1, 3.5f }, { 4, 5.5f }, { 6, 12 }, { 14, 17 } };
	p.born = t.day - Year * t.dice.between(Years[size_t(stage)][0], Years[size_t(stage)][1]);
	p.leaning = t.dice.between(-1, 1);
	// Everybody has one thing they do well, and has seen the others done.
	if (!small(p)) { for (float& s : p.skill) s = t.dice.between(0, stage == Stage::Young ? .1f : .3f); if (minds(p)) p.skill[size_t(t.dice.below(int(p.skill.size())))] = t.dice.between(.4f, .8f); }
	p.x = std::clamp(at.x, .01f, MapSize - .01f); p.y = std::clamp(at.y, .01f, MapSize - .01f); p.joy = 60; p.doing = Doing::Evde; p.body.ate = t.day;
	p.caller = stage != Stage::New && callingBorn(t, p);
	p.look = -1; looks(t, p);
	Household* h = household(t, family);
	if (!h) { t.households.push_back({}); h = &t.households.back(); h->id = t.nextId++; h->proud = t.dice.unit() < .5f; }
	p.kin.household = h->id; h->members.push_back(p.id); p.home = h->home;
	if (Building* b = t.building(p.home)) b->people.push_back(p.id);
	t.people.push_back(std::move(p));
	return t.people.back();
}
static void childOf(Person& child, Person& mother, Person& father)
{
	child.kin.mother = mother.id; child.kin.father = father.id;
	mother.kin.children.push_back(child.id); father.kin.children.push_back(child.id);
}
void livesStart(Town& t)
{
	// So many families as their people come with (data/peoples.json, "start"): a pair in each, the old ones and the children dealt out among them, and whoever is left is young.
	const Json& all = t.defs->file("peoples")["peoples"][FolkIds[size_t(t.folk)]]["start"];
	const int families = std::max(1, all["households"].whole(1)), old = all["old"].whole(), kids = all["children"].whole(), first = t.dice.below(families);
	std::vector<std::vector<Stage>> deal(static_cast<size_t>(families));
	int left = all["people"].whole(2) - 2 * families - old - kids;
	for (int i = 0; i < old; ++i) deal[size_t(i % families)].push_back(Stage::Old);
	for (auto& f : deal) f.insert(f.end(), 2, Stage::Grown);
	for (int i = 0; i < kids; ++i) deal[size_t((first + i) % families)].push_back(Stage::Child);
	for (int i = 0; i < left; ++i) deal[size_t((first + kids + i) % families)].push_back(Stage::Young);
	const Spot m{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	int k = 0, able = t.dice.below(8);
	for (const std::vector<Stage>& f : deal)
	{
		int home = -1;
		const size_t from = t.people.size();
		for (Stage s : f)
		{
			Spot at = m;
			for (int tries = 0; tries < 60; ++tries)
			{
				const float a = float(k) * 2.4f, r = 1.6f + std::sqrt(float(k)) * .7f;      // around the coal, everybody with a little room
				at = { m.x + std::cos(a) * r, m.y + std::sin(a) * r };
				++k;
				if (t.walk.open(int(at.x), int(at.y))) break;
			}
			Person& p = arrive(t, s, home, at);
			home = p.kin.household;
			p.body.ate = -1;
			if (s == Stage::Grown) { float& skill = p.skill[size_t(able++ % 8)]; skill = std::max(skill, t.dice.between(.4f, .8f)); }      // there is somebody for everything
		}
		Person* pair = nullptr;
		for (size_t i = from; i < t.people.size(); ++i) if (t.people[i].stage == Stage::Grown) { pair = &t.people[i]; break; }
		Person& a = pair[0], &b = pair[1];
		a.kin.mate = b.id; b.kin.mate = a.id;
		for (size_t i = from; i < t.people.size(); ++i)
		{
			Person& c = t.people[i];
			if (c.stage == Stage::Child || c.stage == Stage::Young) { childOf(c, a, b); for (Person* q : { &a, &b }) q->born = std::min(q->born, c.born - From[3] * Year); }
		}
		// The old ones are the parents of the pair.
		for (size_t i = from, n = 0; i < t.people.size() && n < 2; ++i)
			if (Person& o = t.people[i]; o.stage == Stage::Old) { Person& c = n++ ? b : a; c.kin.mother = o.id; o.kin.children.push_back(c.id); o.born = std::min(o.born, c.born - From[3] * Year); }
	}
	for (const Json& who : all["with"].list)
		if (who.str() == "orukan")
		{
			Person& p = t.people[0];
			p.name = "Orukan"; p.nature = "fussy"; p.elder = "orukan"; p.caller = true; p.skill[size_t(Skill::Fire)] = 1; p.skill[size_t(Skill::Craft)] = .9f;
		}
	// Two or three of them call.
	int callers = 0;
	for (const Person& p : t.people) callers += p.caller;
	const int least = all["callers"][size_t(0)].whole(2), most = all["callers"][1].whole(3);
	for (size_t i = 1; i < t.people.size(); ++i) if (Person& p = t.people[i]; p.stage == Stage::Grown && callers < least && !p.caller) p.caller = true, ++callers; else if (callers > most && p.caller) p.caller = false, --callers;
	for (Person& p : t.people) p.look = -1, looks(t, p);                       // now that it is known who calls
	for (Person& p : t.people) parents(t, p);
	for (size_t i = 0; i < t.people.size(); ++i) livesMinute(t, int64_t(i));   // they have known each other for a while
}

// ---- food and drink

static int waterOf(const Town& t) { return t.defs->good("su"); }
static int mealOf(double day) { return int(std::floor((day - .2) * 2)); }   // one in the morning, one from five in the afternoon
static bool hungry(const Town& t, const Person& p) { return mealOf(t.day) > mealOf(p.body.ate); }
/** Portions a day this body needs, whatever the Keeper gives it. */
static float needs(const Town& t, const Person& p) { return std::max(.1f, rationOf(t, p, Customs{})); }
/** Portions that can be eaten; the seed is left alone. */
static float foodLeft(const Town& t, int only = -1)
{
	float n = 0;
	const int water = waterOf(t);
	for (size_t g = 0; g < t.store.size(); ++g)
		if (int(g) != water && (only < 0 || int(g) == only) && t.store[g] > 0) if (const float a = portions(t, int(g)); a > 0) n += std::max(0.f, t.store[g] * a - seedKept(t, int(g)));
	return n;
}
/** How much of the ration somebody gets when there is less than one day needs: Customs::first says who is served first. */
static float shareOf(const Town& t, const Person& p, float left)
{
	auto early = [&](const Person& q) { return t.customs.first == 0 || (t.customs.first == 1 ? small(q) : q.stage == Stage::Young || q.stage == Stage::Grown); };
	float first = 0, rest = 0;
	for (const Person& q : t.people) (early(q) ? first : rest) += rationOf(t, q, t.customs);
	if (left >= first + rest) return 1;
	return early(p) ? std::min(1.f, left / first) : std::max(0.f, left - first) / rest;
}
/** It can be walked to from there; whoever is shut in climbs out. */
static bool reaches(const Town& t, Spot from, Spot to) { return t.walk.shut(from) || t.walk.piece(from) == t.walk.piece(to); }
/** What is fetched for a meal or a sick bed: the nearest heap with something left, what the people like before what they only put up with. */
static const Pile* heapFor(const Town& t, Spot from, int home, float want, bool drink, bool starving, float most)
{
	const int water = waterOf(t);
	std::vector<int> rank(t.store.size(), 8);
	std::vector<float> kept(t.store.size(), 0);
	if (!drink)
	{
		const Json& foods = t.defs->file("peoples")["peoples"][FolkIds[size_t(t.folk)]]["foods"];
		for (size_t i = 0; i < foods.size(); ++i) if (const int g = t.defs->good(foods[i].str()); g >= 0) rank[size_t(g)] = int(i);
		for (const Crop& c : t.crops) if (c.seed >= 0 && !starving && t.store[size_t(c.seed)] * portions(t, c.seed) <= seedKept(t, c.seed)) kept[size_t(c.seed)] = 1;
	}
	std::vector<std::pair<float, const Pile*>> all;
	for (const Pile& p : t.piles)
		if (const float a = portions(t, p.good); a > 0 && (p.good == water) == drink && kept[size_t(p.good)] == 0 && p.n * a > .3f * want)
			if (const float d = between(from, { p.x, p.y }); d < most) all.push_back({ d + (drink ? 0 : float(rank[size_t(p.good)]) * 4) + (p.fresh < .3f ? 500 : 0) - (p.building >= 0 && p.building == home ? 10 : 0), &p });
	std::sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first < b.first || (a.first == b.first && a.second->id < b.second->id); });
	// What a workshop is about to use up is not for the table, unless somebody would starve beside it.
	for (const auto& [score, p] : all) if ((p->n - promised(t, p->id)) * portions(t, p->good) > .3f * want) if (const Building* b = t.building(p->building); (!b || starving || usesAnHour(t, *b, p->good) <= 0) && reaches(t, from, b ? peopleDoor(t, *b) : Spot{ p->x, p->y })) return p;
	return nullptr;
}
static Task fetching(Do what, const Pile& p, float n) { Task k; k.what = what; k.pile = p.id; k.good = p.good; k.n = n; k.urgency = 2; return k; }

// ---- why somebody is badly off: what was decisive, and what stood behind it as far as the town shows it now

/** The newest cause of one of these kinds. */
static int lately(const Town& t, std::initializer_list<const char*> keys, double days)
{
	for (auto c = t.causes.rbegin(); c != t.causes.rend() && t.day - c->day < days; ++c) for (const char* k : keys) if (c->key == k) return c->id;
	return -1;
}
static bool inHand(const Town& t, int cause) { for (const Cause* c = causeAt(t, cause); c; c = causeAt(t, c->because)) if (c->ours) return true; return false; }
static int whyHungry(Town& t, const Person& p)
{
	const Customs& so = t.customs;
	float day = 0;
	for (const Person& q : t.people) day += rationOf(t, q, so);
	if (foodLeft(t) < day)
	{
		// What went bad counts when it was a day's food at least; eight tiles of field feed a grown person.
		int from = -1;
		float lost = 0;
		size_t tiles = 0;
		for (auto c = t.causes.rbegin(); c != t.causes.rend() && t.day - c->day < 5 && from < 0; ++c) if (c->key == "spoiled" && c->good >= 0 && (lost += c->much * portions(t, c->good)) >= day) from = c->id;
		for (const Yard& y : t.yards) if (y.kind == YardKind::Field) tiles += y.tiles.size();
		if (from < 0 && tiles < 6 * size_t(std::count_if(t.people.begin(), t.people.end(), [](const Person& q) { return q.stage == Stage::Young || q.stage == Stage::Grown; }))) from = because(t, { .key = "sown_little" });
		for (const Yard& y : t.yards) if (const Cause* c = causeAt(t, y.why); c && from < 0 && c->key == "harvest_small") from = c->id;
		if (from < 0) from = lately(t, { "harvest_small", "newcomers" }, Year);
		if (from < 0 && so.ration == 0) from = because(t, { .key = "bowls_full" });
		if (from < 0)
		{
			Cause c{ .key = "hands_away" };
			int most = int(t.people.size()) / 4;
			for (const Yard& y : t.yards) if (y.kind != YardKind::Field && y.hands > most) most = y.hands, c.yard = y.id, c.building = -1;
			for (const Building& b : t.buildings) if (b.hands > most) most = b.hands, c.building = b.id, c.yard = -1;
			if (c.yard >= 0 || c.building >= 0) from = because(t, c);
		}
		if (!inHand(t, from)) from = because(t, { .key = "sown_tight", .because = from });      // a dry summer is nobody's fault, a field without anything to spare is
		return because(t, { .key = "store_empty", .because = from });
	}
	if (so.first == 2 && small(p)) return because(t, { .key = "children_last" });
	if (so.ration > 0) return because(t, { .key = "bowls_thin" });
	const Household* h = household(t, p.kin.household);
	return h && h->proud && h->home >= 0 ? because(t, { .key = "keeps", .building = h->home }) : -1;
}
static int whyThirsty(Town& t, const Person& p)
{
	// Water is near, or was: it is the body that did not get there.
	const auto worst = std::max_element(p.body.ill.begin(), p.body.ill.end(), [&](const float& a, const float& b) { return (&a == &p.body.ill[size_t(Ill::Thirst)] ? 0 : a) < (&b == &p.body.ill[size_t(Ill::Thirst)] ? 0 : b); });
	const bool open = streamOpen(t.weather().cold);
	if (*worst > .3f && (lying(p) || (open && bankNear(t, spot(p), 45) >= 0))) return because(t, { .key = "too_weak", .person = p.id, .because = p.body.why[size_t(worst - p.body.ill.begin())] });
	const int water = waterOf(t);
	int cisterns = 0, dry = -1;
	for (const Building& b : t.buildings) if (b.done && isCistern(t, t.def(b))) { ++cisterns; if (lies(t, b.id, water) < .5f) dry = b.id; }
	if (dry >= 0) return because(t, { .key = "cistern_empty", .building = dry, .because = cisterns == 1 ? because(t, { .key = "one_cistern" }) : lately(t, { "dry_summer" }, 10) });
	return because(t, { .key = open ? "water_far" : "stream_frozen" });
}
/** For how many days, three at most, the weather has been like this. */
static float spell(const Town& t, bool (*so)(const Weather&))
{
	float days = 0;
	while (days < 3 && t.day - days > .25 && so(weatherAt(t.seed, t.day - days, t.hardness))) days += .25f;
	return days;
}
int longRain(Town& t) { return because(t, { .key = "long_rain", .much = spell(t, [](const Weather& w) { return w.rain > .3f; }) }); }
static bool still(const Weather& w) { return w.wind < .12f; }
static int stillAir(Town& t) { return because(t, { .key = "still_air", .much = spell(t, still) }); }
/** Why there are too few beds: a house has been begun, and the whole town hasn't stone enough for it. */
static int fewHouses(Town& t)
{
	const int stone = t.defs->good("tas");
	const auto site = std::find_if(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return !b.done && t.def(b).kind == "ev" && std::any_of(t.def(b).cost.begin(), t.def(b).cost.end(), [&](const Amount& a) { return a.good == stone && t.store[size_t(stone)] < a.n; }); });
	return because(t, { .key = "houses_few", .because = site == t.buildings.end() ? -1 : because(t, { .key = "no_stone", .building = site->id }) });
}
/** By where the warmth of the last day was lost (Body::froze), not by where they happen to stand. */
static int whyCold(Town& t, const Person& p)
{
	if (std::none_of(t.fires.begin(), t.fires.end(), [](const FireAt& f) { return f.state >= FireAt::Low || (f.state == FireAt::Embers && f.building >= 0); }))
	{
		for (const FireAt& f : t.fires) if (f.building >= 0 && f.why > 0) return f.why;
		return because(t, { .key = "no_hearth" });                            // the pot of coal they came with warms nobody
	}
	const Building* b = t.building(p.home);
	const auto& [out, hearth, house] = p.body.froze;
	if (out > hearth && out > house) return because(t, { .key = "out_long", .person = p.id });
	if (hearth >= house || !b)
	{
		for (const FireAt& f : t.fires) if (const Building* o = t.building(f.building); o && t.def(*o).lee <= 0 && f.state <= FireAt::Low && f.why > 0) return f.why;
		return because(t, { .key = "open_hearth", .because = t.customs.hearths == 2 ? because(t, { .key = "one_hearth" }) : b || t.day < 2 ? -1 : because(t, { .key = "no_bed", .person = p.id, .because = fewHouses(t) }) });      // on the first evening nobody has a bed, and it is nobody's fault
	}
	const FireAt* f = fireOf(t, b->id);
	const Household* h = household(t, p.kin.household);
	if (!keptAtNight(t, *b, t.customs)) return because(t, { .key = "no_fire", .building = b->id, .because = because(t, { .key = t.customs.hearths == 2 ? "one_hearth" : t.customs.hearths == 1 ? "every_second" : "unlit" }) });
	if (f && f->state <= FireAt::Low && f->why > 0) return f->why;             // embers without a reason are only the night
	if (!f || f->state == FireAt::Out) return h && h->proud ? because(t, { .key = "keeps", .building = b->id }) : because(t, { .key = "no_fire", .building = b->id, .because = because(t, { .key = "unlit" }) });
	const Spot m = middle(t, *b);
	const int by = b->wear > .4f ? because(t, { .key = "worn", .building = b->id }) : t.fields.lee[size_t(Land::at(int(m.x), int(m.y)))] < .4f ? because(t, { .key = "windy_spot", .building = b->id }) : -1;
	return because(t, { .key = by >= 0 ? "leaky" : "fire_low", .building = b->id, .because = by });
}
/** `b`: the room they sit in, if any. */
static int whyCough(Town& t, const Building* b, const Weather& w, bool smoke)
{
	if (!b) return -1;
	if (!smoke) return because(t, { .key = "damp", .building = b->id, .because = w.rain > .3f ? longRain(t) : because(t, { .key = "hollow", .building = b->id }) });
	const FireAt* f = fireOf(t, b->id);
	const int from = f && f->green > .4f ? because(t, { .key = "wood_wet", .because = because(t, { .key = "wood_open" }) }) : still(w) ? stillAir(t) : because(t, { .key = "chimneys_close" });
	return because(t, { .key = "smoky", .building = b->id, .because = from });
}
static const char* const Says[9] = { "hungry", "thirsty", "cold", "tired", "cough", "belly", "fever", "wound", "grief" };      // data/causes.json, by Ill
static const char* const Died[9] = { "died_hunger", "died_thirst", "died_cold", "died_calling", "died_lung", "died_belly", "died_fever", "died_wound", "" };
/** An ill gets worse by so much. Its cause is written when one begins to feel it, and again when it becomes serious. */
static void harm(Town& t, Person& p, Ill i, float much, auto&& reason, float most = 1)
{
	float& v = ill(p, i);
	const float was = v;
	v = std::max(v, std::min(most, v + much));
	int& why = p.body.why[size_t(i)];
	if (v >= .1f && (why <= 0 || (was < .5f && v >= .5f))) why = because(t, { .key = Says[size_t(i)], .person = p.id, .much = i == Ill::Cold && p.body.chilled >= 0 ? float(t.day - p.body.chilled) : 0, .because = reason() });
}
static void ease(Person& p, Ill i, float much) { if ((ill(p, i) = std::max(0.f, ill(p, i) - much)) <= 0) p.body.why[size_t(i)] = 0; }
/** What is left of a body to work and walk with: half above .4 of the worst ill, nothing above .7. */
static void weigh(Town& t, Person& p)
{
	const float w = *std::max_element(p.body.ill.begin(), p.body.ill.end());
	const bool was = lying(p);
	p.body.strength = (w <= .4f ? 1 - 1.25f * w : w < .7f ? .5f - (w - .4f) : 0) * (.8f + .2f * std::min(1.f, 2 * p.body.fed));
	if (lying(p) && !was && p.task.what != Do::Sleep) drop(t, p);
}

// ---- what a body, kin and the town ask of somebody

static Task at(Task k, Spot s) { k.x = std::clamp(s.x, .01f, MapSize - .01f); k.y = std::clamp(s.y, .01f, MapSize - .01f); return k; }
/** Somewhere around a point where one can stand, always the same for the same person. */
static Spot around(const Town& t, const Person& p, Spot m, float from, float to)
{
	for (int i = 0; i < 12; ++i)
	{
		const float a = whim(t, p, i) * 6.2832f, r = from + (to - from) * whim(t, p, i + 20) + float(i) * .2f;
		if (const Spot s{ m.x + std::cos(a) * r, m.y + std::sin(a) * r }; t.walk.open(int(s.x), int(s.y))) return s;
	}
	return m;
}
static bool burns(const FireAt* f) { return f && f->state >= FireAt::Low; }
static bool alive(const FireAt* f) { return f && f->state != FireAt::Out; }  // banked for the night is good enough to sleep beside
/** Somebody who has to be looked after: whoever lies, and the fever before that. */
static bool sick(const Person& p) { return lying(p) || ill(p, Ill::Fever) > .4f || ill(p, Ill::Lung) > .5f || ill(p, Ill::Belly) > .5f; }
static bool sickRoom(const Town& t, const Building& b) { return b.done && t.def(b).beds > 0 && t.def(b).kind != "ev"; }
/** Where somebody lies down: the ill in the Sick Room when it has a bed, everybody else where the order of the hearths puts their house; when the fire is out there, beside the nearest one that is not. Whoever is proud stays at home. */
static Task bedFor(const Town& t, const Person& p)
{
	Task s;
	s.what = Do::Sleep;
	if (sick(p))
		for (const Building& b : t.buildings)
			if (sickRoom(t, b) && std::count_if(t.people.begin(), t.people.end(), [&](const Person& q) { return q.id != p.id && q.task.what == Do::Sleep && q.task.place == b.id; }) < t.def(b).beds) { s.place = b.id; return s; }
	const Building* home = t.building(p.home);
	const Household* h = household(t, p.kin.household);
	if (home)
	{
		const bool mild = t.weather().cold < .4f;
		const int by = mild ? home->id : nightHome(t, *home);
		if (mild || alive(fireOf(t, by)) || (by == home->id && h && h->proud)) { s.place = by; return s; }
	}
	const Spot from = home ? middle(t, *home) : spot(p);
	const FireAt* best = nullptr;
	float near = 1e9f;                     // however far it is: whoever lies down in the snow doesn't get up again
	for (const FireAt& f : t.fires)
	{
		const Building* b = t.building(f.building);
		if (!alive(&f) || (b && t.def(*b).beds == 0 && t.def(*b).lee > 0)) continue;      // not on the floor of a smithy
		float d = between(from, { f.x, f.y }) + (burns(&f) ? 0 : 15);
		if (b && h) for (int kin : h->coalKin) if (const Household* k = household(t, kin); k && k->home == b->id) d -= 20;
		if (d < near) near = d, best = &f;
	}
	if (best && best->building >= 0) s.place = best->building;
	else if (home) s.place = home->id;
	else s = at(s, best ? around(t, p, { best->x, best->y }, 1.3f, 2.8f) : spot(p));
	return s;
}
static Task eatTask(const Town& t, const Person& p)
{
	// Whoever goes takes the bowls of the new ones along.
	float want = rationOf(t, p, t.customs) / 2;
	const Household* h = household(t, p.kin.household);
	if (h) for (int m : h->members) if (const Person* q = t.person(m); q && q->id != p.id && q->stage == Stage::New && hungry(t, *q)) want += rationOf(t, *q, t.customs) / 2;
	const float whole = want;
	const bool starving = ill(p, Ill::Hunger) > .3f;
	want *= shareOf(t, p, foodLeft(t)) * (h ? h->share : 1) * (t.customs.ration == 0 && p.body.fed < .7f ? 1.5f : 1);
	if (starving) want = std::max(want, .25f * whole);                      // now also the seed
	if (want < .1f * whole) return {};
	const Pile* heap = heapFor(t, spot(p), p.home, want, false, starving, lying(p) ? 6.f : 60.f);
	if (!heap) return {};
	Task k = fetching(Do::Eat, *heap, std::min(want / portions(t, heap->good), std::max(0.f, heap->n - promised(t, heap->id))));
	k.place = placeOf(*heap); k.hours = .4f;
	return k.place >= 0 ? k : at(k, around(t, p, { heap->x, heap->y }, .8f, 2));
}
static Task drinkTask(const Town& t, const Person& p)
{
	const float want = (1 - p.body.watered) * needs(t, p), most = lying(p) ? 6.f : 200.f;
	const Pile* heap = heapFor(t, spot(p), p.home, want, true, p.body.watered <= 0, most);
	const float d = heap ? between(spot(p), { heap->x, heap->y }) : most;
	const int bank = (!heap || d > 8) && streamOpen(t.weather().cold) ? bankNear(t, spot(p), int(d)) : -1;
	if (bank >= 0) { Task k; k.what = Do::Drink; k.tile = bank; k.hours = t.weather().cold > .75f ? .4f : .1f; k.urgency = 2; return k; }      // a hole in the ice first
	if (!heap)
	{
		// Snow, melted at the nearest fire.
		const FireAt* best = nullptr;
		if (!lying(p) && t.fields.snow[size_t(Land::at(int(p.x), int(p.y)))] > .1f)
			for (const FireAt& f : t.fires) if (burns(&f) && (!best || between(spot(p), { f.x, f.y }) < between(spot(p), { best->x, best->y }))) best = &f;
		if (!best) return {};
		const Spot s = around(t, p, { best->x, best->y }, 1.5f, 3);
		Task k; k.what = Do::Drink; k.tile = int(Land::at(int(s.x), int(s.y))); k.hours = .5f; k.urgency = 2;
		return k;
	}
	Task k = fetching(Do::Drink, *heap, std::min(want / portions(t, heap->good), std::max(0.f, heap->n - promised(t, heap->id))));
	k.place = placeOf(*heap); k.hours = .1f;
	return k.place >= 0 ? k : at(k, { heap->x, heap->y });
}
/** Water or broth for this one, from somebody who can stand. */
static Task nurseTask(const Town& t, const Person& p, const Person& who)
{
	if (!sick(who) || who.id == p.id) return {};
	const bool thirst = who.body.watered < .6f;
	if (!thirst && !hungry(t, who) && who.body.fed > .3f) return {};
	for (const Person& q : t.people) if (q.task.what == Do::Nurse && q.task.who == who.id) return {};
	const float want = thirst ? needs(t, who) * .5f : rationOf(t, who, t.customs) / 2 * shareOf(t, who, foodLeft(t));
	const Pile* heap = want > .01f ? heapFor(t, spot(p), who.home, want, thirst, ill(who, Ill::Hunger) > .3f, 60) : nullptr;
	if (!heap) return {};
	Task k = fetching(Do::Nurse, *heap, std::min(want / portions(t, heap->good), std::max(0.f, heap->n - promised(t, heap->id))));
	k.who = who.id; k.hours = .5f; k.cause = -1;
	if (who.task.there && t.building(who.task.place)) k.place = who.task.place; else k = at(k, { who.x, who.y });
	return k;
}
/** The fire for somebody who has died, on the burial ground, or where they lie when a day has gone by and there is none. */
static Task buryTask(const Town& t, const Person& p)
{
	if (p.stage < Stage::Young || lying(p)) return {};
	for (const Grave& g : t.graves)
	{
		if (g.tile >= 0 || (t.customs.spring && t.season() == 3)) continue;
		if (std::any_of(t.people.begin(), t.people.end(), [&](const Person& q) { return q.task.what == Do::Bury && q.task.who == g.person; })) continue;
		int tile = -1;
		for (const Yard& y : t.yards) if (y.kind == YardKind::Burial && tile < 0) for (int i : y.tiles) if (t.sown[size_t(i)].name < 0) { bool free = true; for (const Person& q : t.people) free &= q.task.what != Do::Bury || q.task.tile != i; if (free) { tile = i; break; } }
		if (tile < 0 && t.day - g.died < 1) continue;
		const int wood = t.defs->good("odun");
		if (wood < 0 || t.store[size_t(wood)] < Pyre) return {};
		const Pile* heap = nullptr;
		float near = 1e9f;
		for (const Pile& q : t.piles) if (q.good == wood) if (const float d = between({ g.x, g.y }, { q.x, q.y }); d < near && q.n - promised(t, q.id) >= 1) near = d, heap = &q;
		if (!heap) return {};
		Task k = fetching(Do::Bury, *heap, 1);
		k.who = g.person; k.hours = 3; k.cause = g.why; k.urgency = 1;
		if (tile >= 0) k.tile = tile, k.place = t.yardOf[size_t(tile)]; else k = at(k, { g.x, g.y });
		return k;
	}
	return {};
}
static bool night(const Town& t, const Person& p, float& until)
{
	const Json& c = t.defs->file("peoples")["peoples"][FolkIds[size_t(t.folk)]]["clock"]["sleep"];
	const float shift = float(p.id * 37 % 64) / 64 - .5f, from = c[size_t(0)].num(21) + shift + (small(p) ? -1.f : 0.f), to = c[1].num(6) - .5f + shift, h = t.hour();
	until = h >= from ? 24 - h + to : to - h;
	return h >= from || h < to;
}
/** To the nearest fire, however far: whoever stays out there because the way is long freezes there. */
static Task toFire(const Town& t, const Person& p)
{
	const FireAt* best = nullptr;
	float near = 1e9f;
	for (const FireAt& f : t.fires) if (burns(&f)) if (const float d = between(spot(p), { f.x, f.y }) - (f.building >= 0 && f.building == p.home ? 10 : 0); d < near) near = d, best = &f;
	if (!best) return {};
	Task k; k.what = Do::WarmUp; k.place = best->building; k.hours = 1;
	return k.place >= 0 ? k : at(k, around(t, p, { best->x, best->y }, 1.2f, 2));
}
std::string livesToFire(Town& t, int person)
{
	Person* p = t.person(person);
	if (!p) return "Nobody by that name is here any more.";
	if (p->stage == Stage::New) return "Too small to walk. Somebody has to keep the fire where they lie.";
	if (lying(*p)) return "Too weak to walk. Somebody has to bring wood to where they lie.";
	if (p->task.what == Do::WarmUp) return p->task.there ? "They're sitting by a fire already." : "They're on their way to a fire already.";
	Task k = toFire(t, *p);
	if (k.what == Do::None) return "No fire burns in the whole valley.";
	k.urgency = 2; k.hours = std::clamp(std::log2((1 - p->body.warm) / .15f), 1.f, 3.f);      // each hour takes the body half the way (livesHour)
	return give(t, *p, k) ? "" : "Nobody gets to a fire from there.";
}
Task livesTask(const Town& t, const Person& p)
{
	float until = 0;
	const bool dark = night(t, p, until);
	if (p.stage == Stage::New)
	{
		// They lie where the others will sleep, and are fed there.
		Task s = bedFor(t, p);
		s.hours = 3;
		return s;
	}
	const Household* h = household(t, p.kin.household);
	// Nobody sets out after six, but whoever stands at the boat waits for those on the way.
	const bool going = h && h->packs >= 0 && !dark && (t.hour() < 18 || std::any_of(h->members.begin(), h->members.end(), [&](int m) { const Person* q = t.person(m); return q && q->task.what == Do::Leave; }));
	if (going && std::none_of(h->members.begin(), h->members.end(), [&](int m) { const Person* q = t.person(m); return q && q->stage != Stage::New && lying(*q); })) { Task k; k.what = Do::Leave; k.hours = .5f; k.cause = h->packs; k.urgency = 2; return at(k, boatFrom(t)); }
	if (p.body.watered < (dark ? .3f : .6f)) if (const Task k = drinkTask(t, p); k.what != Do::None) return k;
	if (hungry(t, p) && (!dark || p.body.fed < .5f)) if (const Task k = eatTask(t, p); k.what != Do::None) return k;
	if (!lying(p) && p.stage != Stage::Child)
	{
		if (h) for (int m : h->members) if (const Person* q = t.person(m)) if (const Task k = nurseTask(t, p, *q); k.what != Do::None) return k;
		if (const Building* b = t.building(p.job); b && sickRoom(t, *b)) for (const Person& q : t.people) if (const Task k = nurseTask(t, p, q); k.what != Do::None) return k;
	}
	if (lying(p) || (dark && p.body.rested < .95f) || p.body.rested < .12f)
	{
		Task s = bedFor(t, p);
		s.hours = lying(p) ? 2 : std::max(.5f, dark ? std::min(until, (1 - p.body.rested) * 14 + .5f) : (.6f - p.body.rested) * 14);
		return s;
	}
	if (p.body.warm < .3f && t.fields.fire[Land::at(int(p.x), int(p.y))] < .3f) if (const Task k = toFire(t, p); k.what != Do::None) return k;
	// Nobody starves at a job: after a day without a bowl one looks for food until there is some again.
	if (!dark && !small(p) && t.day - p.body.ate >= 1) if (const Task k = foodTask(t, p); k.what != Do::None) return k;
	const float hour = t.hour();
	if (ill(p, Ill::Grief) > .3f)
	{
		for (auto g = t.graves.rbegin(); g != t.graves.rend(); ++g)
			if (hour >= 17 && hour < 18.5f && t.day - g->died < 6 && (g->household == p.kin.household || p.body.why[size_t(Ill::Grief)] > 0))
			{
				Task k;
				k.what = Do::Mourn; k.who = g->person; k.hours = 18.8f - hour; k.cause = g->why;
				return at(k, around(t, p, g->tile >= 0 ? Spot{ float(g->tile % MapSize) + .5f, float(g->tile / MapSize) + .5f } : Spot{ g->x, g->y }, 1, 2));
			}
		if (!dark && !t.graves.empty()) return buryTask(t, p);
	}
	return {};
}
Task livesIdle(const Town& t, const Person& p)
{
	float until = 0;
	if (p.stage == Stage::New || lying(p) || night(t, p, until)) return {};
	const Spot home = t.building(p.home) ? middle(t, *t.building(p.home)) : Spot{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	if (p.stage != Stage::Child)
	{
		for (const Person& q : t.people) if (sick(q) && between(spot(p), spot(q)) < 40) if (const Task k = nurseTask(t, p, q); k.what != Do::None) return k;
		if (const Task k = buryTask(t, p); k.what != Do::None) return k;
	}
	Task k;
	k.hours = .5f + .5f * whim(t, p, int(t.day * 24)); k.urgency = 0;
	const Person* friendly = t.person(p.friendId);
	const float choice = whim(t, p, int(t.day * 24) + 7);
	if (small(p)) { k.what = Do::Play; return at(k, around(t, p, home, 2, 6)); }
	if (friendly && !small(*friendly) && friendly->task.what != Do::Sleep && friendly->task.what != Do::Leave && between(spot(p), spot(*friendly)) < 30 && choice < .5f) { k.what = Do::Talk; k.who = friendly->id; return at(k, around(t, p, spot(*friendly), .9f, 1.4f)); }
	if (t.weather().cold > .3f) for (const FireAt& f : t.fires) if (burns(&f) && between(home, { f.x, f.y }) < 14) { k.what = Do::WarmUp; k.place = f.building; return k.place >= 0 ? k : at(k, around(t, p, { f.x, f.y }, 1.2f, 2.4f)); }
	k.what = Do::Talk;
	return at(k, around(t, p, home, 1.5f, 5));
}
/** What bad food and foul water can do at worst. The new and the old die of it; everybody else can still walk to the water, or a town that has eaten from one bad heap dies of thirst beside the stream. */
static float gut(const Person& p) { return p.stage == Stage::New || p.stage == Stage::Old ? 1 : .6f; }
/** So many portions go into a body. */
static void eat(Town& t, Person& p, float n, const Load& l, bool meal)
{
	p.body.fed = std::min(1.f, p.body.fed + .5f * n / needs(t, p));
	if (meal) p.body.ate = t.day, p.body.bowl = std::min(1.f, 2 * n / needs(t, p));
	if (l.fresh < .3f) harm(t, p, Ill::Belly, .35f * (1 - l.fresh), [&] { return because(t, { .key = "spoiled", .good = l.good, .because = because(t, { .key = "stored_badly" }) }); }, gut(p));
	if (t.defs->goods[size_t(l.good)].id == "boz_ekmek") harm(t, p, Ill::Belly, t.defs->file("peoples")["peoples"][FolkIds[size_t(t.folk)]]["rules"]["gray"]["belly"].num(.1f), [&] { return because(t, { .key = "gray_bread" }); }, .45f);
}
/** `foul`: of the water. Whoever has a fire at hand boils it. */
static void drink(Town& t, Person& p, float n, float foul)
{
	p.body.watered = std::min(1.f, p.body.watered + n / needs(t, p));
	if (burns(fireOf(t, p.home))) foul *= .2f;
	if (foul > .1f) harm(t, p, Ill::Belly, .3f * foul, [&] { return because(t, { .key = "foul", .because = lately(t, { "dirt_above", "flood" }, 6) }); }, gut(p));
}
std::string goneForFood(const Town& t, int place)
{
	const auto n = std::count_if(t.people.begin(), t.people.end(), [&](const Person& p) { const Do w = p.task.what; return p.job == place && t.day - p.body.ate >= 1 && (w == Do::Gather || w == Do::Fish || w == Do::Harvest) && p.task.place != place; });
	if (place < 0 || n == 0) return "";
	return raised(tr(n == 1 ? "{0} has gone to look for food." : "{0} have gone to look for food.", inWords(size_t(n))));
}
void livesDone(Town& t, Person& p, const Task& k)
{
	const Load l = p.load;
	const float n = l.good >= 0 && l.n > 0 ? l.n * portions(t, l.good) : 0;
	Person* who = t.person(k.who);
	switch (k.what)
	{
	case Do::Eat:
	{
		if (n <= 0) break;
		std::vector<Person*> all{ &p };
		if (const Household* h = household(t, p.kin.household)) for (int m : h->members) if (Person* q = t.person(m); q && q != &p && q->stage == Stage::New && hungry(t, *q)) all.push_back(q);
		float sum = 0;
		for (const Person* q : all) sum += rationOf(t, *q, t.customs);
		for (Person* q : all) eat(t, *q, n * rationOf(t, *q, t.customs) / std::max(.01f, sum), l, true), q == &p ? void() : drink(t, *q, needs(t, *q), 0);      // a new one gets both
		p.load = {};
		break;
	}
	case Do::Drink:
		if (k.tile >= 0)
		{
			drink(t, p, needs(t, p), foulAt(t, k.tile));
			// Nobody comes back from the stream with empty hands while the jars at home are.
			if (const int w = waterOf(t); bears(p) > 0 && t.store[size_t(w)] * portions(t, w) < 2.f * float(t.people.size())) p.load = { w, bears(p), 1 - foulAt(t, k.tile), 0 };
		}
		else if (n > 0) drink(t, p, n, 1 - l.fresh), p.load = {};
		break;
	case Do::Nurse:
		if (!who || n <= 0) break;
		if (l.good == waterOf(t)) drink(t, *who, n, 0); else eat(t, *who, n, l, true);
		// Whoever is looked after gets over it in half the time.
		for (const Ill i : { Ill::Lung, Ill::Belly, Ill::Fever, Ill::Wound, Ill::Cold }) if (ill(*who, i) > .05f) ease(*who, i, .05f + .05f * p.skill[size_t(Skill::Care)]);
		weigh(t, *who);
		learn(t, p, Skill::Care, k.hours + .5f);
		p.load = {};
		break;
	case Do::Bury:
		for (Grave& g : t.graves)
		{
			if (g.person != k.who || g.tile >= 0) continue;
			if (l.n <= 0) break;
			spend(t, l.good, Pyre - l.n, { g.x, g.y });                      // shortcut: only the first load is carried, the rest comes by itself
			p.load = {};
			g.tile = k.tile >= 0 ? k.tile : int(Land::at(int(g.x), int(g.y))); g.burnt = true;
			if (const Yard* y = t.yard(t.yardOf[size_t(g.tile)]); y && y->kind == YardKind::Burial) t.sown[size_t(g.tile)].name = g.id, t.fields.strength[size_t(g.tile)] = 1;      // good soil up here is made of grandparents
			farewell(t, g.id);
		}
		break;
	case Do::Mourn: ease(p, Ill::Grief, .05f); break;
	default: break;                                                        // Sleep, WarmUp, Talk, Play do their work while they last
	}
}
/** The bowls are filled at the Common Hearth: food for two days is brought there, or everybody walks to the fields for every meal. First what spoils soonest; never the seed, and what a workshop makes food of only when the bowls would stay empty. */
static void bowls(const Town& t, const Building& b, std::vector<Want>& out)
{
	float day = 0, there = 0;
	for (const Person& p : t.people) day += rationOf(t, p, t.customs);
	std::vector<std::pair<float, int>> foods;
	for (size_t g = 0; g < t.store.size(); ++g)
		if (const float a = portions(t, int(g)); a > 0 && t.store[g] > 0 && int(g) != waterOf(t))
		{
			const bool used = std::any_of(t.buildings.begin(), t.buildings.end(), [&](const Building& h) { return usesAnHour(t, h, int(g)) > 0; });
			foods.push_back({ t.defs->goods[g].keeps + (used ? 1000.f : 0.f), int(g) });
			there += lies(t, b.id, int(g)) * a;
		}
	std::sort(foods.begin(), foods.end());
	float filled = 0;
	for (const auto& [keeps, g] : foods)
		if (const float n = std::min(t.store[size_t(g)] * portions(t, g) - seedKept(t, g), (keeps >= 1000 ? .7f : 2.f) * day - filled); n > 0)
			filled += n, out.push_back({ g, n / portions(t, g), there < .7f * day ? 2 : 1 });
}
void livesWant(const Town& t, const Building& b, std::vector<Want>& out)
{
	if (b.done && t.def(b).id == "ocak") bowls(t, b, out);
	// A house keeps water for a day and a half.
	if (!b.done || t.def(b).beds == 0) return;
	float drinks = sickRoom(t, b) ? float(t.def(b).beds) : 0;
	for (int i : b.people) if (const Person* p = t.person(i); p && p->home == b.id) drinks += needs(t, *p);
	const int water = waterOf(t);
	if (water >= 0 && drinks > 0) out.push_back({ water, 1.5f * drinks / portions(t, water), lies(t, b.id, water) * portions(t, water) < .3f * drinks ? 2 : 1 });
}

// ---- the hour of the bodies

void livesHour(Town& t)
{
	constexpr float H = 1 / 24.f;
	const Weather w = t.weather();
	const int tools = t.defs->good("alet");
	const bool calm = still(w), bare = tools >= 0 && t.store[size_t(tools)] < .01f;
	// Who shares a room, an oven line, a sick bed just now.
	struct Room { int heads = 0; float fever = 0; };
	std::vector<Room> rooms(t.buildings.size());
	auto roomOf = [&](const Person& p) { const Building* b = p.task.there ? t.building(p.task.place) : nullptr; return b ? int(b - t.buildings.data()) : -1; };
	for (const Person& p : t.people) if (const int r = roomOf(p); r >= 0) ++rooms[size_t(r)].heads, rooms[size_t(r)].fever += std::max(0.f, ill(p, Ill::Fever) - .1f);
	std::vector<std::pair<int, int>> dead;
	for (Person& p : t.people)
	{
		Body& b = p.body;
		const int r = roomOf(p);
		const Building* room = r >= 0 ? &t.buildings[size_t(r)] : nullptr;
		const bool open = !room || t.def(*room).lee <= 0, asleep = p.task.what == Do::Sleep && p.task.there;      // the Common Hearth has no walls
		const Spot m = room ? middle(t, *room) : spot(p);
		const size_t at = Land::at(std::clamp(int(m.x), 0, MapSize - 1), std::clamp(int(m.y), 0, MapSize - 1));
		const float frail = p.stage == Stage::New || p.stage == Stage::Old ? 1.5f : 1;      // they bear a third less of everything
		auto worse = [&](Ill i, float aDay, auto&& reason, float most = 1) { harm(t, p, i, aDay * frail * H, reason, most); };
		auto better = [&](Ill i, float aDay) { ease(p, i, aDay * (.5f + .5f * b.strength) * H); };

		// Warm: the fire that reaches this place, clothes, who sleeps beside one and what one does, against the cold of the hour. Never at once.
		const float cold = w.cold + (open ? .25f * w.wind * (1 - t.fields.lee[at]) : t.fields.fire[at] > .05f ? -.08f : 0), warmth = .3f + t.fields.fire[at] + (room ? std::min(.3f, .05f * float(rooms[size_t(r)].heads - 1)) * (open || t.fields.fire[at] <= .05f ? .5f : 1) : 0) + (!asleep && p.task.there && p.task.skill != Skill::Count ? .15f : 0);
		b.warm += .5f * (std::clamp(1 - 2 * (cold - warmth), 0.f, 1.f) - b.warm);
		for (float& f : b.froze) f *= 1 - H;
		if (b.warm < .5f) b.froze[!open ? 2 : room ? 1 : 0] += .5f - b.warm;
		// Whoever was warm yesterday bears a night; the second one in a row goes to the bones.
		// No two bodies bear the same: the first grave is a warning, not the end of the town.
		const float bears = .5f + std::fmod(float(p.id) * .618034f, 1.f);
		if (b.warm >= .5f) b.chilled = -1; else if (b.chilled < 0) b.chilled = t.day;
		if (b.warm < .5f) worse(Ill::Cold, 1.5f * (.5f - b.warm) * bears * std::min(1.f, .1f + float(t.day - b.chilled)), [&] { return whyCold(t, p); }, t.hardness == 0 ? .9f : 1.f); else better(Ill::Cold, 1.6f * (b.warm - .5f));

		// Fed: two days without a bite; then hunger comes, sooner in the cold. Whoever eats every day settles at what the bowls are worth: three quarters of one take a little strength, half of one takes half of it; neither kills.
		b.fed -= .5f * H;
		b.thin = std::max(0.f, b.thin + (t.customs.ration == 2 ? H : -H));
		const bool eats = t.day - b.ate < 1;
		if (const float settles = std::min(.5f, .6f * (1 - b.bowl)); b.fed > 0) better(Ill::Hunger, 1.2f * b.fed);
		else if (eats && ill(p, Ill::Hunger) > settles) better(Ill::Hunger, .2f);
		else worse(Ill::Hunger, .2f * (1.25f - .5f * std::min(b.warm, .5f)), [&] { return whyHungry(t, p); }, eats ? settles : t.hardness == 0 ? .9f : 1.f);
		b.fed = std::max(0.f, b.fed);
		b.watered -= H;
		if (b.watered <= 0) worse(Ill::Thirst, .5f, [&] { return whyThirsty(t, p); }, t.hardness == 0 ? .9f : 1.f); else better(Ill::Thirst, 2);
		b.watered = std::max(0.f, b.watered);
		b.rested = std::clamp(b.rested + (asleep ? 1 / 14.f : -1 / 34.f), 0.f, 1.f);
		if (b.rested <= 0) worse(Ill::Tired, .4f, [&] { return because(t, { .key = p.task.what == Do::Watch ? "watch_same" : "hands_few" }); }, .65f); else better(Ill::Tired, 1.5f * b.rested);

		// Lungs: smoke anywhere, wet walls where one sleeps. Around the Common Hearth everybody breathes what the wind brings to their own place, not what rises in the middle of the fire.
		const float smoke = std::max(0.f, t.fields.smoke[open ? Land::at(std::clamp(int(p.x), 0, MapSize - 1), std::clamp(int(p.y), 0, MapSize - 1)) : at] - .2f), damp = room && !open ? std::max(0.f, t.fields.damp[at] - .7f) : 0;
		if (smoke + damp > .02f) worse(Ill::Lung, .5f * smoke + .4f * damp, [&] { return whyCough(t, room ? room : t.building(p.home), w, smoke >= damp); }); else better(Ill::Lung, .15f);
		better(Ill::Belly, .12f);

		// Fever: it jumps in at once, a body that is kept well gets over it, any other does not. What is left of it, too little to feel, keeps it away for some ten days.
		if (float& f = ill(p, Ill::Fever); f > .05f)
		{
			if (b.warm > .45f && (b.fed > .1f || t.day - b.ate < 1) && b.watered > .1f) better(Ill::Fever, .25f); else worse(Ill::Fever, .25f, [&] { return b.why[size_t(Ill::Fever)]; });
			f = std::max(f, .05f);
		}
		else if (f > 0) f = std::max(0.f, f - .005f * H);
		else if (room)
		{
			const Room& in = rooms[size_t(r)];
			const float over = std::max(0.f, float(in.heads - std::max(4, t.def(*room).beds))) * (open ? .25f : 1), caught = (.015f * in.fever + .0002f * over) * (calm ? 2.f : 1.f), foul = .0005f * t.fields.foul[at];
			if (caught + foul > 0 && t.dice.unit() < (caught + foul) * (1 + ill(p, Ill::Hunger)))
				harm(t, p, Ill::Fever, t.dice.between(.35f, .6f), [&]
				{
					if (foul > caught) return because(t, { .key = "foul" });
					if (over <= 0) return calm ? stillAir(t) : lately(t, { "crowded", "newcomers", "foul", "still_air" }, 10);
					return because(t, { .key = "crowded", .building = room->id, .much = float(in.heads), .because = t.customs.hearths ? because(t, { .key = t.customs.hearths == 2 ? "one_hearth" : "every_second" }) : fewHouses(t) });
				});
		}

		// A loose fire, and whoever does not get out of it.
		if (const float blaze = t.fields.blaze[at]; blaze > .3f) { float& hurt = ill(p, Ill::Wound); hurt = std::min(1.f, hurt + .5f * blaze); b.why[size_t(Ill::Wound)] = lately(t, { "jumped", "blaze" }, 1); }

		// Wounds, with tired hands or bad tools.
		const Do what = p.task.what;
		const bool hard = p.task.there && (what == Do::Build || what == Do::Fell || what == Do::Split || what == Do::Work || what == Do::Repair || what == Do::Quench);
		if (hard && (b.rested < .25f || bare) && t.dice.unit() < (b.rested < .25f ? .008f : .003f)) harm(t, p, Ill::Wound, t.dice.between(.25f, .7f), [&] { return because(t, { .key = b.rested < .25f ? "tired" : "tools_worn", .person = b.rested < .25f ? p.id : -1, .because = b.rested < .25f ? because(t, { .key = "hands_few" }) : -1 }); });
		if (ill(p, Ill::Wound) > 0) { if (b.warm > .3f && b.fed > 0) better(Ill::Wound, .15f); else worse(Ill::Wound, .1f, [&] { return b.why[size_t(Ill::Wound)]; }); }

		// Grief does not get less while they wait for their fire.
		if (ill(p, Ill::Grief) > 0 && std::none_of(t.graves.begin(), t.graves.end(), [&](const Grave& g) { return g.tile < 0 && g.household == p.kin.household; })) better(Ill::Grief, .14f);

		// A childhood in a hungry or cold winter leans to the ash side for good.
		if (small(p) && std::max(ill(p, Ill::Hunger), ill(p, Ill::Cold)) > .3f) p.leaning = std::max(-1.f, p.leaning - .01f);
		weigh(t, p);
		for (size_t i = 0; i < b.ill.size(); ++i) if (b.ill[i] >= 1 && *Died[i] && t.dice.unit() < .3f) { dead.push_back({ p.id, int(i) }); break; }
	}
	for (const auto& [id, i] : dead)
		if (const Person* p = t.person(id))
		{
			const int why = p->body.why[size_t(i)];
			if (i == int(Ill::Cold) && p->body.chilled >= 0) for (Cause& k : t.causes) if (k.id == why) k.much = float(t.day - p->body.chilled);      // it was written days ago
			const Cause* c = causeAt(t, why);
			die(t, id, because(t, { .key = c && (c->key == "blaze" || c->key == "jumped") ? "died_fire" : Died[size_t(i)], .person = id, .because = why }));
		}
}

// ---- households

/** Everybody of a household lives where it does. */
static void moveIn(Town& t, Household& h, int home)
{
	const bool moves = h.home != home;
	h.home = home;
	for (int m : h.members)
	{
		Person* p = t.person(m);
		if (!p || p->home == home) continue;
		if (Building* b = t.building(p->home); b && p->job != b->id) std::erase(b->people, m);
		p->home = home;
		if (Building* b = t.building(home); b && std::find(b->people.begin(), b->people.end(), m) == b->people.end()) b->people.push_back(m);
	}
	if (moves) settleNights(t);                                              // else the new house counts as one with a fire of its own until three
}
/** Out of one household into another; what is empty then is gone, and whoever took their coal or tills their bed belongs to the new one. */
static void moveTo(Town& t, Person& p, int into)
{
	const int from = p.kin.household;
	Household* h = household(t, into);
	if (!h || from == into) return;
	h->members.push_back(p.id); p.kin.household = into;
	moveIn(t, *h, h->home);
	Household* o = household(t, from);
	if (!o) return;
	std::erase(o->members, p.id);
	if (!o->members.empty()) return;
	for (const Amount& a : o->hidden) h->hidden.push_back(a);
	for (Grave& g : t.graves) if (g.household == from) g.household = into;
	for (Household& k : t.households) std::erase(k.coalKin, from);
	std::erase_if(t.households, [&](const Household& k) { return k.id == from; });
}
/** Children who are left alone are taken in: by their kin, by whoever shares their coal, by a friend, else where there is most room. */
static void adopt(Town& t, int household_)
{
	const Household* h = household(t, household_);
	if (!h) return;
	const std::vector<int> left = h->members;
	for (int m : left) if (const Person* p = t.person(m); p && minds(*p)) return;
	const Household* best = nullptr;
	float most = -1e9f;
	for (const Household& k : t.households)
	{
		float good = -5 * float(k.members.size()) - (k.home < 0 ? 10.f : 0.f);
		bool able = false;
		for (int q : k.members)
		{
			const Person* a = t.person(q);
			if (!a) continue;
			able |= minds(*a);
			for (int m : left)
				if (const Person* c = t.person(m)) good += c->kin.mother == q || c->kin.father == q || (c->kin.mother >= 0 && (a->kin.mother == c->kin.mother || std::count(a->kin.children.begin(), a->kin.children.end(), c->kin.mother))) || (c->kin.father >= 0 && std::count(a->kin.children.begin(), a->kin.children.end(), c->kin.father)) ? 60.f : c->friendId == q ? 20.f : 0.f;
		}
		if (std::count(h->coalKin.begin(), h->coalKin.end(), k.id)) good += 40;
		if (able && good > most) most = good, best = &k;
	}
	if (!best) return;
	const int into = best->id;
	std::string names, who;
	for (int m : best->members) if (const Person* p = t.person(m); p && minds(*p) && who.empty()) who = p->name;
	for (int m : left) if (Person* p = t.person(m)) { names += (names.empty() ? "" : ", ") + p->name; moveTo(t, *p, into); }
	static const char* const Quietly[3] = { "Nobody made a speech about it.", "The bowls were on the table already.", "There was a blanket on the bed before anybody asked." };
	const bool many = std::count_if(t.graves.begin(), t.graves.end(), [&](const Grave& g) { return t.day - g.died < 1; }) > 2;      // on such a day nobody says anything kind about it
	tell(t, Notice::Say, names, tr("Moved in with {0}.", who) + (many ? "" : " " + tr(Quietly[int(whim(t, *t.person(left[0]), int(t.day)) * 3)])), -1, left[0]);
}
static bool homely(const Town& t, const Building* b) { return b && b->done && t.def(*b).kind == "ev" && t.def(*b).beds > 0; }
/** A household without a house looks for one: the one that fits best, so that an old one alone takes the bed that is left over somewhere. */
static void settle(Town& t, Household& h)
{
	if (homely(t, t.building(h.home))) { moveIn(t, h, h.home); return; }
	const Building* best = nullptr;
	float most = 1e9f;
	for (const Building& b : t.buildings)
	{
		if (!homely(t, &b)) continue;
		int free = t.def(b).beds - int(h.members.size());
		for (int i : b.people) if (const Person* p = t.person(i); p && p->home == b.id) --free;
		const float d = float(free) * 4 + between(middle(t, b), { float(t.land.hearthX), float(t.land.hearthY) }) * .1f;
		if (free >= 0 && d < most) most = d, best = &b;
	}
	moveIn(t, h, best ? best->id : -1);
}
void livesMinute(Town& t, int64_t minute)
{
	if (t.people.empty() || t.households.empty()) return;
	settle(t, t.households[size_t(minute) % t.households.size()]);
	// Somebody without a friend looks around.
	Person& p = t.people[size_t(minute) % t.people.size()];
	if (p.friendId < 0 && p.stage != Stage::New)
	{
		Person* best = nullptr;
		float near = 1e9f;
		for (Person& q : t.people)
			if (q.id != p.id && q.friendId < 0 && q.kin.household != p.kin.household && q.stage != Stage::New && small(q) == small(p))
				if (const float d = between(spot(p), spot(q)) + 10 * std::fabs(p.leaning - q.leaning); d < near) near = d, best = &q;
		if (best) p.friendId = best->id, best->friendId = p.id;
	}
	// The boat waits until all of them are there.
	for (const Household& h : t.households)
	{
		if (h.packs < 0 || std::any_of(h.members.begin(), h.members.end(), [&](int m) { const Person* q = t.person(m); return q && q->stage != Stage::New && (q->task.what != Do::Leave || !q->task.there); })) continue;
		const std::vector<int> all = h.members;
		const int why = h.packs;
		for (int m : all) leave(t, m, because(t, { .key = "left", .person = m, .because = why }));
		break;                                                             // the list has changed
	}
}
/** Two who live alone found a household, or one moves in with the other's children. */
static void wed(Town& t)
{
	auto alone = [&](const Person& p) { return p.stage == Stage::Grown && !t.person(p.kin.mate) && ill(p, Ill::Grief) <= 0 && !lying(p); };
	auto childrenOf = [&](const Person& p) { std::vector<int> all; for (int c : p.kin.children) if (const Person* q = t.person(c); q && q->stage < Stage::Grown && q->kin.household == p.kin.household) all.push_back(c); return all; };
	for (size_t i = 0; i < t.people.size(); ++i)
	{
		if (!alone(t.people[i]) || t.dice.unit() > .1f) continue;
		int other = -1;
		for (const Person& q : t.people)
		{
			const Person& p = t.people[i];
			if (!alone(q) || q.kin.household == p.kin.household || (q.kin.mother >= 0 && q.kin.mother == p.kin.mother)) continue;
			if (other < 0 || q.id == p.friendId) other = q.id;
		}
		Person* a = &t.people[i], *b = t.person(other);
		if (!b) continue;
		a->kin.mate = b->id; b->kin.mate = a->id;
		if (childrenOf(*a).empty() && !childrenOf(*b).empty()) std::swap(a, b);
		const std::vector<int> with = childrenOf(*b);
		if (childrenOf(*a).empty() && household(t, a->kin.household)->members.size() > 1)
		{
			t.households.push_back({});
			Household& h = t.households.back();
			h.id = t.nextId++; h.proud = t.dice.unit() < .5f;
			moveTo(t, *a, h.id);
		}
		const int into = a->kin.household, was = b->kin.household;
		moveTo(t, *b, into);
		for (int c : with) moveTo(t, *t.person(c), into);
		adopt(t, was);
		static const char* const Wed[3] = { "Put their coals into one pot. Nobody can say now which was whose.", "Share one hearth from today. How the wood is laid will take them a few more years.",
			"Need only one fire between them from now on. Nobody was happier than whoever counts the wood." };
		tell(t, Notice::Say, tr("{0} and {1}", a->name, b->name), Wed[int(whim(t, *a, int(t.day)) * 3)], -1, a->id);
		return;                                                            // one wedding a day is enough
	}
}
void livesMorning(Town& t)
{
	// Birthdays: another stage of life, and the last one.
	std::vector<int> asleep;
	for (Person& p : t.people)
	{
		const double years = (t.day - p.born) / Year;
		if (const Stage s = Stage(stageAt(years)); s > p.stage)
		{
			p.stage = s; looks(t, p);
			static const char* const Up[4] = { "Sleeps by the door from tonight, where the fire is minded. Was proud, and cold, and admitted neither.", "Gave up the warm middle of the floor to somebody smaller, and has mentioned it four times.",
				"Banked the fire alone last night. It was still there in the morning, and so was everybody else, checking.", "May now say how the wood ought to be laid. Has been practicing that for years." };
			if (s == Stage::Grown) tell(t, Notice::Say, tr("{0} is grown up", p.name), Up[int(whim(t, p, int(t.day)) * 4)], -1, p.id);
		}
		if (years > 19 && t.dice.unit() < (years > 21 ? .1f : .03f)) asleep.push_back(p.id);
	}
	for (int i : asleep) die(t, i, because(t, { .key = "died_old", .person = i }));
	wed(t);
	// A birth: a grown pair under a roof, some trust, food for ten days. One or two a year among two dozen.
	if (t.trust > 50)
		for (size_t i = 0; i < t.people.size(); ++i)
		{
			const Person& p = t.people[i];
			const Person* q = t.person(p.kin.mate);
			if (!q || q->id < p.id || p.stage != Stage::Grown || q->stage != Stage::Grown || p.home < 0 || sick(p) || sick(*q) || t.dice.unit() > .015f || countNow(t, t.customs).foodDays < 10) continue;
			const int a = p.id, b = q->id;
			Person& c = arrive(t, Stage::New, p.kin.household, spot(p));
			c.born = t.day;
			childOf(c, *t.person(a), *t.person(b)); parents(t, c);
			tell(t, Notice::Say, tr("{0} is here", c.name), tr("Born to {0} and {1}. Small, loud, and already in charge.", t.person(a)->name, t.person(b)->name), c.home, c.id);
			break;
		}
}
void livesEvening(Town& t)
{
	// Below 25 one household after the other packs, as long as a boat goes in the morning: from the thaw to late autumn.
	if (t.trust < 25 && int(t.day + .5) / 5 % 4 < 3 && !t.households.empty() && t.dice.unit() < .5f)
	{
		Household& h = t.households[size_t(t.dice.below(int(t.households.size())))];
		if (h.packs >= 0) return;
		const int why = lately(t, { "trust_gone" }, 5);
		h.packs = why >= 0 ? why : because(t, { .key = "trust_gone" });
		const Person* who = nullptr;
		for (int m : h.members) if (const Person* p = t.person(m); p && (!who || p->born < who->born)) who = p;
		if (!who) return;
		const size_t n = h.members.size();
		// Nobody leaves a sick one behind (livesTask), so with one of them lying down the morning is no promise.
		const bool down = std::any_of(h.members.begin(), h.members.end(), [&](int m) { const Person* p = t.person(m); return p && p->stage != Stage::New && lying(*p); });
		std::string text = down ? tr(n < 2 ? "The boat waits until {0} can walk again." : "The boat waits until everybody in the house can walk again.", who->name) : tr(n < 2 ? "The boat goes in the morning." : n == 2 ? "Both of them take the boat in the morning." : "All {0} of them take the boat in the morning.", inWords(n));
		const std::vector<Part> all = chainOf(t, h.packs);
		for (size_t i = 0; i < all.size() && i < 3; ++i) text += " " + all[i].text;
		tell(t, Notice::Say, tr(n > 1 ? "{0}'s house is packing" : "{0} is packing", who->name), text, h.home, who->id);
	}
	else if (t.trust > 35) for (Household& h : t.households) h.packs = -1;     // they unpack again
}
float handsOf(const Person& p, Skill s)
{
	const float age = p.stage == Stage::New ? 0 : p.stage == Stage::Child ? .3f : p.stage == Stage::Young ? .8f : p.stage == Stage::Old ? .5f : 1;
	return p.body.strength * age * (1 + (s == Skill::Count ? 0 : p.skill[size_t(s)]));
}
void learn(Town& t, Person& p, Skill s, float hours)
{
	if (s == Skill::Count) return;
	float& skill = p.skill[size_t(s)];
	// The young learn faster, and everybody does beside somebody who can do it: five clasps of nine.
	float fast = small(p) || p.stage == Stage::Young ? 1.5f : 1;
	const Building* b = t.building(p.task.place);
	const Yard* y = t.yard(p.task.place);
	if (b || y) for (int i : b ? b->people : y->people) if (const Person* q = t.person(i); q && q->id != p.id && q->task.place == p.task.place && q->task.there && q->skill[size_t(s)] > std::max(.55f, skill)) { fast *= 1.5f; break; }
	skill = std::min(1.f, skill + hours * .002f * fast * (1 - skill));
}

/** Out of every list that knows them, apart from the graves and their kin. */
static void gone(Town& t, int id)
{
	hiddenFound(t, id);
	Person* p = t.person(id);
	if (!p) return;
	drop(t, *p);
	const int family = p->kin.household;
	for (Building& b : t.buildings) std::erase(b.people, id);
	for (Yard& y : t.yards) std::erase(y.people, id);
	if (Household* h = household(t, family))
	{
		std::erase(h->members, id);
		if (h->members.empty())
		{
			for (const Amount& a : h->hidden) put(t, a.good, a.n, spot(*p));     // now it is found
			for (Household& k : t.households) std::erase(k.coalKin, family);
			std::erase_if(t.households, [&](const Household& k) { return k.id == family; });
		}
	}
	for (FireAt& f : t.fires) if (f.minder == id) f.minder = -1;
	for (Decided& d : t.decided) std::erase(d.against, id);
	for (Request& r : t.requests) if (r.person == id) r.person = -1;
	for (Person& q : t.people) { if (q.friendId == id) q.friendId = -1; if (q.task.who == id && q.id != id) drop(t, q); }
	std::erase_if(t.people, [&](const Person& q) { return q.id == id; });
	adopt(t, family);
}
/** Those who die of the same on one day come in one notice: the first of them with the reason, and how many more. */
static void toldOf(Town& t)
{
	auto key = [&](const Grave& g) { const Cause* c = causeAt(t, g.why); return c ? c->key : std::to_string(g.id); };
	const Grave* first = &t.graves.back();
	int more = 0;
	for (size_t i = 0; i + 1 < t.graves.size(); ++i)
		if (const Grave& g = t.graves[i]; int(g.died) == int(t.day) && key(g) == key(t.graves.back())) { if (!more++) first = &g; }
	const std::vector<Part> chain = chainOf(t, first->why);
	std::erase_if(t.notices, [&](const Notice& n) { return n.grave == first->id; });
	std::string text = chain.empty() ? "" : chain[0].text;
	if (more) { if (text.rfind(first->name + " died", 0) == 0) text.insert(first->name.size(), " and " + inWords(size_t(more)) + (more == 1 ? " other" : " others")); else text += " " + tr(more == 1 ? "And {0} other." : "And {0} others.", inWords(size_t(more))); }
	// That whoever died of the fever had caught it says nothing: what was behind it does. Of many who froze it is another fire for each.
	const Cause* felt = chain.size() > 2 ? causeAt(t, chain[1].cause) : nullptr;
	const bool deeper = felt && (felt->key == "hungry" || felt->key == "thirsty" || felt->key == "fever" || felt->key == "cough" || (felt->key == "cold" && !more));
	if (chain.size() > 1)
	{
		std::string behind = chain[deeper ? 2 : 1].text;
		if (const size_t at = behind.find(first->name + "'s "); at != std::string::npos) behind.replace(at, first->name.size() + 2, at ? "their" : "Their");
		text += " " + behind;
	}
	tell(t, Notice::Say, first->name, text, -1, first->person);
	Notice& n = t.notices.back();
	n.x = first->x; n.y = first->y; n.grave = first->id;
}
bool liesHere(const Town& t, int x, int y) { return std::any_of(t.graves.begin(), t.graves.end(), [&](const Grave& g) { return g.tile >= 0 ? g.tile == int(Land::at(x, y)) : int(g.x) == x && int(g.y) == y; }); }
void die(Town& t, int id, int cause)
{
	const Person* p = t.person(id);
	if (!p) return;
	Grave g;
	g.id = t.nextId++; g.person = id; g.name = p->name; g.born = p->born; g.died = t.day; g.why = cause; g.stage = p->stage; g.household = p->kin.household; g.x = p->x; g.y = p->y;
	if (t.taken[Land::at(std::clamp(int(g.x), 0, MapSize - 1), std::clamp(int(g.y), 0, MapSize - 1))] >= 0) { const Spot out = around(t, *p, { g.x, g.y }, 2, 5); g.x = out.x; g.y = out.y; }      // laid down before the door
	if (const Cause* c = causeAt(t, cause); c && c->key == "died_hunger" && small(*p)) trust(t, -12, "A child died of hunger", cause);
	for (Person& q : t.people)
	{
		if (q.id == id || q.stage == Stage::New) continue;
		const bool near = q.kin.mate == id || q.kin.mother == id || q.kin.father == id || std::count(q.kin.children.begin(), q.kin.children.end(), id);
		if (const float much = near ? .6f : q.kin.household == g.household || q.friendId == id ? .4f : 0; much > 0) harm(t, q, Ill::Grief, much, [&] { return cause; }, .65f);
	}
	t.graves.push_back(g);
	toldOf(t);
	gone(t, id);
	if (t.people.empty()) lastGone(t, "");
}
void leave(Town& t, int id, int cause)
{
	const Person* p = t.person(id);
	if (!p) return;
	tell(t, Notice::Say, p->name, chainOf(t, cause).empty() ? "Packed, said goodbye and took the boat." : chainOf(t, cause)[0].text, -1, id);
	// Kin who stay behind have a letter at most.
	for (Person& q : t.people) { for (int* k : { &q.kin.mother, &q.kin.father, &q.kin.mate }) if (*k == id) *k = -1; std::erase(q.kin.children, id); }
	const std::string name = p->name;
	gone(t, id);
	++t.ending.left;
	if (t.people.empty()) lastGone(t, name);
}

Json livesWrite(const Town& t)
{
	Json people = Json::array(), households = Json::array(), graves = Json::array();
	for (const Person& p : t.people)
	{
		Json traits = Json::array();
		for (const std::string& s : p.traits) traits.push(s);
		people.push(Json::object().set("id", p.id).set("body", saved::list(std::array<float, 5>{ p.body.fed, p.body.watered, p.body.warm, p.body.rested, p.body.strength })).set("ill", saved::list(p.body.ill)).set("why", saved::list(p.body.why))
			.set("household", p.kin.household).set("mother", p.kin.mother).set("father", p.kin.father).set("mate", p.kin.mate).set("children", saved::list(p.kin.children)).set("stage", int(p.stage)).set("born", p.born).set("skill", saved::list(p.skill)).set("leaning", p.leaning).set("ate", p.body.ate).set("bowl", p.body.bowl).set("thin", p.body.thin).set("froze", saved::list(p.body.froze)).set("chilled", p.body.chilled).set("traits", traits));
	}
	for (const Household& h : t.households)
	{
		Json hidden = Json::object();
		for (const Amount& a : h.hidden) hidden.set(t.defs->goods[size_t(a.good)].id, a.n);
		households.push(Json::object().set("id", h.id).set("members", saved::list(h.members)).set("home", h.home).set("proud", h.proud).set("kin", saved::list(h.coalKin)).set("hidden", hidden).set("share", h.share).set("packs", h.packs));
	}
	for (const Grave& g : t.graves) graves.push(Json::object().set("id", g.id).set("person", g.person).set("name", g.name).set("born", g.born).set("died", g.died).set("why", g.why).set("stage", int(g.stage)).set("household", g.household).set("tile", g.tile).set("burnt", g.burnt).set("x", g.x).set("y", g.y));
	return Json::object().set("people", people).set("households", households).set("graves", graves);
}
void livesRead(Town& t, const Json& j)
{
	auto stage = [](const Json& q) { return Stage(std::clamp(q.whole(int(Stage::Grown)), 0, int(Stage::Old))); };
	for (const Json& q : j["people"].list)
	{
		Person* p = t.person(q["id"].whole(-1));
		if (!p) continue;
		std::array<float, 5> body{ 1, 1, 1, 1, 1 };
		saved::read(q["body"], body, 0, 1);
		p->body.fed = body[0]; p->body.watered = body[1]; p->body.warm = body[2]; p->body.rested = body[3]; p->body.strength = body[4];
		saved::read(q["ill"], p->body.ill, 0, 1); saved::read(q["why"], p->body.why, -1, float(1 << 24)); saved::read(q["skill"], p->skill, 0, 1);
		p->kin = { q["household"].whole(-1), q["mother"].whole(-1), q["father"].whole(-1), q["mate"].whole(-1), saved::ids(q["children"]) };
		p->stage = stage(q["stage"]); p->born = q["born"].number; p->leaning = std::clamp(q["leaning"].num(), -1.f, 1.f); p->body.ate = q["ate"].number; p->body.bowl = std::clamp(q["bowl"].num(1), 0.f, 1.f); p->body.thin = q["thin"].num(); saved::read(q["froze"], p->body.froze, 0, 24); p->body.chilled = q.has("chilled") ? q["chilled"].number : -1;
		p->traits.clear();
		for (const Json& s : q["traits"].list) p->traits.push_back(s.str());
	}
	t.households.clear(); t.graves.clear();
	for (const Json& q : j["households"].list)
	{
		Household h;
		h.id = saved::id(q["id"]); h.home = t.building(q["home"].whole(-1)) ? q["home"].whole() : -1; h.proud = q["proud"].yes(); h.coalKin = saved::ids(q["kin"]); h.hidden = {}; h.share = std::clamp(q["share"].num(1), 0.f, 2.f); h.packs = q["packs"].whole(-1);
		for (const auto& [id, n] : q["hidden"].fields) if (const int g = t.defs->good(id); g >= 0) h.hidden.push_back({ g, std::max(0.f, n.num()) });
		for (int m : saved::ids(q["members"])) if (const Person* p = t.person(m); p && p->kin.household == h.id) h.members.push_back(m);
		if (!h.members.empty()) t.households.push_back(std::move(h));
	}
	saved::order(t.households, t.nextId);
	for (Person& p : t.people) if (const Household* h = household(t, p.kin.household); !h) p.kin.household = -1;
	for (const Json& q : j["graves"].list)
		t.graves.push_back({ saved::id(q["id"]), q["person"].whole(-1), q["name"].str(), q["born"].number, q["died"].number, q["why"].whole(-1), stage(q["stage"]), q["household"].whole(-1), std::clamp(q["tile"].whole(-1), -1, MapSize * MapSize - 1), q["burnt"].yes(), std::clamp(q["x"].num(), 0.f, MapSize - .01f), std::clamp(q["y"].num(), 0.f, MapSize - .01f) });
	saved::order(t.graves, t.nextId);
}
}
