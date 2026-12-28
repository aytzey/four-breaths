#include "Customs.h"
#include "Because.h"
#include "Goods.h"
#include "Lives.h"
#include "People.h"
#include "Save.h"
#include "Story.h"
#include <algorithm>
#include <cmath>

namespace nefes
{
const Json& rule(const Town& t, const char* name) { return t.defs->file("peoples")["peoples"][FolkIds[size_t(t.folk)]]["rules"][name]; }
static float yearDay(double day) { return float(std::fmod(day, 20.)); }

// ---- asked for all the time: nothing here looks into a file

/** 1 in the middle of winter, -1 in that of summer. */
static float dark(double day) { return std::cos((yearDay(day) - 17.5f) / 20 * 6.2832f); }
float firstLight(double day) { return 6.5f + dark(day); }
float workHours(double day) { return 11.75f - 2.75f * dark(day); }
bool workTime(const Town& t, const Person& p)
{
	if (p.stage == Stage::New) return false;
	const float from = firstLight(t.day), dusk = from + workHours(t.day), h = t.hour() + float(p.id * 37 % 64) / 64 - .5f;      // not everybody at once
	return h >= from && (h < dusk || (h < dusk + 2 && t.fields.light[Land::at(int(p.x), int(p.y))] > .3f));
}
float rationOf(const Town&, const Person& p, const Customs& so)
{
	static constexpr float ByRation[3] = { 2, 1.5f, 1 };
	const bool small = p.stage == Stage::New || p.stage == Stage::Child, works = p.stage == Stage::Young || p.stage == Stage::Grown;
	int r = so.ration;
	if (r > 0) r += so.first == 1 ? -int(small) : so.first == 2 ? works ? -1 : 1 : 0;
	return ByRation[std::clamp(r, 0, 2)] * (small ? .5f : p.stage == Stage::Old ? .75f : 1);
}
static bool lived(const Town& t, const Building& b) { return b.done && t.def(b).hearth && t.def(b).beds > 0 && std::any_of(t.households.begin(), t.households.end(), [&](const Household& h) { return h.home == b.id; }); }
static const Building* commonHearth(const Town& t) { for (const Building& b : t.buildings) if (b.done && t.def(b).id == "ocak") return &b; return nullptr; }
/** Which house sleeps where when this many hearths burn. Every second one: two and two, the nearest together, coal-kin rather than others; they go where there are more beds. */
static std::vector<std::pair<int, int>> nights(const Town& t, int hearths)
{
	std::vector<std::pair<int, int>> all;
	std::vector<const Building*> homes;
	for (const Building& b : t.buildings) if (lived(t, b)) homes.push_back(&b);
	const Building* common = hearths == 2 ? commonHearth(t) : nullptr;
	for (size_t i = 0; i < homes.size(); ++i)
	{
		const Building* a = homes[i];
		if (!a) continue;
		all.push_back({ a->id, common ? common->id : a->id });
		if (hearths != 1) continue;
		size_t best = 0;
		float near = 16;                                                       // tiles; nobody carries the children further than that
		for (size_t k = i + 1; k < homes.size(); ++k)
		{
			if (!homes[k]) continue;
			float d = std::hypot(float(homes[k]->x - a->x), float(homes[k]->y - a->y));
			for (const Household& h : t.households) if (h.home == a->id) for (const Household& g : t.households) if (g.home == homes[k]->id && std::find(h.coalKin.begin(), h.coalKin.end(), g.id) != h.coalKin.end()) d *= .5f;
			if (d < near) near = d, best = k;
		}
		if (!best) continue;
		const Building* b = homes[best];
		const int to = t.def(*b).beds > t.def(*a).beds ? b->id : a->id;
		all.back().second = to; all.push_back({ b->id, to });
		homes[best] = nullptr;
	}
	return all;
}
void settleNights(Town& t)
{
	for (Building& b : t.buildings) b.night = -1;
	if (t.customs.hearths) for (const auto& [from, to] : nights(t, t.customs.hearths)) t.building(from)->night = to;
}
int nightHome(const Town& t, const Building& b) { const Building* n = t.building(b.night); return n && n->done ? n->id : b.id; }
bool keptAtNight(const Town& t, const Building& b, const Customs& so)
{
	const BuildingDef& d = t.def(b);
	if (!b.done || !d.hearth) return false;
	if (d.id == "ocak") return true;
	if (d.beds <= 0) return false;                                             // workshops and the oven are lit anew in the morning
	if (d.kind != "ev") return b.hands > 0;                                    // the sick room, when somebody is to be there
	if (!lived(t, b)) return false;
	if (so.hearths == t.customs.hearths) return nightHome(t, b) == b.id;
	const auto all = nights(t, so.hearths);
	return std::find(all.begin(), all.end(), std::pair(b.id, b.id)) != all.end();
}

// ---- trust and the two sides

void trust(Town& t, float much, const std::string& text, int cause)
{
	t.trust = std::clamp(t.trust + much, 0.f, 100.f);
	for (Opinion& o : t.opinions) if (o.text == text && t.day - o.day < 1.5) { o.day = t.day; o.much += much; if (cause >= 0) o.cause = cause; return; }      // day after day the same: one line that grows
	t.opinions.push_back({ t.day, much, text, cause });
	if (t.opinions.size() > 60) t.opinions.erase(t.opinions.begin());
}
static bool asked(const Person& p) { return p.stage != Stage::New && p.stage != Stage::Child; }
/** Above 0 an order saves something, which pleases the ash side; below 0 it is for the flame side. */
static float saving(const Customs& from, const Customs& to)
{
	return float(to.ration - from.ration) + float(to.grey - from.grey) + float(to.hearths - from.hearths) + .5f * float(to.watch - from.watch) + .5f * float(to.spring - from.spring);
}
static bool grumbles(const Person& p, float saves) { return asked(p) && p.leaning * saves > .35f; }
/** The last cause of this kind that somebody wrote down, or -1. */
static int newest(const Town& t, const char* key) { for (size_t i = t.causes.size(); i-- > 0;) if (t.causes[i].key == key) return t.causes[i].id; return -1; }
/** When an order goes wrong, those who were against it do not forget: 1, up to `wrong` of the rule when all were. */
static float held(const Town& t, int cause)
{
	static constexpr std::pair<const char*, float> Orders[] = { { "bowls_thin", 1.f }, { "gray_bread", 1.f }, { "every_second", 1.f }, { "one_hearth", 1.f }, { "dead_wait", 1.f }, { "bowls_full", -1.f }, { "hearths_many", -1.f }, { "watch_off", -1.f }, { "watch_half", -1.f } };
	for (const Cause* c = causeAt(t, cause); c; c = causeAt(t, c->because))
		for (const auto& [key, saves] : Orders)
			if (c->key == key)
			{
				float n = 0, against = 0;
				for (const Person& p : t.people) if (asked(p)) ++n, against += grumbles(p, saves);
				return 1 + std::max(0.f, rule(t, "sides")["wrong"].num(1) - 1) * against / std::max(1.f, n);
			}
	return 1;
}
/** Where trust is low, a tenth of what each house gets never reaches the table. It comes back when people trust again, or when somebody finds it. */
static void unhide(Town& t, Household& h)
{
	const Building* b = t.building(h.home);
	const Spot m = b ? middle(t, *b) : Spot{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f };
	for (const Amount& a : h.hidden) put(t, a.good, a.n, m, b && b->done ? b->id : -1, .8f);
	h.hidden.clear();
}
static void hide(Town& t)
{
	for (Household& h : t.households)
	{
		const Building* b = t.building(h.home);
		if (t.trust > 45 && !h.hidden.empty()) unhide(t, h);
		if (t.trust >= 40 || !b) continue;
		float want = 0;
		for (int m : h.members) if (const Person* p = t.person(m)) want += .1f * rationOf(t, *p, t.customs);
		const Pile* best = nullptr;
		float near = 1e9f;
		for (const Pile& p : t.piles) if (portions(t, p.good) > 0 && t.defs->goods[size_t(p.good)].id != "su" && (p.n - promised(t, p.id)) * portions(t, p.good) > want) if (const float d = std::hypot(p.x - float(b->x), p.y - float(b->y)); d < near) near = d, best = &p;
		if (!best) continue;
		const Load l = take(t, best->id, want / portions(t, best->good));
		const auto same = std::find_if(h.hidden.begin(), h.hidden.end(), [&](const Amount& a) { return a.good == l.good; });
		if (same == h.hidden.end()) h.hidden.push_back({ l.good, l.n }); else same->n += l.n;
	}
}
void hiddenFound(Town& t, int person)
{
	const Person* p = t.person(person);
	Household* h = p ? household(t, p->kin.household) : nullptr;
	if (!h || h->hidden.empty()) return;
	float loads = 0;
	for (const Amount& a : h->hidden) loads += a.n;
	const int why = because(t, { .key = "hid", .building = h->home, .much = loads, .because = newest(t, "trust_gone") });
	unhide(t, *h);
	trust(t, -1, "Food was hidden.", why);
	static const char* const More[3] = { "", " It was more than the Tally knew of.", " They'd been saving for a winter of their own." };
	tell(t, Notice::Say, "Under a bed", causeSays(t, *causeAt(t, why)) + tr(More[Dice(t.seed * 2654435761u ^ uint32_t(p->id) * 40503u ^ uint32_t(t.day) * 69069u).below(3)]), h->home);
}
/** Of all who were here, the part that has died within so many days, the old ones left out. A tenth is bad luck. */
static float lostWithin(const Town& t, double days)
{
	const float n = float(std::count_if(t.graves.begin(), t.graves.end(), [&](const Grave& g) { const Cause* c = causeAt(t, g.why); return t.day - g.died < days && !(c && c->key == "died_old"); }));
	return n / std::max(1.f, n + float(t.people.size()));
}
void customsMorning(Town& t)
{
	const float year = yearDay(t.day), n = std::max(1.f, float(t.people.size())), lately = lostWithin(t, 3);
	const float each = 100 * (1 - lately) / n * std::clamp((lately - .1f) / .3f, 0.f, 1.f);      // of the dead: half the town within days, half the trust, whatever they died of
	bool quiet = std::none_of(t.people.begin(), t.people.end(), [&](const Person& p) { return p.body.chilled >= 0 && t.day - p.body.chilled > .4; });      // still cold from yesterday evening
	// The dead of yesterday, and those who should have had their fire by now.
	for (const Grave& g : t.graves)
	{
		const double ago = t.day - g.died;
		quiet = quiet && ago > 3;
		const bool waits = t.customs.spring && year >= 15;
		if (ago < 1 && waits && !g.burnt) trust(t, -2, "The dead wait for spring.", because(t, { .key = "dead_wait" }));
		// Two days for the wood and the way; whoever died in a winter with that order, from spring on.
		const double due = t.customs.spring && yearDay(g.died) >= 15 ? g.died - yearDay(g.died) + 22 : g.died + 2;
		if (!g.burnt && t.day >= due && t.day < due + 1) trust(t, -6, tr("{0} is still waiting for a last fire.", g.name), g.why);
		if (ago >= 1) continue;
		const Cause* first = causeAt(t, g.why);
		const bool child = g.stage == Stage::Child || g.stage == Stage::New;
		if (first && first->key == "died_hunger" && child) continue;           // Lives says that one at once
		const Cause* ours = first;
		while (ours && !ours->ours) ours = causeAt(t, ours->because);
		const float much = ours ? 3 * held(t, g.why) : 0;
		if (each > much && !(first && first->key == "died_old")) trust(t, -each, "Too many of us died within days.", g.why);
		else if (ours) trust(t, -much, tr("{0} didn't have to die.", g.name), g.why);
	}
	// A full bowl and a warm bed.
	for (const auto& [ill, text] : { std::pair(Ill::Hunger, "Some went to bed hungry."), { Ill::Cold, "Some went to bed cold." } })
	{
		float many = 0, worst = 0;
		int why = -1;
		for (const Person& p : t.people) if (const float w = p.body.ill[size_t(ill)]; w > .3f) { ++many; if (w > worst) worst = w, why = p.body.why[size_t(ill)]; }
		// What everybody heard at the Tally wears trust down slowly, and the slower the less of it there is.
		const bool agreed = ill == Ill::Hunger && t.customs.ration > 0 && t.customs.ration <= (t.word.ration >= 0 ? t.word.ration : t.word.kept);
		if (many > 0) trust(t, -(agreed ? std::min(1.f, t.trust / 60) : 3) * many / n * held(t, why), text, why), quiet = false;
	}
	if (quiet && t.trust < 75) trust(t, .5f, "Nobody went to bed cold or hungry.");
	// Kept through a bad week; and until spring, as it was agreed at the Tally.
	Word& w = t.word;
	const bool promised = w.ration >= 0;
	if (int(t.day) % 5 == 0 && t.customs.ration > 0 && t.day - w.since >= 5 && (!promised || t.customs.ration <= w.ration)) trust(t, 2, promised || t.customs.ration == w.kept ? "The bowls stayed as agreed through a lean week." : "The bowls stayed the same through a lean week.");
	if (promised && t.day >= w.until)
	{
		if (!w.broken) w.kept = w.ration;
		if (!w.broken && lostWithin(t, 8) <= .1f) trust(t, 3, "The Tally was right.");
		w.ration = -1; w.broken = 0;
	}
	if (year >= 15 && year < 16) w.there = int(t.people.size());
	if (t.day >= 20 && year < 1)
	{
		// Whoever was brought through the winter remembers it; one in five who wasn't, and there is nothing to be glad of.
		const long lost = std::max(long(w.there) - long(t.people.size()), long(std::count_if(t.graves.begin(), t.graves.end(), [&](const Grave& g) { return t.day - g.died < 5 + year; })));
		const std::string text = lost == 0 ? tr("Nobody was missing.") : lost >= .2f * (n + float(lost)) ? tr("It didn't take long.") : raised(tr(lost == 1 ? "{0} of us was missing." : "{0} of us were missing.", inWords(size_t(lost))));
		tell(t, Notice::Festival, "The thaw", tr("We counted ourselves.") + " " + text);
		if (const float much = std::min(15 * (1 - 5 * float(lost) / (n + float(lost))), 75 - t.trust); much > 0) trust(t, much, tr("We counted ourselves at the thaw.") + " " + text);
	}
	if (t.trust < 40)
	{
		int why = -1;
		for (const char* key : { "promise_broken", "dead_wait", "children_last", "grief" }) why = std::max(why, newest(t, key));
		because(t, { .key = "trust_gone", .because = why });
	}
	hide(t);
	// Whoever is hungry or cold as a child leans to the ash side for good.
	for (Person& p : t.people) if (!asked(p) || p.stage == Stage::Young) p.leaning = std::max(-1.f, p.leaning - .1f * (p.body.ill[size_t(Ill::Hunger)] + p.body.ill[size_t(Ill::Cold)]));
}

// ---- orders

std::string customsDecide(Town& t, const Customs& to)
{
	const Customs so{ std::clamp(to.ration, 0, 2), to.grey, std::clamp(to.first, 0, 2), std::clamp(to.hearths, 0, 2), std::clamp(to.watch, 0, 2), to.spring };
	if (so.hearths == 2 && !commonHearth(t)) return "There's no Common Hearth yet.";
	// shortcut: at once, as the Emberfolk do it; what "order" in peoples.json says of the others, when their turn comes.
	t.decided.clear();                                                         // what does not hold yet can be taken back without a word: only what comes to be costs something
	if (so == t.customs) return "";
	Decided d{ so, t.day, {} };
	for (const Person& p : t.people) if (grumbles(p, saving(t.customs, so))) d.against.push_back(p.id);
	t.decided.push_back(d);
	return "";
}
static void hold(Town& t, const Customs& to)
{
	const Customs was = t.customs;
	t.customs = to;
	if (to.ration != was.ration)
	{
		Word& w = t.word;
		if (to.ration > was.ration) trust(t, -4.f * float(to.ration - was.ration), "The bowls got smaller.");
		if (w.ration >= 0 && t.day < w.until && to.ration > std::max(w.ration, was.ration)) trust(t, rule(t, "promise")[w.broken++ ? "again" : "trust"].num(), "The rations were changed after the Tally.", because(t, { .key = "promise_broken" }));
		w.since = t.day;
	}
	// What pleases the one side annoys the other; the town as a whole leans a little one way.
	const float saves = std::clamp(saving(was, to), -1.f, 1.f);
	float n = 0, lean = 0;
	for (const Person& p : t.people) if (asked(p)) ++n, lean += p.leaning;
	const float much = -rule(t, "sides")["trust"].num() * saves * lean / std::max(1.f, n);
	if (std::fabs(much) >= .2f) trust(t, much, saves * much > 0 ? much > 0 ? "The ash side nodded." : "The ash side grumbled." : much > 0 ? "The flame side nodded." : "The flame side grumbled.");
	if (to.hearths != was.hearths) settleNights(t);
}
void customsStart(Town&) {}
void customsHour(Town& t)
{
	for (size_t i = 0; i < t.decided.size();)
	{
		if (t.decided[i].from > t.day) { ++i; continue; }
		const Customs to = t.decided[i].to;
		t.decided.erase(t.decided.begin() + long(i));
		hold(t, to);
	}
	const int h = int(t.hour() + .01f);
	if (h == 15) settleNights(t);
	ritesHour(t);
}

// ---- the save

static Json write(const Customs& c) { return Json::object().set("ration", c.ration).set("grey", c.grey).set("first", c.first).set("hearths", c.hearths).set("watch", c.watch).set("spring", c.spring); }
static Customs customsOf(const Json& j) { return { std::clamp(j["ration"].whole(), 0, 2), j["grey"].yes(), std::clamp(j["first"].whole(1), 0, 2), std::clamp(j["hearths"].whole(), 0, 2), std::clamp(j["watch"].whole(1), 0, 2), j["spring"].yes() }; }
Json customsWrite(const Town& t)
{
	Json decided = Json::array(), requests = Json::array(), opinions = Json::array(), night = Json::array();
	for (const Decided& d : t.decided) decided.push(Json::object().set("to", write(d.to)).set("from", d.from).set("against", saved::list(d.against)));
	for (const Request& r : t.requests) requests.push(Json::object().set("id", r.id).set("kind", r.kind).set("title", r.title).set("text", r.text).set("person", r.person).set("household", r.household).set("until", r.until));
	for (const Opinion& o : t.opinions) opinions.push(Json::object().set("day", o.day).set("much", o.much).set("text", o.text).set("cause", o.cause));
	for (const Building& b : t.buildings) if (b.night >= 0) night.push(Json::array().push(b.id).push(b.night));
	const Word& w = t.word;
	return Json::object().set("now", write(t.customs)).set("decided", decided).set("requests", requests).set("trust", t.trust).set("opinions", opinions).set("night", night).set("rites", ritesWrite(t))
		.set("word", Json::object().set("since", w.since).set("ration", w.ration).set("until", w.until).set("broken", w.broken).set("kept", w.kept).set("there", w.there).set("woodTold", w.woodTold).set("foodTold", w.foodTold).set("coldTold", w.coldTold).set("coldWhy", w.coldWhy).set("hauled", w.hauled));
}
void customsRead(Town& t, const Json& j)
{
	t.customs = customsOf(j["now"]); t.trust = std::clamp(j["trust"].num(60), 0.f, 100.f);
	t.decided.clear(); t.requests.clear(); t.opinions.clear();
	for (const Json& q : j["decided"].list) t.decided.push_back({ customsOf(q["to"]), q["from"].number, saved::ids(q["against"]) });
	for (const Json& q : j["requests"].list) t.requests.push_back({ saved::id(q["id"]), q["kind"].str(), q["title"].str(), q["text"].str(), q["person"].whole(-1), q["household"].whole(-1), q["until"].number });
	for (const Json& q : j["opinions"].list) t.opinions.push_back({ q["day"].number, q["much"].num(), q["text"].str(), q["cause"].whole(-1) });
	for (const Json& q : j["night"].list) if (Building* b = t.building(q[size_t(0)].whole(-1))) b->night = q[1].whole(-1);
	const Json& w = j["word"];
	t.word = { w["since"].number, std::clamp(w["ration"].whole(-1), -1, 2), w["until"].number, std::max(0, w["broken"].whole()), std::clamp(w["kept"].whole(), 0, 2), std::max(0, w["there"].whole()), w["woodTold"].number, w["foodTold"].number, w["coldTold"].yes(), w["coldWhy"].yes(), std::max(0.f, w["hauled"].num()) };
	saved::order(t.requests, t.nextId);
	ritesRead(t, j["rites"]);
}
}
