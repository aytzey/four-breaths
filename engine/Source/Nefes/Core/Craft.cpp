#include "Craft.h"
#include <algorithm>
#include <bit>
#include <cmath>

namespace nefes
{
const char* const FamilyIds[12] = { "tas", "maden", "kil", "cam", "ahsap", "lif", "post", "bitki", "recine", "su", "tuz", "yiyecek" };
const char* const MarkIds[22] = { "catlak", "pismis", "sirli", "isli", "donmus", "sarkili", "boyali", "oyma", "dokuma", "mayali", "suverilmis", "menevis", "katli", "ciyli", "damitik", "yanik", "dikisli", "egrilmis", "kivilcimli", "nefesli", "kece", "called" };
static const char* const QualityNames[PropCount] = { "hardness", "flex", "weight", "warmth", "shine", "tone", "scent", "essence" };
static const char* const FamilyNames[12] = { "stone", "metal", "clay", "glass", "wood", "fiber", "bone or hide", "leaf or flower", "resin", "water", "salt", "food" };
static const char* const FormNames[9] = { "a piece", "powder", "a paste", "a liquid", "fiber", "thread", "a sheet", "a body", "molten" };
constexpr int Tas = 0, Maden = 1, Kil = 2, Cam = 3, Ahsap = 4, Su = 9;
constexpr float Raw = 52, Nameless = 70;                       // the best that untouched goods and matter without a name can fit: masterpieces are made of named ones
constexpr float Room = 24, NamedRoom = 32;                       // how much quality matter can hold; a named matter is in harmony and holds more
constexpr float Glows = 7, Flows = 6;                          // matter glows above the first and stays molten above the second

const char* gradeOf(float q) { return q < 40 ? "apprentice's work" : q < 65 ? "journeyman's work" : q < 88 ? "master's work" : "masterpiece"; }

// ---- words

static std::vector<std::string> words(const std::string& s, const char* between = " ")
{
	std::vector<std::string> all;
	for (size_t at = 0; at < s.size();)
	{
		const size_t end = std::min(s.find_first_of(between, at), s.size());
		if (end > at) all.push_back(s.substr(at, end - at));
		at = end + 1;
	}
	return all;
}
/** Whether two names say a word twice: "Sunny" and "Sun", "Glazed" and "Salt Glaze", "Emberstone" and "Root Stone". */
static bool echoes(std::string a, std::string b)
{
	for (std::string* s : { &a, &b }) for (char& c : *s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
	for (const std::string& v : words(a, " -")) for (const std::string& w : words(b, " -"))
	{
		const std::string &x = v.size() < w.size() ? v : w, &y = v.size() < w.size() ? w : v;
		if (x.size() > 2 && (y.starts_with(x) || y.ends_with(x) || (x.size() > 3 && y.starts_with(x.substr(0, 4))))) return true;
	}
	return false;
}
constexpr size_t MostWords = 5, MostLetters = 36;               // of a name
/** "Hammered" + "Copper". */
static std::string worked(const std::string& done, std::string base)
{
	if (words(base).size() >= MostWords) base = tr("{0} Blend", base.substr(0, base.find(tr(" and "))));
	return echoes(done, base) ? base : done + " " + base;
}
/** "a piece, a sheet or a body", by bits. */
static std::string anyForm(uint32_t forms)
{
	std::string s;
	for (int f = 0; f < 9; ++f) if (forms >> f & 1) s += (s.empty() ? "" : forms >> (f + 1) ? ", " : tr(" or ")) + tr(FormNames[f]);
	return s;
}

// ---- reading the data

template <class T> static int byId(const std::vector<T>& all, std::string_view id)
{
	for (size_t i = 0; i < all.size(); ++i) if (all[i].id == id) return int(i);
	return -1;
}
int Craft::technique(std::string_view id) const { return byId(techniques, id); }
int Craft::compound(std::string_view id) const { return byId(compounds, id); }
int Craft::blueprint(std::string_view id) const { return byId(blueprints, id); }
int Craft::trait(std::string_view id) const { return byId(traits, id); }

namespace
{
/** "firinla2", or "firinla2!" when its breath is called. */
std::string withoutCall(const std::string& s) { return s.ends_with('!') ? s.substr(0, s.size() - 1) : s; }
struct Reader
{
	Defs& defs;
	std::string where;
	void wrong(const std::string& what) { defs.problems.push_back(where + ": " + what); }
	int at(const char* const* names, int n, const std::string& id)
	{
		for (int i = 0; i < n; ++i) if (id == names[i]) return i;
		wrong("no such word: " + id);
		return 0;
	}
	uint32_t bits(const char* const* names, int n, const Json& j)
	{
		uint32_t b = 0;
		for (const std::string& w : words(j.str())) b |= w == "*" ? (1u << n) - 1 : 1u << at(names, n, w);
		return b;
	}
	uint32_t families(const Json& j) { return bits(FamilyIds, 12, j); }
	uint32_t forms(const Json& j) { return bits(FormIds, 9, j); }
	uint32_t marks(const Json& j) { return bits(MarkIds, 22, j); }
	int form(const Json& j) { return j.kind == Json::Null ? -1 : at(FormIds, 9, j.str()); }
	static Span span(const Json& j) { return j.kind == Json::Array ? Span{ j[size_t(0)].num(), j[1].num(100) } : j.kind == Json::Number ? Span{ j.num(), 100 } : Span{}; }
	static uint32_t color(const Json& j) { return j.str().empty() ? 0 : uint32_t(std::strtoul(j.str().c_str() + (j.str()[0] == '#'), nullptr, 16)); }
	/** By quality: {"tini": 3} or all eight in a row. */
	Props props(const Json& j)
	{
		Props p{};
		for (size_t i = 0; i < PropCount; ++i) p[i] = j[i].num();
		for (const auto& [k, v] : j.fields) p[size_t(at(PropIds, PropCount, k))] = v.num();
		return p;
	}
	std::array<Span, PropCount> spans(const Json& j)
	{
		std::array<Span, PropCount> s;
		for (const auto& [k, v] : j.fields) s[size_t(at(PropIds, PropCount, k))] = span(v);
		return s;
	}
	std::vector<int> houses(const Json& j)
	{
		std::vector<int> all;
		for (const std::string& w : words(j.str())) if (const int b = defs.building(w); b >= 0) all.push_back(b); else wrong("no such building: " + w);
		return all;
	}
};
/** "firinla" any strength, "firinla2" just this one, "firinla2+" or more, "firinla1-2" */
Compound::Move moveOf(const Craft& c, Reader& r, const std::string& s)
{
	const size_t d = std::min(s.find_first_of("123"), s.size());
	Compound::Move m;
	m.technique = c.technique(s.substr(0, d));
	if (m.technique < 0) r.wrong("no such technique: " + s), m.technique = 0;
	if (d < s.size()) m.lo = s[d] - '0', m.hi = d + 1 >= s.size() ? m.lo : s[d + 1] == '+' ? 3 : s.back() - '0';
	return m;
}
float add(float p, float d) { return std::clamp(p + d * std::min(1.f, (d > 0 ? 10 - p : p) / 5), 0.f, 10.f); }   // the last bit is the hardest
float sum(const Props& p) { float s = 0; for (size_t i = 0; i < PropCount; ++i) s += i == Heavy ? 0 : p[i]; return s; }
/** Matter cannot be everything: past `room` (weight does not count) what a step brings pushes out what was there. */
void squeeze(Props& p, const Props& before, float room)
{
	const float over = sum(p) - std::max(room, sum(before));
	if (over <= 0) return;
	float old = 0, risen = 0;
	for (size_t i = 0; i < PropCount; ++i) if (i != Heavy) (p[i] > before[i] ? risen : old) += p[i] > before[i] ? p[i] - before[i] : p[i];
	const float fromOld = std::min(over, old * .5f), fromNew = over - fromOld;
	for (size_t i = 0; i < PropCount; ++i)
		if (i != Heavy) p[i] = std::max(0.f, p[i] - (p[i] > before[i] ? fromNew * (p[i] - before[i]) / std::max(.001f, risen) : fromOld * p[i] / std::max(.001f, old)));
}
uint32_t blend(uint32_t a, uint32_t b, float t)
{
	uint32_t c = 0;
	for (int s = 0; s < 24; s += 8) c |= uint32_t(std::lround(float(a >> s & 255) * (1 - t) + float(b >> s & 255) * t)) << s;
	return c;
}
/** The family that decides what happens. Water only carries: it counts less. */
int most(std::array<float, 12> f) { f[Su] *= .7f; return int(std::max_element(f.begin(), f.end()) - f.begin()); }
bool inside(const Props& p, const std::array<Span, PropCount>& s)
{
	for (size_t i = 0; i < PropCount; ++i) if (!s[i].has(p[i])) return false;
	return true;
}
}

void Craft::read(Defs& defs)
{
	Reader r{ defs, "techniques" };
	for (const Json& j : defs.file("techniques").list)
	{
		Technique t;
		t.id = r.where = j["id"].str(); t.name = j["name"].str(); t.note = j["note"].str(); t.element = Element(j["element"].whole());
		for (int u = 1; u < 7; ++u) if (j["opens"].str() == UnionIds[u]) t.opens = Union(u);
		t.done = j["done"].str(); t.bond = j["bond"].whole(); t.more = j["more"].str(); t.less = j["less"].str(); t.miss = j["miss"].str(); t.no = j["no"].str();
		for (size_t i = 0; i < 3; ++i) t.heat[i] = j["heat"][i].num(-1);
		t.cools = j["cools"].num(3); t.wet = j["wet"].num();
		for (const Json& k : j["rules"].list)
		{
			Rule u;
			u.families = uint16_t(r.families(k["of"])); u.forms = uint16_t(r.forms(k["form"])); u.with = uint16_t(r.families(k["with"]));
			u.has = r.marks(k["has"]); u.hasNot = r.marks(k["not"]); u.mark = r.marks(k["mark"]); u.clear = r.marks(k["clear"]);
			u.heat = r.span(k["heat"]); u.wet = r.span(k["wet"]); u.dye = r.span(k["dye"]); u.power = r.span(k["power"]);
			u.no = k["no"].str(); u.add = r.props(k["add"]); u.to = r.form(k["to"]); u.wetTo = k["wetTo"].num(-1); u.says = k["says"].str();
			u.color = r.color(k["color"]); u.tint = u.color ? k["tint"].num(.4f) : 0;
			if (!u.families) r.wrong("a rule for no family");
			t.rules.push_back(std::move(u));
		}
		techniques.push_back(std::move(t));
	}

	matter.clear();
	for (const Json& j : defs.file("goods").list)
	{
		const Good& g = defs.goods[matter.size()];
		r.where = g.id;
		Matter m;
		m.props = g.props; m.breath = g.breath; m.form = g.form; m.color = g.color; m.wet = j["wet"].num(); m.dye = j["dye"].num(); m.marks = r.marks(j["marks"]);
		if (!g.family.empty()) m.family[size_t(r.at(FamilyIds, 12, g.family))] = 1;
		matter.push_back(m);
	}

	const std::vector<Json>& all = defs.file("compounds").list;
	for (const Json& j : all)
	{
		Compound c;
		c.id = r.where = j["id"].str(); c.name = j["name"].str(); c.note = j["note"].str(); c.hint = j["hint"].str(); c.bond = j["bond"].whole();
		c.folk = defs.folk(j["folk"].str()); c.other = defs.folk(j["with"].str());
		c.good = int(defs.goods.size());
		if (defs.good(c.id) >= 0) r.wrong("a good has this id already");
		Good g;
		g.id = c.id; g.name = c.name; g.note = c.note; g.folk = c.folk; g.compound = int(compounds.size());
		defs.goods.push_back(std::move(g));
		matter.emplace_back();
		compounds.push_back(std::move(c));
	}
	endsWith.assign(techniques.size(), {});
	for (size_t i = 0; i < all.size(); ++i)
	{
		const Json& j = all[i];
		Compound& c = compounds[i];
		r.where = c.id;
		for (const Json& k : j["of"].list)
		{
			Compound::Share s;
			for (const std::string& w : words(k["good"].str())) if (const int g = defs.good(w); g >= 0) s.goods.push_back(g); else r.wrong("no such good: " + w);
			s.families = uint16_t(r.families(k["family"])); s.min = k["min"].num(); s.max = k["max"].num(1);
			c.of.push_back(std::move(s));
		}
		for (const Json& k : j["steps"].list) c.moves.push_back(moveOf(*this, r, k.str()));
		if (c.moves.empty() || c.of.empty()) { r.wrong("no steps or no matter"); continue; }
		c.forms = uint16_t(r.forms(j["form"])); c.has = r.marks(j["has"]); c.hasNot = r.marks(j["not"]); c.props = r.spans(j["props"]);
		c.gives = r.props(j["gives"]); c.mark = r.marks(j["mark"]); c.to = r.form(j["to"]); c.color = r.color(j["color"]);
		if (j.has("family")) c.family = r.at(FamilyIds, 12, j["family"].str());
		c.weight = int(c.moves.size() * 4 + c.of.size() * 2) + (c.has ? 1 : 0);
		for (const Compound::Share& s : c.of) c.weight += s.goods.empty() ? 0 : 1;
		for (const Compound::Move& m : c.moves) c.weight += m.lo == m.hi ? 1 : 0;
		endsWith[size_t(c.moves.back().technique)].push_back(int(i));
	}
	for (auto& e : endsWith) std::stable_sort(e.begin(), e.end(), [&](int a, int b) { return compounds[size_t(a)].weight > compounds[size_t(b)].weight; });

	for (const Json& j : defs.file("traits").list)
	{
		Trait t;
		t.id = r.where = j["id"].str(); t.name = j["name"].str(); t.note = j["note"].str(); t.group = j.has("group") ? j["group"].str() : t.id; t.rank = j["rank"].whole(); t.place = j["place"].whole();
		t.has = r.marks(j["has"]); t.hasNot = r.marks(j["not"]); t.props = r.spans(j["props"]); t.breath = defs.breath(j["breath"]);
		t.steps = r.span(j["steps"]); t.goods = r.span(j["goods"]); t.love = defs.breath(j["love"]);
		traits.push_back(std::move(t));
	}
	std::stable_sort(traits.begin(), traits.end(), [](const Trait& a, const Trait& b) { return a.rank > b.rank; });

	// A compound is made once by the example in its entry: that proves it can be made, and shows what its good is like.
	for (size_t i = 0; i < all.size(); ++i)
	{
		Compound& c = compounds[i];
		r.where = c.id;
		Substance s = begin(defs, defs.amounts(all[i]["example"]["mix"]));
		float value = 0, amount = 0;
		for (const Amount& a : s.mix)
		{
			const Good& g = defs.goods[size_t(a.good)];
			value += g.value * a.n; amount += a.n;
			if (g.compound >= int(i)) r.wrong("its example needs " + g.id + ", which comes later");
			else if (g.compound >= 0) c.stage = std::max(c.stage, compounds[size_t(g.compound)].stage + 1);
		}
		for (const Json& k : all[i]["example"]["steps"].list)
		{
			const Compound::Move m = moveOf(*this, r, withoutCall(k.str()));
			Outcome o = apply(s, { m.technique, m.lo, k.str().ends_with('!') });
			if (!o.possible) r.wrong("its example stops at " + k.str() + ": " + o.why);
			else s = std::move(o.after);
		}
		if (s.compound != int(i)) r.wrong("its example makes " + s.name);
		s.form = s.rest = s.cold(); s.heat = 0; s.touched = 0;
		Matter& m = matter[size_t(c.good)];
		m = { s.props, s.breath, s.family, s.form, s.wet, all[i]["dye"].num(), s.marks, s.color, int(i) };
		for (float& b : m.breath) b = std::min(b, 4.f);
		Good& g = defs.goods[size_t(c.good)];
		g.family = FamilyIds[most(s.family)]; g.form = s.form; g.props = s.props; g.breath = m.breath; g.color = s.color;
		g.value = std::round(value / std::max(1.f, amount) * (1 + .5f * float(s.steps.size())));
		c.sample = std::move(s);
	}

	for (const Json& j : defs.file("blueprints").list)
	{
		Blueprint b;
		b.id = r.where = j["id"].str(); b.name = j["name"].str(); b.note = j["note"].str(); b.kind = j["kind"].str(); b.bond = j["bond"].whole(); b.folk = defs.folk(j["folk"].str());
		b.serves = j["serves"].str(); b.makers = r.houses(j["makers"]); b.helps = r.houses(j["helps"]); b.eaten = j["eaten"].yes();
		b.light = j["light"].num(); b.sound = j["sound"].num(); b.scent = j["scent"].num(); b.voice = j["voice"].str(); b.monument = j["monument"].str();
		for (const Json& k : j["slots"].list)
		{
			Slot s;
			s.id = k["id"].str(); s.name = k["name"].str(); s.families = uint16_t(r.families(k["family"]));
			const uint32_t f = r.forms(k["forms"]);
			for (int i = 0; i < 9; ++i) if (f >> i & 1) s.forms.push_back(Form(i));
			for (const auto& [q, v] : k["want"].fields)   // 5: about; "8+": at least; "3-": at most
			{
				const size_t p = size_t(r.at(PropIds, PropCount, q));
				s.want[p] = v.kind == Json::String ? std::strtof(v.str().c_str(), nullptr) : v.num();
				s.side[p] = v.str().empty() ? 0 : v.str().back() == '+' ? 1 : -1;
				s.weight[p] = k["weight"][q].num(1);
			}
			b.slots.push_back(std::move(s));
		}
		if (b.slots.empty()) r.wrong("no parts");
		blueprints.push_back(std::move(b));
	}
}

// ---- the bench

static bool sticks(const Trait& t, const Props& props, uint32_t marks, const Breath& breath, float steps, float goods)
{
	if ((marks & t.has) != t.has || (marks & t.hasNot) || !t.steps.has(steps) || !t.goods.has(goods)) return false;
	for (size_t i = 0; i < 4; ++i) if (breath[i] < t.breath[i]) return false;
	return inside(props, t.props);
}
static std::vector<int> traitsOf(const std::vector<Trait>& all, const Props& props, uint32_t marks, const Breath& breath, float steps, float goods)
{
	std::vector<int> found;
	for (size_t i = 0; i < all.size(); ++i)
		if (sticks(all[i], props, marks, breath, steps, goods) && std::none_of(found.begin(), found.end(), [&](int f) { return all[size_t(f)].group == all[i].group; })) found.push_back(int(i));
	return found;
}

Substance Craft::begin(const Defs& defs, const std::vector<Amount>& mix) const
{
	Substance s;
	float all = 0, wetness = 0;
	for (const Amount& a : mix)
	{
		if (a.good < 0 || a.good >= int(matter.size()) || a.n <= 0 || !defs.goods[size_t(a.good)].bench) continue;
		const auto there = std::find_if(s.mix.begin(), s.mix.end(), [&](const Amount& b) { return b.good == a.good; });
		if (there == s.mix.end()) s.mix.push_back(a); else there->n += a.n;
		all += a.n;
	}
	if (all <= 0) return {};
	std::array<float, 9> forms{};
	float r = 0, g = 0, b = 0;
	const Amount* top = &s.mix[0];
	for (const Amount& a : s.mix)
	{
		const Matter& m = matter[size_t(a.good)];
		const float t = a.n / all;
		for (size_t i = 0; i < PropCount; ++i) s.props[i] += m.props[i] * t;
		for (size_t i = 0; i < 4; ++i) s.breath[i] += m.breath[i] * t;
		for (size_t i = 0; i < 12; ++i) s.family[i] += m.family[i] * t;
		wetness += m.wet * t; s.marks |= t >= .3f ? m.marks : 0; forms[size_t(m.form)] += t;
		r += float(m.color >> 16 & 255) * t; g += float(m.color >> 8 & 255) * t; b += float(m.color & 255) * t;
		if (a.n > top->n) top = &a;
	}
	s.wet = wetness;
	s.color = uint32_t(std::lround(r)) << 16 | uint32_t(std::lround(g)) << 8 | uint32_t(std::lround(b));
	// Whatever is not a liquid gives the form, unless it swims in it; powder and liquid make a dough.
	const float liquid = forms[size_t(Form::Sivi)];
	forms[size_t(Form::Sivi)] = liquid >= .6f || liquid > .999f ? 2.f : 0.f;
	s.form = Form(std::max_element(forms.begin(), forms.end()) - forms.begin());
	if (s.form == Form::Toz && liquid >= .15f) s.form = Form::Hamur;
	s.rest = s.form;

	const Good& main = defs.goods[size_t(top->good)];
	s.base = main.name;
	if (s.mix.size() == 2) s.base = main.name + tr(" and ") + defs.goods[size_t(s.mix[top == &s.mix[0] ? 1 : 0].good)].name;
	else if (s.mix.size() > 2) s.base = tr("{0} Blend", main.name);
	s.name = s.base;
	if (s.mix.size() == 1) s.compound = matter[size_t(top->good)].compound;
	s.traits = traitsOf(traits, s.props, s.marks, s.breath, 0, float(s.mix.size()));
	return s;
}

static float shareOf(const Substance& s, const Compound::Share& w)
{
	float have = 0, all = 0;
	for (const Amount& a : s.mix) all += a.n, have += std::find(w.goods.begin(), w.goods.end(), a.good) != w.goods.end() ? a.n : 0;
	if (all > 0) have /= all;
	for (int f = 0; f < 12; ++f) if (w.families >> f & 1) have += s.family[size_t(f)];
	return have;
}
static bool fitsMoves(const std::vector<Step>& steps, const std::vector<Compound::Move>& moves)
{
	constexpr size_t Loose = 2;                                // so many other steps may lie in between
	if (steps.size() < moves.size() || steps.size() > moves.size() + Loose) return false;
	auto same = [](const Step& s, const Compound::Move& m) { return s.technique == m.technique && s.strength >= m.lo && s.strength <= m.hi; };
	if (!same(steps.back(), moves.back())) return false;
	size_t k = 0;
	for (size_t i = 0; i + 1 < steps.size() && k + 1 < moves.size(); ++i) k += same(steps[i], moves[k]);
	return k + 1 == moves.size();
}
bool Craft::is(int compound, const Substance& s) const
{
	const Compound& c = compounds[size_t(compound)];
	if (!fitsMoves(s.steps, c.moves) || (s.marks & c.has) != c.has || (s.marks & c.hasNot) || (c.forms && !(c.forms >> int(s.cold()) & 1))) return false;
	for (const Compound::Share& w : c.of) if (const float have = shareOf(s, w); have < w.min - .001f || have > w.max + .001f) return false;
	return inside(s.props, c.props);
}

Outcome Craft::apply(const Substance& s, Step step) const
{
	Outcome o;
	if (s.empty() || step.technique < 0 || step.technique >= int(techniques.size())) { o.why = "Put something on the bench first."; return o; }
	const Technique& t = techniques[size_t(step.technique)];
	step.strength = std::clamp(step.strength, 1, 3);
	const int main = most(s.family);
	uint32_t there = 0, dyes = 0;
	float dye = 0, best = 0;
	for (int f = 0; f < 12; ++f) there |= s.family[size_t(f)] >= .08f ? 1u << f : 0;
	{
		float all = 0;
		for (const Amount& a : s.mix) all += a.n;
		for (const Amount& a : s.mix) if (const Matter& m = matter[size_t(a.good)]; m.dye > 0) { dye += m.dye * a.n / all; if (m.dye * a.n > best) best = m.dye * a.n, dyes = m.color; }
	}
	auto rules = [&](const Rule& r, int family)
	{
		return r.families >> family & 1 && (!r.forms || r.forms >> int(s.form) & 1) && (!r.with || r.with & there) && (s.marks & r.has) == r.has && !(s.marks & r.hasNot)
			&& r.heat.has(s.heat) && r.wet.has(s.wet) && r.dye.has(dye) && r.power.has(float(step.strength));
	};
	int before = 0;
	for (const Step& k : s.steps) before += k.technique == step.technique;
	const float power = (step.strength == 1 ? 1.f : step.strength == 2 ? 1.8f : 2.5f) / (1 + .5f * float(before));

	const Rule* lead = nullptr;
	for (const Rule& r : t.rules) if (rules(r, main)) { lead = &r; break; }
	if (!lead || !lead->no.empty()) { o.why = lead ? lead->no : t.no; return o; }
	o.possible = true;
	Substance& a = o.after;
	a = s;
	a.steps.push_back(step);
	Props d{};
	for (int f = 0; f < 12; ++f)
	{
		const float share = s.family[size_t(f)];
		if (share <= 0) continue;
		const Rule* r = lead;
		if (f != main) { r = nullptr; for (const Rule& u : t.rules) if (u.no.empty() && rules(u, f)) { r = &u; break; } }
		if (!r) continue;
		for (size_t i = 0; i < PropCount; ++i) d[i] += r->add[i] * share * power;
		if (share >= .25f) a.marks = (a.marks & ~r->clear) | r->mark;
	}
	if (step.called) a.marks |= HandCalled;
	for (size_t i = 0; i < PropCount; ++i) a.props[i] = add(a.props[i], d[i]);
	squeeze(a.props, s.props, s.compound >= 0 ? NamedRoom : Room);
	if (lead->tint > 0) a.color = blend(a.color, lead->color, std::min(1.f, lead->tint * power));
	if (lead->mark & Dyed) a.color = blend(a.color, dyes, std::min(.85f, .4f * power));
	o.says = lead->says;

	const float heats = t.heat[size_t(step.strength - 1)];
	a.heat = heats >= 0 ? heats : std::max(0.f, s.heat - t.cools);
	a.wet = lead->wetTo >= 0 ? lead->wetTo : std::clamp(s.wet + t.wet * float(step.strength), 0.f, 10.f);
	a.breath[t.element] = std::min(10.f, a.breath[t.element] + .4f * float(step.strength));
	if (t.opens != Union::None)
	{
		static constexpr Element Second[8] = { Fire, Water, Earth, Air, Earth, Air, Air, Fire };   // by Union
		const Element e = Second[size_t(t.opens)];
		a.breath[e] = std::min(10.f, a.breath[e] + .4f * float(step.strength));
	}

	const bool melts = main == Maden || main == Cam;
	Form to = lead->to >= 0 ? Form(lead->to) : s.form == Form::Akkor ? s.rest : s.form;
	if ((melts || main == Tas) && to == Form::Sivi && a.heat < Flows) to = Form::Govde;   // it has set in its mould
	a.rest = to;
	a.form = melts && to != Form::Sivi && a.heat >= Glows ? Form::Akkor : to;

	if (a.compound >= 0 && to != s.cold() && (to == Form::Toz || to == Form::Hamur || to == Form::Sivi || to == Form::Lif)) a.compound = -1;
	const int was = a.compound;
	++a.touched;
	for (int i : endsWith[size_t(step.technique)])
		if (i != was && is(i, a))
		{
			const Compound& c = compounds[size_t(i)];
			a.compound = i; a.base = c.name; a.touched = 0;
			const Props plain = a.props;
			for (size_t p = 0; p < PropCount; ++p) a.props[p] = add(a.props[p], c.gives[p]);
			squeeze(a.props, plain, NamedRoom);
			a.marks |= c.mark;
			if (c.color) a.color = c.color;
			if (c.family >= 0) a.family = {}, a.family[size_t(c.family)] = 1;
			if (c.to >= 0) a.form = a.rest = Form(c.to);
			break;
		}
	a.name = a.compound >= 0 && a.compound != was ? a.base : worked(a.form == Form::Akkor ? tr("Glowing") : t.done, a.base);
	a.traits = traitsOf(traits, a.props, a.marks, a.breath, float(a.steps.size()), float(a.mix.size()));
	return o;
}

bool Craft::knows(int i, const std::array<float, 4>& bond) const
{
	if (i < 0 || i >= int(techniques.size())) return false;
	static constexpr int Two[8][2] = { { 0, 0 }, { 0, 1 }, { 0, 2 }, { 0, 3 }, { 1, 2 }, { 1, 3 }, { 2, 3 }, { 0, 0 } };   // by Union
	const Technique& t = techniques[size_t(i)];
	return t.opens == Union::None ? bond[t.element] >= float(t.bond) : bond[size_t(Two[size_t(t.opens)][0])] >= float(t.bond) && bond[size_t(Two[size_t(t.opens)][1])] >= float(t.bond);
}
bool Craft::hinted(int i, const std::array<float, 4>& bond) const
{
	const Compound& c = compounds[size_t(i)];
	if (std::any_of(c.moves.begin(), c.moves.end(), [&](const Compound::Move& m) { return !knows(m.technique, bond); })) return false;
	return (c.folk == Folk::Ortak || bond[size_t(c.folk)] >= float(c.bond)) && (c.other == Folk::Ortak || bond[size_t(c.other)] >= float(c.bond));
}

std::vector<Near> Craft::near(const Substance& s) const
{
	std::vector<Near> found;
	if (s.steps.empty()) return found;
	for (size_t i = 0; i < compounds.size(); ++i)
	{
		const Compound& c = compounds[i];
		if (s.compound == int(i) || s.steps.size() > c.moves.size() + 2) continue;
		float off = 0, worst = 0;
		std::string advice;
		auto lack = [&](float cost, auto&& say) { off += cost; if (cost > worst) worst = cost, advice = say(); };
		for (const Compound::Share& w : c.of)
		{
			const float have = shareOf(s, w);
			const size_t family = size_t(w.goods.empty() ? std::countr_zero(w.families) : most(matter[size_t(w.goods[0])].family));
			const std::string what = FamilyNames[family];
			if (have <= .001f) lack(w.min >= .5f ? 1.f : w.goods.empty() ? .6f : .5f, [&] { return tr(s.family[family] > .05f ? "it needs another kind of {0}" : "it still needs some {0}", what); });
			else if (have < w.min - .001f) lack(.3f, [&] { return tr("it needs more {0}", what); });
			else if (have > w.max + .001f) lack(.3f, [&] { return tr("there's too much {0} in it", what); });
		}
		if (off > .6f) continue;
		// The longest way through the moves that the steps already took, whatever their strength.
		size_t k = 0, hit = 0;
		int skipped = -1;
		float steps = 0;
		std::string about;
		for (const Step& t : s.steps)
		{
			size_t at = k;
			while (at < c.moves.size() && c.moves[at].technique != t.technique) ++at;
			if (at >= c.moves.size() || at > k + 1) continue;
			if (at > k) skipped = int(k), steps += .3f;
			const Compound::Move& m = c.moves[at];
			if (t.strength < m.lo || t.strength > m.hi) { steps += .2f; about = t.strength < m.lo ? techniques[size_t(m.technique)].more : techniques[size_t(m.technique)].less; }
			k = at + 1; ++hit;
		}
		if (hit == 0 || hit * 2 < c.moves.size()) continue;
		if (k < c.moves.size())
		{
			const size_t left = c.moves.size() - k;
			if (left > 1) continue;
			lack(.25f, [&] { return tr("it still needs {0}", techniques[size_t(c.moves[k].technique)].miss); });
		}
		if (skipped >= 0) lack(.3f, [&] { return tr("it needed {0} earlier on", techniques[size_t(c.moves[size_t(skipped)].technique)].miss); });
		if (!about.empty()) lack(std::max(.2f, steps - (skipped >= 0 ? .3f : 0)), [&] { return about; });
		if (k == c.moves.size())
		{
			if (const uint32_t no = c.has & ~s.marks) lack(.3f, [&] { return tr(no & HandCalled ? "its breath has to be called, no tool can do it" : no & Cracked ? "it has to crack on the way" : no & Burnt ? "it has to burn first" : no & Fired ? "it has to go through the kiln" : "it has to become felt"); });
			else if (c.forms && !(c.forms >> int(s.cold()) & 1)) lack(.3f, [&] { return tr("it should end up as {0}", anyForm(c.forms)); });
			if ((s.marks & c.hasNot & Cracked)) lack(.25f, [&] { return tr("it has to come out without a crack"); });
			for (size_t p = 0; p < PropCount; ++p)
				if (s.props[p] < c.props[p].lo) lack(.2f, [&] { return tr("it needs more {0}", QualityNames[p]); });
				else if (s.props[p] > c.props[p].hi) lack(.2f, [&] { return tr("it needs less {0}", QualityNames[p]); });
		}
		if (advice.empty() || off > .6f) continue;
		found.push_back({ int(i), 1 - off, advice, tr("Nearly {0}: {1}.", c.name, advice) });
	}
	std::stable_sort(found.begin(), found.end(), [](const Near& a, const Near& b) { return a.close > b.close; });
	if (found.size() > 3) found.resize(3);
	return found;
}

// ---- things

static float missing(const Substance& s, const Slot& slot, size_t p)
{
	const float d = s.props[p] - slot.want[p];
	return slot.weight[p] * std::max(0.f, (slot.side[p] > 0 ? -d : slot.side[p] < 0 ? d : std::fabs(d)) - .25f);
}
float Craft::fits(const Substance& s, const Slot& slot) const
{
	if (s.empty() || (!slot.forms.empty() && std::find(slot.forms.begin(), slot.forms.end(), s.cold()) == slot.forms.end()) || (slot.families && !(slot.families >> most(s.family) & 1))) return -1;
	float off = 0, all = 0;
	for (size_t p = 0; p < PropCount; ++p) off += missing(s, slot, p), all += slot.weight[p];
	const bool cracked = (s.marks & (Cracked | Mended)) == Cracked;
	return std::clamp((s.compound >= 0 ? std::max(Nameless, 100 - 10.f * float(s.touched)) : s.steps.empty() ? Raw : Nameless) - (all > 0 ? off * 12 : 40) - (cracked ? 12 : 0) - (s.compound < 0 && s.marks & Burnt ? 8 : 0), 0.f, 100.f);
}
std::string Craft::wish(const Substance& s, const Slot& slot) const
{
	if (fits(s, slot) < 0)
	{
		if (s.empty()) return "";
		if (slot.families && !(slot.families >> most(s.family) & 1)) return "This part calls for another material.";
		uint32_t forms = 0;
		for (const Form f : slot.forms) forms |= 1u << int(f);
		return tr("Wrong form. This part takes {0}.", anyForm(forms));
	}
	size_t worst = 0;
	float most = 0;
	for (size_t p = 0; p < PropCount; ++p) if (const float m = missing(s, slot, p); m > most) most = m, worst = p;
	if (s.compound < 0 && s.steps.empty()) return "Still raw. Work it on the bench first.";
	if (most <= 0) return s.compound < 0 ? "It fits. A find with a name of its own would fit even better." : s.touched ? "It fits, but it has been worked too much. It was better fresh." : "";
	return tr(s.props[worst] < slot.want[worst] ? "It needs more {0}." : "It needs less {0}.", QualityNames[worst]);
}
Item Craft::assemble(int blueprint, const std::vector<Substance>& parts) const
{
	Item i;
	i.blueprint = blueprint; i.parts = parts;
	const Blueprint& b = blueprints[size_t(blueprint)];
	i.name = b.name;
	const size_t n = std::min(parts.size(), b.slots.size());
	if (n == 0) return i;
	Props weights{};
	Breath mean{}, top{};
	uint32_t marks = 0;
	float steps = 0, goods = 0;
	for (size_t k = 0; k < n; ++k)
	{
		const Substance& s = parts[k];
		i.quality += std::max(0.f, fits(s, b.slots[k])) / float(b.slots.size());
		for (size_t p = 0; p < PropCount; ++p) { const float w = b.slots[k].weight[p] + .1f; i.props[p] += s.props[p] * w; weights[p] += w; }
		for (size_t e = 0; e < 4; ++e) mean[e] += s.breath[e] / float(n), top[e] = std::max(top[e], s.breath[e]);
		marks |= s.marks; steps += float(s.steps.size()); goods = std::max(goods, float(s.mix.size()));
	}
	for (size_t p = 0; p < PropCount; ++p) i.props[p] /= weights[p];
	for (size_t e = 0; e < 4; ++e) i.breath[e] = (mean[e] + top[e]) / 2;
	i.unity = unionOf(i.breath);
	i.light = b.light * i.props[Bright]; i.sound = b.sound * i.props[Ring]; i.scent = b.scent * i.props[Scent];
	i.traits = traitsOf(traits, i.props, marks, i.breath, steps, goods);
	i.color = parts[0].color;
	for (size_t f = 0; f < 4; ++f)
	{
		i.love[f] = (i.breath[f] - (i.breath[0] + i.breath[1] + i.breath[2] + i.breath[3]) / 4) / 5 + (b.folk == Folk(f) ? .3f : 0);
		for (int t : i.traits) i.love[f] += traits[size_t(t)].love[f] * .4f;
		i.love[f] = std::clamp(i.love[f], -1.f, 2.f);
	}

	// What it is of: "Mist-Glass Chime" by what its breaths make, else "Moon Glass Chime" by its first find.
	static const char* const UnionNames[8] = { "", "Steam", "Emberstone", "Spark", "Bounty", "Mist", "Echo", "Four-Breath" };
	const int family = most(parts[0].family);
	std::string noun = b.name;
	if (i.unity != Union::None)
	{
		const std::string whose = tr(UnionNames[size_t(i.unity)]), what = tr(FamilyNames[family]);
		const bool tells = (family == Tas || family == Kil || family == Cam || family == Ahsap) && !echoes(what, whose + " " + b.name);
		if (!echoes(whose, b.name)) noun = whose + (!tells ? "" : (i.unity == Union::Four || turkish() ? " " : "-") + raised(what)) + " " + b.name;
	}
	else if (parts[0].compound >= 0)
	{
		const std::string& of = compounds[size_t(parts[0].compound)].name;
		noun = !echoes(of, b.name) ? of + " " + b.name : words(of).back() == b.name ? of : b.name;   // a Tea of Stone Tea is "Stone Tea"
	}
	if (words(noun).size() > MostWords) noun = b.name;
	// One trait before it, two if nothing else is told.
	std::vector<int> said;
	std::string all = noun;
	for (int t : i.traits)
	{
		const std::string& name = traits[size_t(t)].name;
		if (said.size() == (noun == b.name ? 2 : 1)) break;
		if (echoes(name, all) || words(name + " " + all).size() > MostWords || name.size() + 1 + all.size() > MostLetters) continue;
		all = name + " " + all;
		said.push_back(t);
	}
	std::stable_sort(said.begin(), said.end(), [&](int x, int y) { return traits[size_t(x)].place < traits[size_t(y)].place; });
	i.name.clear();
	for (int t : said) i.name += traits[size_t(t)].name + " ";
	i.name += noun;
	return i;
}

// ---- saves: what went in and what was done is all there is to know

Json Craft::write(const Substance& s, const Defs& d) const
{
	Json mix = Json::object(), steps = Json::array();
	for (const Amount& a : s.mix) mix.set(d.goods[size_t(a.good)].id, a.n);
	for (const Step& k : s.steps) steps.push(techniques[size_t(k.technique)].id + std::to_string(k.strength) + (k.called ? "!" : ""));
	return Json::object().set("mix", std::move(mix)).set("steps", std::move(steps));
}
Substance Craft::readSubstance(const Json& j, const Defs& d) const
{
	std::vector<Amount> mix;
	for (const auto& [id, n] : j["mix"].fields) if (const int g = d.good(id); g >= 0) mix.push_back({ g, n.num() });
	Substance s = begin(d, mix);
	for (const Json& k : j["steps"].list)
	{
		const std::string id = withoutCall(k.str());
		if (id.size() < 2) continue;
		Outcome o = apply(s, { technique(std::string_view(id).substr(0, id.size() - 1)), id.back() - '0', id.size() < k.str().size() });
		if (o.possible) s = std::move(o.after);
	}
	return s;
}
Json Craft::write(const Item& i, const Defs& d) const
{
	Json parts = Json::array();
	for (const Substance& s : i.parts) parts.push(write(s, d));
	return Json::object().set("id", i.id).set("blueprint", blueprints[size_t(i.blueprint)].id).set("name", i.name).set("building", i.building).set("person", i.person).set("parts", std::move(parts));
}
Item Craft::readItem(const Json& j, const Defs& d) const
{
	const int b = blueprint(j["blueprint"].str());
	if (b < 0) return {};
	std::vector<Substance> parts;
	for (const Json& p : j["parts"].list) parts.push_back(readSubstance(p, d));
	Item i = assemble(b, parts);
	i.id = j["id"].whole(); i.name = j["name"].str(); i.building = j["building"].whole(-1); i.person = j["person"].whole(-1);
	return i;
}
}
