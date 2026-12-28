#ifdef NEFES_TESTS
#include "Village.h"
#include "../Count.h"
#include "../Here.h"
#include "../Story.h"
#include "../Tongue.h"
#include "../Yards.h"

/** The other language (Tongue.h): the endings, the places, and two years of which nobody hears a word of English. That the tables fit the game is for tools/tr.py. */
static std::string Data;
static void read(bool other)
{
	unlearn();
	std::string wrong;
	for (const auto& f : std::filesystem::directory_iterator(Data + "/tr")) if (other) { std::ifstream in(f.path()); std::stringstream s; s << in.rdbuf(); learn(f.path().stem().string(), Json::parse(s.str(), wrong)); }
	WANT(wrong.empty());
	D = readData(Data.c_str()); C = {}; C.read(D);
	WANT(D.problems.empty());
}
static void endings()
{
	std::string wrong;
	unlearn();
	WANT(!turkish() && tr("{0} is here.", "Rensa") == "Rensa is here." && raised("iki") == "Iki");
	learn("code", Json::parse(R"({"{0} brings {1} {2}.":"{0} {2:den} {1} getiriyor.","wood":"odun","the store":"Depo"})", wrong));
	WANT(wrong.empty() && turkish() && tr("{0} brings {1} {2}.", "Rensa", "wood", "the store") == "Rensa Depo'dan odun getiriyor.");
	static const char* const Ends[] = { "in", "e", "i", "de", "den", "le", "da" };
	static const struct { const char* name; const char* with[7]; } Names[] = {
		{ "Kavret", { "Kavret'in", "Kavret'e", "Kavret'i", "Kavret'te", "Kavret'ten", "Kavret'le", "Kavret de" } },
		{ "Nuvali", { "Nuvali'nin", "Nuvali'ye", "Nuvali'yi", "Nuvali'de", "Nuvali'den", "Nuvali'yle", "Nuvali de" } },
		{ "Orukan", { "Orukan'ın", "Orukan'a", "Orukan'ı", "Orukan'da", "Orukan'dan", "Orukan'la", "Orukan da" } },
		{ "Pemso", { "Pemso'nun", "Pemso'ya", "Pemso'yu", "Pemso'da", "Pemso'dan", "Pemso'yla", "Pemso da" } },
		{ "Su Deposu", { "Su Deposu'nun", "Su Deposu'na", "Su Deposu'nu", "Su Deposu'nda", "Su Deposu'ndan", "Su Deposu'yla", "Su Deposu da" } } };
	for (const auto& n : Names) for (int k = 0; k < 7; ++k) if (const std::string s = ended(n.name, Ends[k]); s != n.with[k]) std::printf("%s, not %s\n", s.c_str(), n.with[k]), ++Wrong;
	std::string s = "{ad} {adil} {ad:in}";
	setIn(s, "ad", "Rensa");
	WANT(s == "Rensa {adil} Rensa'nın");
	WANT(raised("iki") == "İki" && raised("ırmak") == "Irmak" && lowered("ÇIĞ İki") == "çığ iki");
}

