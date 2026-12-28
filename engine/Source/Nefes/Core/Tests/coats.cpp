#ifdef NEFES_TESTS
#include "Test.h"
#include "../Lives.h"
#include <map>
#include <set>

/** Who looks how (Lives.cpp: looks; data/peoples.json: "looks"). */
using namespace nefes;
static Defs D;
static Craft C;
static Town full(uint32_t seed, Folk f)
{
	Town t;
	t.start(D, C, seed, f, int(seed % 3), 1);
	while (t.people.size() < 400) arrive(t, Stage(t.people.size() % 5), t.households[t.people.size() % t.households.size()].id, { t.land.hearthX, t.land.hearthY });
	return t;
}
static const Json* entry(const Person& p)
{
	for (const Json& l : D.file("peoples")["peoples"][FolkIds[size_t(p.folk)]]["looks"].list) if (l["look"].whole() == p.look) return &l;
	return nullptr;
}
static bool small(const Person& p) { return p.stage == Stage::New || p.stage == Stage::Child; }
static void right(const Town& t)
{
	for (const Person& p : t.people)
	{
		const Json* l = entry(p);
		if (!D.file("peoples")["peoples"][FolkIds[size_t(p.folk)]]["looks"].size()) continue;
		WANT(l);
		WANT(small(p) == (p.look == 2));
		if (l && p.caller && p.elder.empty()) WANT(!(*l)["head"].yes());
		const Person* m = t.person(p.kin.mother), *f = t.person(p.kin.father);
		if (m && f) WANT(!(*entry(*f))["woman"].yes() || (*entry(*m))["woman"].yes());
	}
}
int main(int, char** v)
{
	D = readData(v[1]); C.read(D);
	for (Folk f : { Folk::Kor, Folk::Akar, Folk::Kaya, Folk::Esin })
	{
		if (!D.file("peoples")["peoples"][FolkIds[size_t(f)]]["looks"].size()) { std::printf("%s: no list yet\n", FolkIds[size_t(f)]); continue; }
		Town t = full(7, f), again = full(7, f);
		right(t);
		std::map<int, int> seen;
		for (size_t i = 0; i < t.people.size(); ++i) { ++seen[t.people[i].look]; WANT(t.people[i].look == again.people[i].look); }
		for (const Json& l : D.file("peoples")["peoples"][FolkIds[size_t(f)]]["looks"].list) { WANT(seen[l["look"].whole()] > 0); WANT(l["look"].whole() != 2 || !l["calls"].yes()); }   // no child calls, in no people
		std::printf("%s:", FolkIds[size_t(f)]); for (auto [look, n] : seen) std::printf(" %d %dx", look, n); std::printf("\n");

		// Two and a half years, a morning at a time: the look changes with the stage of life and with nothing else, and never from man to woman.
		int older = 0;
		for (int day = 0; day < 50; ++day)
		{
			std::map<int, std::pair<Stage, int>> before; for (const Person& p : t.people) before[p.id] = { p.stage, p.look };
			t.day += 1; livesMorning(t);
			for (const Person& p : t.people)
			{
				const auto b = before.find(p.id);
				if (b == before.end()) continue;
				if (b->second.first == p.stage) WANT(p.look == b->second.second);
				else if (++older; b->second.second != 2) { Person was = p; was.look = b->second.second; WANT((*entry(was))["woman"].yes() == (*entry(p))["woman"].yes()); }
			}
		}
		WANT(older > 40);
		right(t);
	}
	return Wrong != 0;
}
#endif
