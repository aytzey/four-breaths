#include "Defs.h"
#include <algorithm>

namespace nefes
{
const char* const FolkIds[5] = { "kor", "akar", "kaya", "esin", "ortak" };
const char* const UnionIds[8] = { "", "buhar", "kortasi", "kivilcim", "bereket", "sis", "yanki", "dort" };
const char* const PropIds[PropCount] = { "sertlik", "esneklik", "agirlik", "sicaklik", "isilti", "tini", "koku", "oz" };
const char* const FormIds[9] = { "parca", "toz", "hamur", "sivi", "lif", "iplik", "yaprak", "govde", "akkor" };

Union unionOf(const Breath& b)
{
	std::array<int, 4> o{ 0, 1, 2, 3 };
	std::stable_sort(o.begin(), o.end(), [&](int x, int y) { return b[x] > b[y]; });
	if (b[o[3]] >= 2) return Union::Four;
	if (b[o[1]] < 2) return Union::None;
	switch (1 << o[0] | 1 << o[1])
	{
	case 1 | 2: return Union::Buhar;
	case 1 | 4: return Union::Kortasi;
	case 1 | 8: return Union::Kivilcim;
	case 2 | 4: return Union::Bereket;
	case 2 | 8: return Union::Sis;
	default: return Union::Yanki;
	}
}

template <size_t N> static int nameAt(const char* const (&names)[N], const std::string& id)
{
	for (size_t i = 0; i < N; ++i) if (id == names[i]) return int(i);
	return -1;
}

void Defs::add(const std::string& name, std::string_view source)
{
	std::string error;
	files.emplace_back(name, Json::parse(source, error));
	translate(name, files.back().second);
	if (!error.empty()) problems.push_back(name + ".json " + error);
}
const Json& Defs::file(std::string_view name) const
{
	static const Json Nothing;
	for (const auto& f : files) if (f.first == name) return f.second;
	return Nothing;
}
int Defs::good(std::string_view id) const { for (size_t i = 0; i < goods.size(); ++i) if (goods[i].id == id) return int(i); return -1; }
int Defs::building(std::string_view id) const { for (size_t i = 0; i < buildings.size(); ++i) if (buildings[i].id == id) return int(i); return -1; }
Folk Defs::folk(const std::string& id)
{
	const int i = id.empty() ? 4 : nameAt(FolkIds, id);
	if (i < 0) problems.push_back("no such folk: " + id);
	return Folk(i < 0 ? 4 : i);
}
Breath Defs::breath(const Json& j) const { return { j[size_t(0)].num(), j[1].num(), j[2].num(), j[3].num() }; }
std::vector<Amount> Defs::amounts(const Json& j)
{
	std::vector<Amount> all;
	for (const auto& [k, v] : j.fields)
	{
		const int g = good(k);
		if (g < 0) problems.push_back("no such good: " + k);
		else all.push_back({ g, v.num(1) });
	}
	return all;
}
void Defs::finish()
{
	for (const Json& j : file("goods").list)
	{
		Good g;
		g.id = j["id"].str(); g.name = j["name"].str(); g.note = j["note"].str(); g.folk = folk(j["folk"].str()); g.family = j["family"].str();
		if (j.has("form")) { const int f = nameAt(FormIds, j["form"].str()); if (f < 0) problems.push_back(g.id + ": no such form"); else g.form = Form(f); }
		for (size_t i = 0; i < PropCount; ++i) g.props[i] = j["props"][i].num();
		g.breath = breath(j["breath"]); g.value = j["value"].num(1); g.bench = j["bench"].yes(true);
		g.portions = j["portions"].num(); g.keeps = j["keeps"].num(); g.burns = j["burns"].num(); g.phase = j["phase"].whole();
		if (j.has("color")) g.color = uint32_t(std::strtoul(j["color"].str().c_str() + (j["color"].str()[0] == '#'), nullptr, 16));
		if (good(g.id) >= 0) problems.push_back("two goods are called " + g.id);
		goods.push_back(std::move(g));
	}
	for (const Json& j : file("buildings").list)
	{
		BuildingDef b;
		b.id = j["id"].str(); b.name = j["name"].str(); b.note = j["note"].str(); b.mesh = j.has("mesh") ? j["mesh"].str() : b.id; b.folk = folk(j["folk"].str()); b.kind = j["kind"].str();
		b.w = j["w"].whole(1); b.d = j["d"].whole(1); b.cost = amounts(j["cost"]); b.homes = j["homes"].whole(); b.jobs = j["jobs"].whole();
		for (const Json& r : j["recipes"].list) b.recipes.push_back({ r["id"].str(), r["name"].str(), amounts(r["in"]), amounts(r["out"]), r["hours"].num(4) });
		b.gives = breath(j["gives"]); b.reach = j["reach"].num(6); b.serves = j["serves"].str(); b.joy = j["joy"].num(); b.bond = j["bond"].whole(); b.shore = j["shore"].yes(); b.once = j["once"].yes(); b.outside = j["outside"].yes();
		if (j.has("wants")) { const int u = nameAt(UnionIds, j["wants"].str()); if (u < 0) problems.push_back(b.id + ": no such union"); else b.wants = Union(u); }
		b.phase = j["phase"].whole(); b.hearth = j["hearth"].yes(); b.beds = j["beds"].whole(); b.room = j["room"].whole(); b.hands = j["hands"].whole(); b.wear = j["wear"].num(.02f); b.burns = j["burns"].num(.5f); b.lee = j["lee"].num(1);
		for (const Json& s : j["stores"].list) { if (const int g = good(s.str()); g >= 0) b.stores.push_back(g); else problems.push_back("no such good: " + s.str()); }
		if (building(b.id) >= 0) problems.push_back("two buildings are called " + b.id);
		buildings.push_back(std::move(b));
	}
	for (const Json& j : file("callings").list)
	{
		CallingDef c;
		c.id = j["id"].str(); c.name = j["name"].str(); c.note = j["note"].str(); c.how = j["how"].str(); c.folk = folk(j["folk"].str()); c.shape = j["shape"].str();
		c.bond = j["bond"].num(); c.rest = j["rest"].num(60); c.reach = j["reach"].num(2); c.length = j["length"].num(24); c.cost = amounts(j["cost"]);
		if (c.shape != "spot" && c.shape != "line" && c.shape != "carry") problems.push_back(c.id + ": no such shape");
		callings.push_back(std::move(c));
	}
}
}
