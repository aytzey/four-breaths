#include "Town.h"
#include "Calling.h"
#include "Count.h"
#include "Hours.h"
#include "People.h"
#include "Save.h"
#include "Story.h"
#include <algorithm>

/** Town::save and load. Goods, buildings and everything else from the data files are written by their ids, so that a save outlives new data: what is gone from the files is left out, what is new starts as in a new town. */
namespace nefes
{
static const char* const Calm = "dort-nefes", *const Winter = "four-breaths";    // the first word of a save says of which game it is; neither opens the other as its own
constexpr int SaveVersion = 1;             // goes up when an older game would misunderstand what is written here
static Json list(const auto& numbers) { Json j = Json::array(); for (const auto& n : numbers) j.push(double(n)); return j; }
static void read(const Json& j, auto& numbers) { for (size_t i = 0; i < numbers.size() && i < j.size(); ++i) numbers[i] = std::decay_t<decltype(numbers[0])>(j[i].num()); }
static void read(const Json& j, auto& numbers, float most) { read(j, numbers); for (float& n : numbers) n = std::clamp(n, 0.f, most); }
/** In the order of their ids and each id once, as everybody expects them. */
static void order(auto& all, int& nextId)
{
	std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.id < b.id; });
	all.erase(std::unique(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.id == b.id; }), all.end());
	if (!all.empty()) nextId = std::max(nextId, all.back().id + 1);
}
static int idOf(const Json& j) { return saved::id(j["id"]); }
/** Somewhere in the valley. */
static float within(float tile) { return std::clamp(tile, .01f, MapSize - .01f); }
static uint32_t bits(const Json& j) { return uint32_t(std::clamp(j.number, 0., 4294967295.)); }
static Json marks(const auto& things, const std::vector<uint8_t>& on) { Json j = Json::object(); for (size_t i = 0; i < things.size(); ++i) j.set(things[i].id, int(on[i])); return j; }
/** What the save does not know keeps the mark it has. */
static void read(const Json& j, const auto& things, std::vector<uint8_t>& on) { for (size_t i = 0; i < things.size(); ++i) if (const Json& k = j[things[i].id]; k.kind != Json::Null) on[i] = uint8_t(k.whole()); }
static Json write(const Town& t, const std::vector<Amount>& all) { Json j = Json::array(); for (const Amount& a : all) j.push(Json::array().push(t.defs->goods[size_t(a.good)].id).push(a.n)); return j; }
static std::vector<Amount> amounts(const Defs& d, const Json& j) { std::vector<Amount> all; for (const Json& a : j.list) if (const int g = d.good(a[size_t(0)].str()); g >= 0) all.push_back({ g, a[1].num() }); return all; }

