#ifdef NEFES_TESTS
#include "Village.h"
#include "../Here.h"
#include "../Work.h"
#include "../Yards.h"
#include <chrono>
#include <map>
#include <set>

/** What the card of a spot says (Here.cpp) is what happens then. */
static float logs(const Town& t) { float n = 0; for (const Pile& p : t.piles) if (p.good == D.good("tomruk")) n += p.n; return n; }
static int tileOf(const Plant& p) { return int(Land::at(int(p.x), int(p.y))); }
static void trees()
{
	int felled = 0, back = 0;
	float worst = 0;
	for (uint32_t seed = 1; seed <= 4; ++seed)
	{
		Town t;
		t.start(D, C, seed, Folk(seed % 4), 0, 1);
		std::vector<int> some;
		for (size_t i = 0; i < t.land.plants.size() && some.size() < 12; i += 37) if (const Plant& p = t.land.plants[i]; !p.gone && tree(p) && t.taken[size_t(tileOf(p))] < 0 && yardsMay(t, YardKind::Wood, tileOf(p)).empty()) some.push_back(int(i));
		std::vector<int> tiles;
		for (int i : some) tiles.push_back(tileOf(t.land.plants[size_t(i)]));
		WANT(some.size() > 6 && hereAt(t, tiles[0], some[0]).may == std::vector<YardKind>{ YardKind::Wood });
		WANT(t.draw(YardKind::Wood, tiles).empty());
		for (int i : some)
		{
			const Here h = hereAt(t, tileOf(t.land.plants[size_t(i)]), i);
			const Stand stand = standOf(t, t.yards[0]);
			WANT(h.what == Here::Tree && h.plant == i && h.yard == t.yards[0].id && h.loads > 1 && h.may.empty() && h.says.find("Felled now") == 0);
			const float had = logs(t);
			Task k; k.what = Do::Fell; k.tile = h.tile; k.place = h.yard;
			const Plant before = t.land.plants[size_t(i)];
			yardsDone(t, t.people[0], k);
			if (!t.land.plants[size_t(i)].gone) { t.land.plants[size_t(i)] = before; continue; }              // another one on the same tile went first
			worst = std::max(worst, std::fabs(logs(t) - had - h.loads)); ++felled;
			const Stand left = standOf(t, t.yards[0]);
			WANT(left.trees == stand.trees - 1 && h.place.find(std::to_string(stand.trees) + " tree") != std::string::npos && std::fabs(stand.loads - left.loads - h.loads) < .01f);
		}
		// Every other one is planted. The day the card names is the first on which it may be felled again, and then it gives what the card said.
		std::vector<std::pair<int, double>> said;
		for (size_t k = 0; k < t.felled.size(); ++k) t.felled[k].planted = k % 2;
		for (const Felled& f : t.felled) { const Here h = hereAt(t, tileOf(t.land.plants[size_t(f.plant)]), f.plant); WANT(stump(t, f) && hereAt(t, h.tile).plant == f.plant && h.what == Here::Stump && h.loads == 0 && h.says.find("a tree stands here again and gives") != std::string::npos); said.push_back({ f.plant, grownAgain(f) }); }
		for (int h = 1; h <= 66 * 24 && !said.empty(); ++h)
		{
			t.day = h / 24.; t.people.clear(); yardsHour(t);
			if (h == 20 * 24) for (const Felled& f : t.felled) if (!t.land.plants[size_t(f.plant)].gone) { const Here young = hereAt(t, tileOf(t.land.plants[size_t(f.plant)]), f.plant); WANT(young.kind == "young" && young.may.empty() && std::none_of(young.more.begin(), young.more.end(), [](const std::string& m) { return m.find("marked") != std::string::npos; })); }
			for (size_t k = 0; k < said.size();)
			{
				const auto [plant, day] = said[k];
				if (std::any_of(t.felled.begin(), t.felled.end(), [&, q = plant](const Felled& f) { return f.plant == q; })) { WANT(t.day < day + .1); ++k; continue; }
				WANT(std::fabs(t.day - day) < .06); ++back;
				const Here now = hereAt(t, tileOf(t.land.plants[size_t(plant)]), plant);
				WANT(now.kind == "full-grown" && now.loads > 1);
				said.erase(said.begin() + long(k));
			}
		}
		WANT(said.empty());
	}
	std::printf("%d trees gave what their card said (worst off by %.4f loads), %d were back on the day it named\n", felled, double(worst), back);
	WANT(felled > 30 && worst < .001f && back == felled);
}
/** The number for a crop is the one the harvest is reckoned with, and what is left around the town is what whoever gathers leaves. */
static void numbers()
{
	Town t;
	t.start(D, C, 5, Folk::Kor, 0, 1);
	t.day = 6.5;
	int soils = 0, bushes = 0;
	for (int i = 0; i < MapSize * MapSize; i += 7)
	{
		if (yardsMay(t, YardKind::Field, i).empty())
		{
			const float says = yieldIf(t, i, 0), fair = std::clamp(1.15f - 2 * std::fabs(t.fields.damp[size_t(i)] - t.crops[0].damp), .1f, 1.f);
			t.sown[size_t(i)] = { .crop = 0, .tilled = true, .grown = 1, .tended = 2, .fair = fair };
			WANT(std::fabs(yieldOf(t, i) - says) < .01f);
			t.sown[size_t(i)] = {}; ++soils;
		}
		if (bushes < 5)
			for (const Loose& f : looseAt(t, i))
				if (f.now && f.good == D.good("meyve"))
				{
					Task k; k.what = Do::Gather; k.good = f.good; k.tile = i;
					Person& p = t.people[0];
					yardsDone(t, p, k);
					for (const Loose& g : looseAt(t, i)) if (g.good == f.good) WANT(p.load.n > 0 && std::fabs(f.left - g.left - p.load.n) < .001f);
					++bushes;
				}
	}
	WANT(soils > 300 && bushes == 5);
}
/** A bush offers a patch and the water a fishing spot, but not to a people that never eats fish; once they are drawn, the card has their name and what the place itself counts. */
static void places()
{
	int patches = 0, spots = 0;
	for (uint32_t seed = 1; seed <= 4; ++seed)
	{
		Town t;
		t.start(D, C, seed, Folk(seed % 4), 0, 1);
		for (size_t i = 0; i < t.land.plants.size() && patches < int(seed) * 5; i += 11)
			if (const Plant& p = t.land.plants[i]; !p.gone && !tree(p) && !stone(p))
				if (const Here h = hereAt(t, tileOf(p), int(i)); !h.may.empty())
				{
					WANT(h.may == std::vector<YardKind>{ YardKind::Gather } && h.says.find("As part of a patch, it gives ") == 0 && h.says.find("fish") == std::string::npos);
					WANT(t.draw(YardKind::Gather, { h.tile }).empty());
					const Here now = hereAt(t, h.tile, int(i));
					WANT(now.may.empty() && now.yard == t.yards.back().id && now.says.find("Still here until summer: ") == 0 && now.says.substr(25, now.says.size() - 26) == h.says.substr(29, h.says.size() - 43));
					++patches;
				}
		for (int i = 0; i < MapSize * MapSize; i += 3)
			if (const Here h = hereAt(t, i); h.what == Here::Water && !h.may.empty())
			{
				WANT(t.folk != Folk::Esin);
				WANT(h.may == std::vector<YardKind>{ YardKind::Fish } && h.more.back().find("loads of fish") != std::string::npos);
				std::vector<int> banks;
				for (int b = -3; b <= 3; ++b) for (int a = -3; a <= 3; ++a) if (Land::inside(i % MapSize + a, i / MapSize + b)) if (const int k = i + b * MapSize + a; yardsMay(t, YardKind::Fish, k).empty()) banks.push_back(k);
				WANT(t.draw(YardKind::Fish, banks).empty());
				const Here now = hereAt(t, i);
				const std::vector<Find> has = findsOf(t, t.yards.back());
				WANT(now.may.empty() && now.yard == t.yards.back().id && has.size() == 1 && now.place.find(" of fish left") != std::string::npos);
				++spots;
				break;
			}
	}
	std::printf("%d patches and %d fishing spots drawn from their cards\n", patches, spots);
	WANT(patches == 20 && spots == 3);
}
/** Every tile of four valleys in every season says something, whole and short. */
static void everywhere()
{
	std::map<int, int> kinds;
	std::set<std::string> seen;
	double most = 0, sum = 0;
	for (uint32_t seed = 1; seed <= 4; ++seed)
	{
		Town t;
		t.start(D, C, seed, Folk(seed % 4), 0, 1);
		for (int m = 0; m < 1440; ++m) t.tick(1. / 1440);
		for (int season = 0; season < 4; ++season)
		{
			t.day = season * 5 + 1.5;
			if (season == 3) std::fill(t.fields.snow.begin(), t.fields.snow.end(), .3f);
			std::vector<std::array<int, 3>> all;
			for (int i = season; i < MapSize * MapSize; i += 29) if (t.taken[size_t(i)] < 0) all.push_back({ i, -1, -1 });
			for (int i = season; i < int(t.land.plants.size()); i += 23) if (!t.land.plants[size_t(i)].gone) all.push_back({ 0, i, -1 });
			for (const Pile& p : t.piles) all.push_back({ int(Land::at(int(p.x), int(p.y))), -1, p.id });
			for (const auto& [i, plant, heap] : all)
			{
				const auto from = std::chrono::steady_clock::now();
				const Here h = hereAt(t, i, plant, heap);
				const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from).count();
				most = std::max(most, took); sum += took;
				if (h.what == Here::Nothing) continue;
				++kinds[h.what];
				std::vector<std::string> said = h.more;
				said.push_back(h.says);
				bool good = !h.name.empty() && h.more.size() <= 4;
				for (const std::string& s : said) good = good && s.size() > 3 && s.size() < 150 && s.back() == '.' && s.find("  ") == std::string::npos && s.find("nan") == std::string::npos && s.find('-') != 0;
				if (!good) { std::printf("%s | %s\n", h.name.c_str(), h.says.c_str()); for (const std::string& s : h.more) std::printf("   %s\n", s.c_str()); }
				WANT(good);
				if (std::getenv("SHOW") && seen.insert(h.name + std::to_string(season)).second) { std::printf("%s, %s (%d)\n   %s\n", h.name.c_str(), h.kind.c_str(), season, h.says.c_str()); for (const std::string& s : h.more) std::printf("   %s\n", s.c_str()); }
			}
		}
	}
	std::printf("trees %d, plants %d, boulders %d, heaps %d, water %d, soil %d; %.3f ms each, the slowest %.2f\n", kinds[Here::Tree], kinds[Here::Plants], kinds[Here::Boulder], kinds[Here::Heap], kinds[Here::Water], kinds[Here::Soil], sum / std::max(1, kinds[Here::Tree] + kinds[Here::Plants] + kinds[Here::Boulder] + kinds[Here::Heap] + kinds[Here::Water] + kinds[Here::Soil]), most);
	WANT(kinds.size() >= 6);
	Town calm;
	calm.start(D, C, 3);
	WANT(hereAt(calm, 5000).what == Here::Nothing);
}
int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	trees(); numbers(); places(); everywhere();
	return Wrong != 0;
}
#endif
