#include "Because.h"
#include "Save.h"
#include <algorithm>
#include <cmath>

namespace nefes
{
const Cause* causeAt(const Town& t, int id)
{
	const auto c = std::lower_bound(t.causes.begin(), t.causes.end(), id, [](const Cause& a, int i) { return a.id < i; });
	return c != t.causes.end() && c->id == id ? &*c : nullptr;
}
static const Json& entry(const Town& t, const std::string& key)
{
	static const Json Nothing;
	for (const Json& j : t.defs->file("causes")["causes"].list) if (j["key"].str() == key) return j;
	return Nothing;
}
int because(Town& t, Cause c)
{
	for (auto k = t.causes.rbegin(); k != t.causes.rend() && t.day - k->day < 1; ++k)
		if (k->key == c.key && k->person == c.person && k->building == c.building && k->yard == c.yard && k->good == c.good) { k->much = std::max(k->much, c.much); return k->id; }
	if (!causeAt(t, c.because)) c.because = -1;
	c.id = t.nextCause++; c.day = t.day; c.ours = entry(t, c.key)["ours"].yes();
	if (c.x < 0)
	{
		if (const Person* p = t.person(c.person)) c.x = p->x, c.y = p->y;
		else if (const Building* b = t.building(c.building)) c.x = b->x + .5f * float(Town::width(t.def(*b), b->turn)), c.y = b->y + .5f * float(Town::depth(t.def(*b), b->turn));
		else if (const Yard* y = t.yard(c.yard); y && !y->tiles.empty()) c.x = float(y->tiles[y->tiles.size() / 2] % MapSize) + .5f, c.y = float(y->tiles[y->tiles.size() / 2] / MapSize) + .5f;
	}
	t.causes.push_back(std::move(c));
	return t.causes.back().id;
}
/** "the lower field", "Korrin's house", "the Storehouse" */
static std::string whereabouts(const Town& t, const Cause& c)
{
	if (const Yard* y = t.yard(c.yard); y && !y->name.empty()) return tr("the {0}", y->name);
	const Building* b = t.building(c.building);
	if (!b) return tr("a place that is gone");
	if (t.def(*b).beds > 0) for (int id : b->people) if (const Person* p = t.person(id); p && p->home == b->id && p->stage != Stage::Child && p->stage != Stage::New) return tr("{0}'s house", p->name);
	return tr("the {0}", t.def(*b).name);
}
std::string causeSays(const Town& t, const Cause& c, bool same)
{
	const Json& e = entry(t, c.key);
	std::string s = same && e.has("then") ? e["then"].str() : e["says"].str();
	if (s.empty()) return c.key;
	std::string who = tr("Somebody");
	if (const Person* p = t.person(c.person)) who = p->name;
	else for (const Grave& g : t.graves) if (c.person >= 0 && g.person == c.person) who = g.name;
	std::string good = c.good >= 0 && c.good < int(t.defs->goods.size()) ? t.defs->goods[size_t(c.good)].name : tr("something");
	const std::pair<const char*, std::string> words[] = { { "ad", who }, { "yer", whereabouts(t, c) }, { "mal", lowered(good) }, { "n", std::to_string(int(std::lround(c.much))) }, { "since", tr(c.much < .7f ? "for hours" : c.much < 1.6f ? "for a day and a night" : "for days") } };      // {since}: `much` is the time in days
	for (const auto& [mark, word] : words) setIn(s, mark, word);
	return raised(s);
}
std::vector<Part> chainOf(const Town& t, int id)
{
	std::vector<Part> all;
	int who = -1;
	for (const Cause* c = causeAt(t, id); c; who = c->person, c = causeAt(t, c->because))      // a cause is always older than what it brings about: this ends
		all.push_back({ causeSays(t, *c, c->person >= 0 && c->person == who), c->much, c->id, c->x, c->y, entry(t, c->key)["would"].str() });
	return all;
}
void causesKeep(Town& t)
{
	std::vector<uint8_t> keep(t.causes.size(), 0);
	auto need = [&](int id) { for (const Cause* c = causeAt(t, id); c && !keep[size_t(c - t.causes.data())]; c = causeAt(t, c->because)) keep[size_t(c - t.causes.data())] = 1; };
	for (const Cause& c : t.causes) if (t.day - c.day < 2) need(c.id);
	for (const Person& p : t.people) { for (int i : p.body.why) need(i); need(p.task.cause); }
	for (const FireAt& f : t.fires) need(f.why);
	for (const Yard& y : t.yards) need(y.why);
	for (const Household& h : t.households) need(h.packs);
	for (const Grave& g : t.graves) need(g.why);
	for (const Opinion& o : t.opinions) need(o.cause);
	size_t n = 0;
	for (size_t i = 0; i < t.causes.size(); ++i) if (keep[i]) { if (n != i) t.causes[n] = std::move(t.causes[i]); ++n; }
	t.causes.resize(n);
}
Json causesWrite(const Town& t)
{
	Json all = Json::array();
	for (const Cause& c : t.causes)
	{
		Json j = Json::object().set("id", c.id).set("key", c.key).set("day", c.day).set("x", c.x).set("y", c.y);
		for (const auto& [name, id] : { std::pair("person", c.person), { "building", c.building }, { "yard", c.yard }, { "because", c.because } }) if (id >= 0) j.set(name, id);
		if (c.good >= 0) j.set("good", t.defs->goods[size_t(c.good)].id);
		if (c.much != 0) j.set("much", c.much);
		if (c.ours) j.set("ours", true);
		all.push(std::move(j));
	}
	return Json::object().set("next", t.nextCause).set("all", all);
}
void causesRead(Town& t, const Json& j)
{
	t.causes.clear();
	for (const Json& q : j["all"].list)
	{
		Cause c;
		c.id = saved::id(q["id"]); c.key = q["key"].str(); c.day = q["day"].number; c.x = q["x"].num(-1); c.y = q["y"].num(-1); c.much = q["much"].num(); c.ours = q["ours"].yes();
		c.person = q["person"].whole(-1); c.building = q["building"].whole(-1); c.yard = q["yard"].whole(-1); c.because = q["because"].whole(-1); c.good = q.has("good") ? t.defs->good(q["good"].str()) : -1;
		if (c.because >= c.id) c.because = -1;
		t.causes.push_back(std::move(c));
	}
	t.nextCause = std::max(1, j["next"].whole(1));
	saved::order(t.causes, t.nextCause);
}
}