std::string Town::save() const
{
	Json j = Json::object();
	j.set("oyun", winter ? Winter : Calm).set("version", SaveVersion).set("seed", double(seed)).set("dice", double(dice.s)).set("day", day).set("next", nextId).set("chapter", chapter).set("festival", festival);
	j.set("bond", list(bond)).set("bondSeen", list(bondSeen)).set("source", list(source)).set("story", story);
	Json goods = Json::object(), heights = Json::array(), ways = Json::array(), houses = Json::array(), crowd = Json::array(), things = Json::array(), asked = Json::array(), post = Json::array();
	for (size_t i = 0; i < store.size(); ++i) goods.set(defs->goods[i].id, store[i]);
	for (int c : dug) heights.push(c).push(land.height[size_t(c)]);
	for (size_t i = 0; i < path.size(); ++i) if (path[i]) ways.push(int(i)).push(int(path[i]));
	j.set("store", goods).set("ground", heights).set("paths", ways);
	j.set("openBuildings", marks(defs->buildings, openBuildings)).set("builtBefore", marks(defs->buildings, builtBefore)).set("openTechniques", marks(craft->techniques, openTechniques)).set("openBlueprints", marks(craft->blueprints, openBlueprints));
	j.set("foundCompounds", marks(craft->compounds, foundCompounds)).set("foundTraits", marks(craft->traits, foundTraits)).set("seenGoods", marks(defs->goods, seenGoods));
	for (const Building& b : buildings)
	{
		const BuildingDef& d = def(b);
		houses.push(Json::object().set("id", b.id).set("def", d.id).set("x", b.x).set("y", b.y).set("turn", b.turn).set("height", b.height).set("built", b.built).set("done", b.done).set("busy", b.busy)
			.set("recipe", b.recipe >= 0 && b.recipe < int(d.recipes.size()) ? d.recipes[size_t(b.recipe)].id : "").set("rests", b.recipe < 0).set("pattern", b.pattern).set("tool", b.tool).set("show", b.show).set("work", b.work).set("power", b.power).set("people", list(b.people)).set("says", b.says));
	}
	for (const Person& p : people)
	{
		Json way = Json::array(), had = Json::array();
		for (size_t i = p.step; i < p.way.size(); ++i) way.push(p.way[i].x).push(p.way[i].y);
		for (const auto& need : p.had) for (int k : need) had.push(k > 0 ? Json(defs->goods[size_t(k - 1)].id) : Json(k));
		Json q = Json::object();
		q.set("id", p.id).set("name", p.name).set("nature", p.nature).set("folk", FolkIds[size_t(p.folk)]).set("look", p.look).set("caller", p.caller).set("breath", int(p.breath)).set("post", int(p.post)).set("elder", p.elder).set("home", p.home).set("job", p.job).set("friend", p.friendId).set("joy", p.joy).set("needs", list(p.needs));
		q.set("x", p.x).set("y", p.y).set("dir", p.dir).set("speed", p.speed).set("doing", int(p.doing)).set("inside", p.inside).set("carries", p.carries < 0 ? "" : defs->goods[size_t(p.carries)].id).set("thought", p.thought);
		q.set("errand", int(p.errand)).set("at", p.at).set("with", p.errand == Person::Gather && p.with >= 0 ? Json(defs->goods[size_t(p.with)].id) : Json(p.with)).set("until", p.until).set("face", p.face).set("way", way).set("treat", list(p.treat)).set("had", had);
		crowd.push(std::move(q));
	}
	for (const Item& i : items) things.push(craft->write(i, *defs).set("id", i.id).set("name", i.name).set("building", i.building).set("person", i.person).set("stock", i.stock));
	for (const Wish& w : wishes) asked.push(storyWrite(*this, w));
	for (const Letter& l : letters) post.push(Json::object().set("day", l.day).set("title", l.title).set("text", l.text));
	j.set("buildings", houses).set("people", crowd).set("items", things).set("wishes", asked).set("letters", post);
	j.set("visitor", Json::object().set("key", visitor.key).set("name", visitor.name).set("text", visitor.text).set("brings", write(*this, visitor.brings)).set("wants", write(*this, visitor.wants)).set("leaves", visitor.leaves).set("here", visitor.here));
	j.set("calling", callingWrite(*this));
	if (winter) j.set("life", hoursWrite(*this));
	return j.write();
}
bool Town::load(const Defs& d, const Craft& c, const std::string& text)
{
	std::string error;
	const Json j = Json::parse(text, error);
	const bool isWinter = j["oyun"].str() == Winter;
	if (!error.empty() || (!isWinter && j["oyun"].str() != Calm)) return false;
	Town t;
	// Whatever the save does not say is as in a new town.
	if (const Json& l = j["life"]; isWinter)
	{
		Folk f = Folk::Kor;
		for (int i = 0; i < 4; ++i) if (l["people"].str() == FolkIds[i]) f = Folk(i);
		t.start(d, c, bits(j["seed"]), f, l["landing"].whole(), l["hardness"].whole(1));
	}
	else t.start(d, c, bits(j["seed"]));
	const Building hearth = isWinter ? Building{} : t.buildings.at(0);
	t.lost = j["version"].whole() > SaveVersion;
	t.buildings.clear(); t.people.clear(); t.items.clear(); t.wishes.clear(); t.letters.clear(); t.notices.clear();
	std::fill(t.taken.begin(), t.taken.end(), -1);
	t.dice = Dice(bits(j["dice"])); t.day = std::clamp(j["day"].number, 0., 1e6); t.nextId = std::clamp(j["next"].whole(1), 1, saved::MostId); t.chapter = std::clamp(j["chapter"].whole(1), 1, 6); t.festival = j["festival"].str();
	if (j["story"].kind == Json::Object) t.story = j["story"];
	read(j["bond"], t.bond, 100); read(j["bondSeen"], t.bondSeen, 100); read(j["source"], t.source);
	for (size_t i = 0; i < d.goods.size(); ++i) t.store[i] = std::max(0.f, j["store"][d.goods[i].id].num());
	for (const auto& [id, n] : j["store"].fields) t.lost += n.num() >= 1 && d.good(id) < 0;
	for (size_t i = 0; i + 1 < j["ground"].size(); i += 2) if (const int k = j["ground"][i].whole(-1); k >= 0 && k < int(t.land.height.size())) t.land.height[size_t(k)] = std::clamp(j["ground"][i + 1].num(), -100.f, 1000.f), t.dug.push_back(k);
	std::sort(t.dug.begin(), t.dug.end());
	t.dug.erase(std::unique(t.dug.begin(), t.dug.end()), t.dug.end());
	for (size_t i = 0; i + 1 < j["paths"].size(); i += 2) if (const int k = j["paths"][i].whole(-1); k >= 0 && k < int(t.path.size())) t.path[size_t(k)] = uint8_t(std::clamp(j["paths"][i + 1].whole(), 0, 3));
	read(j["openBuildings"], d.buildings, t.openBuildings); read(j["builtBefore"], d.buildings, t.builtBefore); read(j["openTechniques"], c.techniques, t.openTechniques); read(j["openBlueprints"], c.blueprints, t.openBlueprints);
	read(j["foundCompounds"], c.compounds, t.foundCompounds); read(j["foundTraits"], c.traits, t.foundTraits); read(j["seenGoods"], d.goods, t.seenGoods);
	for (const Json& q : j["items"].list)
	{
		Item i = c.readItem(q, d);
		if (i.blueprint < 0) { ++t.lost; continue; }
		i.id = idOf(q); i.name = q["name"].str(); i.building = q["building"].whole(-1); i.person = q["person"].whole(-1); i.stock = std::max(0.f, q["stock"].num());
		t.items.push_back(std::move(i));
	}
	order(t.items, t.nextId);
	std::vector<Building> houses;
	for (const Json& q : j["buildings"].list)
	{
		Building b;
		b.id = idOf(q); b.def = d.building(q["def"].str()); b.x = std::clamp(q["x"].whole(), -1, MapSize); b.y = std::clamp(q["y"].whole(), -1, MapSize); b.turn = q["turn"].whole() & 3;
		if (b.def < 0) { ++t.lost; continue; }
		const BuildingDef& e = d.buildings[size_t(b.def)];
		const int x1 = b.x + width(e, b.turn), y1 = b.y + depth(e, b.turn);
		if (!Land::inside(b.x, b.y) || !Land::inside(x1 - 1, y1 - 1)) { ++t.lost; continue; }
		b.height = std::clamp(q["height"].num(), -100.f, 1000.f); b.built = std::clamp(q["built"].num(), 0.f, 1.f); b.done = q["done"].yes(); b.busy = q["busy"].yes();
		for (size_t i = 0; i < e.recipes.size(); ++i) if (e.recipes[i].id == q["recipe"].str()) b.recipe = int(i);
		if (q["rests"].yes()) b.recipe = -1;
		b.pattern = q["pattern"].whole(-1); b.tool = q["tool"].whole(-1); b.show = q["show"].whole(-1); b.work = std::clamp(q["work"].num(), 0.f, 1.f); b.power = std::clamp(q["power"].num(1), 0.f, 100.f); b.says = q["says"].str();
		for (int* i : { &b.pattern, &b.tool, &b.show }) if (*i >= 0 && !t.item(*i)) { if (i == &b.pattern) b.busy = false; *i = -1; }
		if (b.pattern < 0 && (b.recipe < 0 || e.recipes.empty())) b.busy = false;
		for (const Json& p : q["people"].list) b.people.push_back(p.whole());
		houses.push_back(std::move(b));
	}
	order(houses, t.nextId);
	if (!isWinter && std::none_of(houses.begin(), houses.end(), [&](const Building& b) { return b.def == hearth.def; })) { houses.insert(houses.begin(), hearth); houses[0].id = 0; ++t.lost; }      // it has always stood there
	for (Building& b : houses)
	{
		const int x1 = b.x + width(t.def(b), b.turn), y1 = b.y + depth(t.def(b), b.turn);
		bool free = true;
		for (int y = b.y; y < y1; ++y) for (int x = b.x; x < x1; ++x) free &= t.taken[Land::at(x, y)] < 0;
		if (!free) { ++t.lost; continue; }
		for (int y = b.y; y < y1; ++y) for (int x = b.x; x < x1; ++x) t.taken[Land::at(x, y)] = b.id;
		if (isWinter && t.def(b).id == "ocak") t.land.hearthX = b.x, t.land.hearthY = b.y;
		t.buildings.push_back(std::move(b));
	}
	for (const Json& q : j["people"].list)
	{
		Person p;
		p.id = idOf(q); p.name = q["name"].str(); p.nature = q["nature"].str(); p.look = std::clamp(q["look"].whole(), 0, 15); p.elder = q["elder"].str(); p.friendId = q["friend"].whole(-1); p.joy = std::clamp(q["joy"].num(50), 0.f, 100.f);
		for (int f = 0; f < 4; ++f) if (q["folk"].str() == FolkIds[f]) p.folk = Folk(f);
		p.home = q["home"].whole(-1); p.job = q["job"].whole(-1);
		read(q["needs"], p.needs, 1); read(q["treat"], p.treat, 10);
		p.x = within(q["x"].num(64)); p.y = within(q["y"].num(69)); p.dir = q["dir"].num(); p.speed = std::clamp(q["speed"].num(), 0.f, 10.f); p.doing = Doing(std::clamp(q["doing"].whole(), 0, int(Doing::Cagiriyor))); p.inside = q["inside"].yes(); p.carries = d.good(q["carries"].str()); p.thought = q["thought"].str();
		p.errand = Person::Errand(std::clamp(q["errand"].whole(), 0, int(Person::Call))); p.at = q["at"].whole(-1); p.with = q["with"].kind == Json::String ? d.good(q["with"].str()) : q["with"].whole(-1); p.until = q["until"].number; p.face = q["face"].num();
		for (size_t i = 0; i + 1 < q["way"].size(); i += 2) p.way.push_back({ within(q["way"][i].num()), within(q["way"][i + 1].num()) });
		for (size_t i = 0; i < 18 && i < q["had"].size(); ++i) p.had[i / 3][i % 3] = q["had"][i].kind == Json::String ? d.good(q["had"][i].str()) + 1 : std::min(0, q["had"][i].whole());
		if (p.errand == Person::Gather && p.with >= int(d.goods.size())) p.with = -1;
		p.caller = q["caller"].yes(p.elder.empty() && callingBorn(t, p));
		p.breath = Folk(std::clamp(q["breath"].whole(int(Folk::Ortak)), 0, int(Folk::Ortak))); p.post = Post(std::clamp(q["post"].whole(), 0, int(Post::Count) - 1));
		t.people.push_back(std::move(p));
	}
	if (t.people.empty() && !isWinter) return false;                       // nobody ever leaves the calm town: this is the rest of one
	order(t.people, t.nextId);
	for (Building& b : t.buildings) b.people.erase(std::remove_if(b.people.begin(), b.people.end(), [&](int id) { const Person* p = t.person(id); return !p || (p->home != b.id && p->job != b.id); }), b.people.end());
	for (Person& p : t.people) for (int* at : { &p.home, &p.job }) if (const Building* b = t.building(*at); !b || std::find(b->people.begin(), b->people.end(), p.id) == b->people.end()) *at = -1;
	for (const Json& w : j["wishes"].list) t.wishes.push_back(storyRead(t, w));
	for (const Json& l : j["letters"].list) t.letters.push_back({ l["day"].whole(), l["title"].str(), l["text"].str() });
	const Json& v = j["visitor"];
	t.visitor = { v["key"].str(), v["name"].str(), v["text"].str(), amounts(d, v["brings"]), amounts(d, v["wants"]), v["leaves"].num(), v["here"].yes() };
	callingRead(t, j["calling"]);
	if (isWinter) hoursRead(t, j["life"]), t.reckoning = countNow(t, t.customs);      // start() above has counted for a new town
	townWake(t);
	t.version = version + 1;                                               // the views have to look again
	*this = std::move(t);
	return true;
}
}