static std::set<std::string> Heard, English;
/** What is drawn whole is looked up while it is drawn, so here, too. "in", "on", "at" and "her" are Turkish words as well. */
static void hear(const std::string& text)
{
	if (!Heard.insert(text).second) return;
	const std::string s = " " + tr(text) + " ";
	for (const char* w : { " the ", "The ", " is ", " are ", " was ", " of ", " and ", " to ", " has ", " have ", " it ", " It ", " a ", " A ", " no ", " No ", "body", " with", " for ", " from ", " they ", " They ", "{" })
		if (s.find(w) != std::string::npos) { English.insert(text); return; }
}
static void draw(Town& t, YardKind kind, float away, float angle, int hands)
{
	std::vector<int> tiles;
	const int x = t.land.hearthX + int(std::cos(angle) * away), y = t.land.hearthY + int(std::sin(angle) * away);
	for (int b = y - 4; b <= y + 4; ++b) for (int a = x - 4; a <= x + 4; ++a) if (Land::inside(a, b)) tiles.push_back(int(Land::at(a, b)));
	std::erase_if(tiles, [&](int i) { return t.taken[size_t(i)] >= 0 || t.yardOf[size_t(i)] >= 0 || t.land.wet(i % MapSize, i / MapSize); });
	const size_t was = t.yards.size();
	hear(t.draw(kind, tiles));
	if (t.yards.size() > was) hear(t.ask(t.yards.back().id, hands, 1));
}
/** The card of every spot (Here.h): the ground, a plant, a heap. */
static void spots(const Town& t)
{
	auto card = [&](const Here& h)
	{
		const std::string own = h.what == Here::Water || h.what == Here::Soil ? h.name : h.kind;       // single words, which hear() cannot tell apart
		if (!own.empty() && tr(own) == own) English.insert(own);
		hear(h.name); hear(h.says); hear(h.place);
		for (const std::string& m : h.more) hear(m);
	};
	for (int i = 0; i < int(t.yardOf.size()); i += 3) card(hereAt(t, i));
	for (int i = 0; i < int(t.land.plants.size()); i += 2) card(hereAt(t, 0, i));
	for (const Pile& p : t.piles) card(hereAt(t, 0, -1, p.id));
}
/** `hands`: how well they are looked after; with 0 everybody dies of something. */
static Town years(uint32_t seed, int hands, int days)
{
	Town t;
	t.start(D, C, seed, Folk::Kor, int(seed % 3), 1);
	hear(t.place(D.building("ocak"), t.land.hearthX, t.land.hearthY, 0));
	for (const char* id : { "kor_ev1", "kor_ev1", "ambar", "kor_ev1", "kor_firin", "kor_isli", "zanaat", "kor_sifa", "kor_demirci", "kor_komur" })
		if (const int def = D.building(id); def >= 0 && hands)
			[&] { for (int r = 4; r < 30; ++r) for (int k = 0; k < 8 * r; ++k) { const int x = t.land.hearthX + (k < 4 * r ? k % (2 * r) - r : k / 2 % 2 ? r : -r), y = t.land.hearthY + (k < 4 * r ? (k / (2 * r) ? r : -r) : k % (2 * r) - r); if (t.mayPlace(def, x, y, 0).empty()) { hear(t.place(def, x, y, 0)); return; } else hear(t.mayPlace(def, x, y, 0)); } }();
	for (int k = 0; k < 7 && hands; ++k) draw(t, YardKind(k), 14 + float(k % 3) * 4, float(k) * .9f, k == int(YardKind::Burial) ? 0 : hands);
	int seen = -1;
	for (int m = 0; m < days * 1440 && !t.people.empty(); ++m)
	{
		t.tick(1. / 1440);
		for (const Notice& n : t.notices) hear(n.title), hear(n.text);
		t.notices.clear();
		if (m % 360) continue;
		hear(countSays(t, t.count())); hear(storyAdvice(t).text); hear(storyNow(t));
		for (const Cause& c : t.causes) if (c.id > seen) { hear(causeSays(t, c)); for (const Part& p : chainOf(t, c.id)) hear(p.text), hear(p.would); }
		if (!t.causes.empty()) seen = t.causes.back().id;
		for (const Yard& y : t.yards) hear(y.name), hear(y.says);
		for (const Building& b : t.buildings) { hear(b.says); if (hands && b.done && t.def(b).hearth) hear(t.light(b.id, t.buildings[0].id == b.id ? -1 : t.buildings[0].id)); if (hands) hear(t.ask(b.id, 2, 1)); }
		for (const Person& p : t.people) hear(p.thought);
		if (m % 1440 == 0) for (size_t g = 0; g < D.goods.size(); ++g) hear(sourceOf(t, int(g)).says);
		for (size_t i = t.requests.size(); i-- > 0;) { hear(t.requests[i].title); hear(t.requests[i].text); hear(t.answer(t.requests[i].id, m % 720 == 0)); }
		if (m % 7200 == 0) hear(t.decide({ .ration = m / 7200 % 3, .grey = m / 7200 % 2 == 1, .hearths = m / 7200 % 3 }));
	}
	return t;
}

int main(int, char** a)
{
	Data = a[1];
	endings();
	read(true);
	const Defs other = D;
	for (int hands : { 0, 3 }) spots(years(uint32_t(hands + 2), hands, hands ? 24 : 12));
	std::printf("%zu texts heard\n", Heard.size());
	WANT(Heard.size() > 300);
	if (std::getenv("SAY")) for (const std::string& s : Heard) std::printf("%s\n", tr(s).c_str());
	for (const std::string& s : English) std::printf("English: %s\n", s.c_str()), ++Wrong;

	// Only what is read changes its language, and a town goes on in the other one.
	read(false);
	WANT(D.goods.size() == other.goods.size() && D.buildings.size() == other.buildings.size());
	for (size_t i = 0; i < D.goods.size(); ++i) WANT(D.goods[i].id == other.goods[i].id);
	for (size_t i = 0; i < D.buildings.size(); ++i) WANT(D.buildings[i].id == other.buildings[i].id && D.buildings[i].kind == other.buildings[i].kind);
	Town t = years(3, 3, 2);
	const std::string saved = t.save();
	read(true);
	Town u;
	WANT(u.load(D, C, saved) && u.yards.size() == t.yards.size() && u.people.size() == t.people.size());
	for (size_t i = 0; i < u.yards.size(); ++i) WANT(u.yards[i].name != t.yards[i].name && u.yards[i].tiles == t.yards[i].tiles);
	read(false);
	Town v;
	WANT(v.load(D, C, u.save()));
	for (size_t i = 0; i < v.yards.size(); ++i) WANT(v.yards[i].name.find("tarla") == std::string::npos && v.yards[i].tiles == t.yards[i].tiles);
	return Wrong != 0;
}
#endif
