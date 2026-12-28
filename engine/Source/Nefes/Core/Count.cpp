#include "Count.h"
#include "Because.h"
#include "Customs.h"
#include "Elements.h"
#include "Goods.h"
#include "People.h"
#include "Work.h"
#include "Yards.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>

namespace nefes
{
/** What a workplace takes out of the woodpile on a day like today; what it gives back is taken off. */
static float recipeEats(const Town& t, const Building& b)
{
	const BuildingDef& d = t.def(b);
	if (b.recipe < 0 || b.recipe >= int(d.recipes.size())) return 0;
	const Recipe& r = d.recipes[size_t(b.recipe)];
	float n = 0, batches = 0;
	for (const Amount& a : r.in) if (const float burns = t.defs->goods[size_t(a.good)].burns; burns > 0 && a.n > 0) { const float used = usesAnHour(t, b, a.good); n += used * burns; batches = used / a.n; }
	for (const Amount& a : r.out) n -= batches * a.n * t.defs->goods[size_t(a.good)].burns;
	return std::max(0.f, n) * workHours(t.day) * .6f;                          // the rest of the day they fetch and carry (Tests/working.cpp)
}

// ---- words

/** "seven", "twenty-four", "130", in the player's language */
static std::string spelled(int n)
{
	static const char* const Small[] = { "no", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen" };
	static const char* const Tens[] = { "", "", "twenty", "thirty", "forty", "fifty", "sixty", "seventy", "eighty", "ninety" };
	if (n < 0 || n > 99) return std::to_string(n);
	return n < 20 ? tr(Small[n]) : tr(Tens[n / 10]) + (n % 10 ? (turkish() ? " " : "-") + tr(Small[n % 10]) : "");
}
static std::string many(int n, const char* one, const char* more)
{
	return raised(tr(n == 1 ? one : more, spelled(n)));
}
/** The last cause of this kind anybody wrote down, and what would have helped. */
static Part part(const Town& t, std::string text, float much, const char* key = nullptr)
{
	Part p{ std::move(text), much };
	if (!key) return p;
	for (const Json& j : t.defs->file("causes")["causes"].list) if (j["key"].str() == key) p.would = j["would"].str();
	for (size_t i = t.causes.size(); i-- > 0;) if (t.causes[i].key == key) { p.cause = t.causes[i].id; p.x = t.causes[i].x; p.y = t.causes[i].y; break; }
	return p;
}
static std::vector<Part> sorted(std::vector<Part> all)
{
	std::erase_if(all, [](const Part& p) { return std::fabs(p.much) < .01f; });
	std::stable_sort(all.begin(), all.end(), [](const Part& a, const Part& b) { return std::fabs(a.much) > std::fabs(b.much); });
	return all;
}

// ---- the Count

/** The days from today on in an ordinary year: as six others were in this valley. What this one has in store is nobody's to know. */
struct Ahead
{
	std::vector<float> cold;                                                  // the mean of the six
	std::vector<std::array<float, 10>> share;                                 // how many of them had a day of each tenth of cold: a fire eats by steps, and the mean of the years is none of them
};
static Ahead ordinary(const Town& t, int days)
{
	Ahead a{ std::vector<float>(size_t(days), 0.f), std::vector<std::array<float, 10>>(size_t(days)) };
	for (int d = 0; d < days; ++d)
		for (int y = 0; y < 6; ++y)
		{
			float c = 0;
			for (int q = 0; q < 4; ++q) c += weatherAt(t.seed, std::fmod(std::floor(t.day), 20.) + 20 * (90 + y) + d + q * .25 + .125, t.hardness).cold / 4;
			a.cold[size_t(d)] += c / 6; a.share[size_t(d)][size_t(std::clamp(int(c * 10), 0, 9))] += 1 / 6.f;
		}
	return a;
}
/** Days until the first field can be eaten from: in spring and summer of this year's, once it has been a harvest of the next year's. */
static int untilHarvest(const Town& t)
{
	const float y = float(std::fmod(t.day, 20.));
	float next = 1e6f, now = 1e6f;
	for (const Crop& c : t.crops)
		if (!c.warm) next = std::min(next, 20 - y + float(c.sowFrom) + c.days), now = std::min(now, y <= float(c.sowTo) ? std::max(0.f, float(c.sowFrom) - y) + c.days : 1e6f);
	for (const Yard& f : t.yards) if (f.kind == YardKind::Field) for (int i : f.tiles) if (const float r = ripeIn(t, i); r >= 0) now = std::min(now, r);
	const float days = y < 10 && now < 1e5f ? now : next < 1e5f ? next : 30 - y;
	return std::max(1, int(std::ceil(days)));
}
/** So much is taken each day from what is there; answers after how many days it is gone, and fills the line, in days of the average need. `dries`: what the whole of it would gain on each day because it gets drier; `out`: so much more lies far off, and `brings` of it come in each day. */
static float run(float left, const std::vector<float>& need, std::vector<float>& line, const std::vector<float>& dries = {}, float out = 0, float brings = 0)
{
	float all = 0, days = -1;
	const float first = std::max(.001f, left);
	for (float n : need) all += n;
	const float average = std::max(.001f, all / float(need.size()));
	for (size_t d = 0; d < need.size(); ++d)
	{
		const float comes = std::min(out, brings);
		left += comes; out -= comes;
		line.push_back(left / average);
		if (left < need[d] && days < 0) days = float(d) + left / need[d];
		left = std::max(0.f, left - need[d]);
		if (d < dries.size()) left += dries[d] * std::min(1.f, left / first);
	}
	return days >= 0 ? days : std::min(999.f, float(need.size()) + left / average);
}
constexpr float Reach = 25, Hauls = .25f;   // tiles: what lies so near is there when somebody wants it; of the rest one back in four brings a load a day (three to eight loads a day in towns of 24 with nothing left at the hearth)
float farOut(const Town& t, Spot at)
{
	float way = 1e9f;                                                          // to the nearest fire, or to where there will be one
	for (const Building& b : t.buildings) if (b.done && t.def(b).hearth) way = std::min(way, std::hypot(at.x - float(b.x) - .5f * float(t.def(b).w), at.y - float(b.y) - .5f * float(t.def(b).d)));
	if (way > 1e8f) way = std::hypot(at.x - float(t.land.hearthX) - 2.5f, at.y - float(t.land.hearthY) - 2.5f);
	return std::clamp((way - Reach) / 10, 0.f, 1.f);
}
void countHauled(Town& t, const Load& l, Spot to) { t.word.hauled += .5f * l.n * t.defs->goods[size_t(l.good)].burns * (1 - .5f * l.wet) * std::max(0.f, l.far - farOut(t, to)); }
Reckoning countNow(const Town& t, const Customs& so)
{
	Reckoning r;
	r.until = untilHarvest(t);
	const int days = r.until + 6;                                               // the line goes on a little behind the thread
	const int far = r.sees = std::max(days, int(std::ceil(20 - std::fmod(t.day, 20.))));      // the wood has to do for the winter that comes, not for the mild days before it
	const Ahead ahead = ordinary(t, far);
	const std::vector<float>& cold = ahead.cold;

	// Food: heaps and standing crops, each good for so many days; what goes bad first is eaten first.
	struct Lot { float n, from, until; };
	std::vector<Lot> lots;
	const int water = t.defs->good("su"), wood = t.defs->good("odun");
	float drink = 0, eats = 0, full = 0, inBed = 0, seed = 0;
	int bed = 0;
	const Person* ill = nullptr;
	for (const Person& p : t.people)
	{
		const float n = rationOf(t, p, so);
		eats += n; full += rationOf(t, p, {});
		const auto worst = std::max_element(p.body.ill.begin(), p.body.ill.end());
		if (*worst > .7f) ++bed, inBed += n, ill = &p;
	}
	// Bread goes further than grain, and further still with bark in it: as the oven has it, when somebody bakes.
	std::vector<float> baked(t.defs->goods.size(), 1);
	for (const Building& b : t.buildings)
		if (b.done && b.hands > 0)
			for (const Recipe& c : t.def(b).recipes)
			{
				float in = 0, out = 0;
				for (const Amount& a : c.in) if (a.good != water) in += a.n * portions(t, a.good);
				for (const Amount& a : c.out) out += a.n * portions(t, a.good);
				if (in > 0 && out > in && (so.grey || c.id != "boz_ekmek")) for (const Amount& a : c.in) if (a.good != water && portions(t, a.good) > 0) baked[size_t(a.good)] = std::max(baked[size_t(a.good)], out / in);
			}
	std::vector<float> sow(t.defs->goods.size(), 0);
	for (const Crop& c : t.crops) if (c.seed >= 0) sow[size_t(c.seed)] = seedKept(t, c.seed);
	auto food = [&](int good, float loads, float until)
	{
		float n = loads * portions(t, good);
		if (good == water) { drink += n; return; }
		const float kept = std::min(n, sow[size_t(good)]);
		seed += kept; sow[size_t(good)] -= kept; n -= kept;
		if (n > 0) lots.push_back({ n * baked[size_t(good)], 0, until });
	};
	for (const Pile& p : t.piles) food(p.good, p.n, daysLeft(t, p));
	for (const Person& p : t.people) if (p.load.n > 0) { Pile q; q.good = p.load.good; q.fresh = p.load.fresh; q.wet = p.load.wet; food(q.good, p.load.n, daysLeft(t, q)); }
	if (std::fmod(t.day, 20.) >= 10)
		for (const Yard& f : t.yards) if (f.kind == YardKind::Field) for (size_t k = 0; k < f.tiles.size(); ++k)
		{
			// Not in the bowls before it is cut and carried home. That takes three days or what is left of them, each of them costs some of the grain, and one portion of every tile is the seed for the next year.
			const int i = f.tiles[k];
			const float ripe = ripeIn(t, i);
			if (ripe < 0 || ripe >= 8) continue;
			const Crop& c = t.crops[size_t(t.sown[size_t(i)].crop)];
			const float grown = std::max(1.f, t.sown[size_t(i)].grown), from = 1 + std::floor(std::clamp(6 - 3 * grown, 1.f, 3.f) * float(k) / float(f.tiles.size()));
			const float brings = yieldOf(t, i) * (1.5f - .5f * std::min(2.f, grown + (from - .5f) / 3)) / (1.5f - .5f * std::min(2.f, grown)) - (c.seed == c.good && f.crop >= 0 ? 1 : 0);
			if (c.good >= 0 && brings > 0) lots.push_back({ brings * baked[size_t(c.good)], std::ceil(ripe) + from, 1e6f });
		}
	std::sort(lots.begin(), lots.end(), [](const Lot& a, const Lot& b) { return a.until < b.until; });
	const float hidden = t.trust < 40 ? .1f * eats : 0;                        // Customs.cpp: hide()
	eats = std::max(eats + hidden, .01f);
	float lost = 0, eaten = 0;
	r.foodDays = -1;
	for (int d = 0; d < days; ++d)
	{
		float left = 0, need = eats;
		for (Lot& l : lots) { if (l.from > float(d)) continue; if (l.until < float(d)) lost += l.n, l.n = 0; left += l.n; }
		r.food.push_back(left / eats);
		if (r.foodDays >= 0) continue;
		if (left < need) r.foodDays = float(d) + left / need;
		for (Lot& l : lots) if (l.from <= float(d)) { const float n = std::min(l.n, need); l.n -= n; need -= n; eaten += n; }
	}
	if (r.foodDays < 0) { float left = 0; for (const Lot& l : lots) left += l.n; r.foodDays = std::min(float(far), float(days) + left / eats); }
	const bool hungry = r.foodDays < float(r.until);
	static const char* const Bowls[3] = { "full bowls", "lean bowls", "thin bowls" };
	const std::string lying = many(bed, "{0} in bed, who eats and can't work", "{0} in bed, who eat and can't work");
	r.whyFood = sorted({ part(t, raised(tr(int(t.people.size()) - bed == 1 ? "{0} mouth, {1}{2}" : "{0} mouths, {1}{2}", spelled(int(t.people.size()) - bed), Bowls[so.ration], so.grey ? ", gray bread" : "")), eaten * (1 - (inBed + hidden) / eats) / 16, hungry && so.ration == 0 ? "bowls_full" : nullptr),
		part(t, lying, eaten * inBed / eats / 16), part(t, "What goes bad before somebody eats it", lost / 16, "spoiled"), part(t, "What never reaches the table", eaten * hidden / eats / 16, "hid"), part(t, "What is kept to be sown", seed / 16) });
	if (ill) for (Part& p : r.whyFood) if (p.text == lying) p.cause = ill->body.why[size_t(std::max_element(ill->body.ill.begin(), ill->body.ill.end()) - ill->body.ill.begin())], p.x = ill->x, p.y = ill->y;

	// Water: as long as the stream runs, everybody fetches what they drink.
	std::vector<float> thirst, fire(size_t(far), 0.f);
	int frozen = 0;
	for (int d = 0; d < days; ++d) thirst.push_back(streamOpen(cold[size_t(d)]) ? 0 : full), frozen += !streamOpen(cold[size_t(d)]);
	std::vector<float> line;
	const float shut = run(drink, thirst, line);
	r.waterDays = std::min(float(far), frozen && shut < float(days) ? shut : std::max(float(days), drink / std::max(.01f, full)));
	for (float& l : line) l = std::min(999.f, frozen ? l * float(frozen) / float(days) : drink / std::max(.01f, full));
	r.water = line;
	r.whyWater = sorted({ part(t, many(int(t.people.size()), "{0} mouth", "{0} mouths"), full * float(std::max(1, frozen)) / 12), part(t, tr(frozen == 1 ? "The stream, frozen for {0} day" : "The stream, frozen for {0} days", spelled(frozen)), frozen ? .02f : 0, "stream_frozen") });

	// Fuel: who burns how much on each of these days, from the heaps and from what lies on the fires.
	enum Who { Houses, Common, Sick, Oven, Works, Watch, Sites, Dead, Users };
	std::array<std::vector<float>, Users> by;
	by.fill(std::vector<float>(size_t(far), 0.f));
	float left = 0, wet = 0, roofed = 0, loads = 0, damp = 0, out = 0, brings = 0, there = 0;
	const double year = std::fmod(t.day, 20.);
	const bool frost = year >= 8 || (year < 4 && t.day >= 20);                 // in summer there is time to bring it all
	auto away = [&](const Pile& p) { return !frost || t.building(p.building) ? 0.f : farOut(t, { p.x, p.y }); };
	auto heap = [&](int good, float n, float w, bool roof, bool far_)
	{
		const float worth = n * t.defs->goods[size_t(good)].burns;
		if (worth > 0 && far_) out += worth * (1 - .5f * w), there += n, loads += n, damp += w > .3f ? n : 0;
		else if (worth > 0) left += worth * (1 - .5f * w), wet += .5f * worth * w, roofed += roof ? .5f * worth * w : 0, loads += n, damp += w > .3f ? n : 0;
	};
	for (const Pile& p : t.piles) if (const Building* b = t.building(p.building); !b || b->done) { const float a = away(p); heap(p.good, p.n * (1 - a), p.wet, b != nullptr, false); heap(p.good, p.n * a, p.wet, b != nullptr, true); }
	for (const Person& p : t.people) if (p.load.n > 0) heap(p.load.good, p.load.n, p.load.wet, false, false);
	// In autumn what they could bring, in the frost what they do bring: then most have to do with other things, and the way is long.
	if (there > 0) for (const Person& p : t.people) brings += Hauls * bears(p) * out / there;
	const float does = year < 4 ? 1 : std::clamp((float(year) - 13) / 2, 0.f, 1.f);
	brings += does * (std::min(brings, t.word.hauled) - brings);
	// Under a roof it dries in six days or so, in the open only when what falls is snow.
	std::vector<float> dries(size_t(days), 0.f);
	float drying = 0;
	for (int d = 0; d < days; ++d)
	{
		if (d < 6) dries[size_t(d)] += roofed / 6;
		if (cold[size_t(d)] > .5f && ++drying <= 6) dries[size_t(d)] += (wet - roofed) / 6;
	}
	for (const FireAt& f : t.fires) if (f.state != FireAt::Out) left += f.fuel * (1 - .5f * f.green + f.coal);      // what lies in a dead hearth warms nobody
	int houses = 0;
	std::string cooks;                                                       // the houses that make food over a fire, by name
	for (const Building& b : t.buildings)
	{
		const BuildingDef& d = t.def(b);
		if (!b.done)
		{
			for (const Amount& a : d.cost) if (a.good == wood && b.built < 1) by[Sites][0] += std::max(0.f, a.n - lies(t, b.id, wood));      // it lies there in heaps until the house stands
			continue;
		}
		const bool kept = keptAtNight(t, b, so), bakes = std::any_of(d.recipes.begin(), d.recipes.end(), [&](const Recipe& c) { return std::any_of(c.out.begin(), c.out.end(), [&](const Amount& a) { return portions(t, a.good) > 0; }); });
		const Who who = d.id == "ocak" ? Common : d.kind == "ev" ? Houses : d.beds > 0 ? Sick : bakes ? Oven : Works;
		const bool lived = who != Houses || std::any_of(t.households.begin(), t.households.end(), [&](const Household& h) { return h.home == b.id; });
		houses += who == Houses && kept;
		if (who == Oven && cooks.find(d.name) == std::string::npos) cooks = cooks.empty() ? tr("The {0}", d.name) : tr("{0} and the {1}", cooks, d.name);
		const float more = recipeEats(t, b);
		std::array<float, 10> burns{};
		if (lived) for (size_t k = 0; k < 10; ++k) burns[k] = eatsADay(t, b, .05f + .1f * float(k), kept);
		for (size_t i = 0; i < size_t(far); ++i) by[who][i] += std::inner_product(burns.begin(), burns.end(), ahead.share[i].begin(), more);
	}
	for (float& n : by[Watch]) n += .2f * float(so.watch);                     // whoever sits up does not sit by ash: half the night or all of it
	if (!so.spring || std::fmod(t.day, 20.) < 15) for (const Grave& g : t.graves) by[Dead][0] += g.burnt || g.tile >= 0 ? 0 : rule(t, "ash_bed")["wood"].num();
	for (const auto& w : by) for (size_t i = 0; i < w.size(); ++i) fire[i] += w[i];
	// As long as nobody has a hearth, the one is counted that they will need.
	if (const int o = t.defs->building("ocak"); o >= 0 && std::none_of(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return b.done && t.def(b).hearth; }))
	{
		Building one;
		one.def = o; one.x = t.land.hearthX; one.y = t.land.hearthY; one.done = true;
		for (size_t i = 0; i < size_t(far); ++i) for (size_t k = 0; k < 10; ++k) fire[i] += ahead.share[i][k] * eatsADay(t, one, .05f + .1f * float(k), true);
	}
	r.fuelNights = std::min(float(far), run(left, fire, r.fuel, dries, out, brings));
	r.fuel.resize(size_t(days));
	r.night = std::accumulate(fire.begin(), fire.end(), 0.f) / float(std::max<size_t>(1, fire.size()));
	std::vector<float> all;
	r.fuelAll = out > 0 ? std::min(float(far), run(left + out, fire, all, dries)) : r.fuelNights;
	float beams = 0, burn = 0;
	for (const Pile& p : t.piles) if (const Building* b = t.building(p.building); b && !b->done) beams += p.n * t.defs->goods[size_t(p.good)].burns * (1 - .5f * p.wet);
	for (const Who w : { Houses, Common, Sick, Oven, Watch }) burn += by[w][0];
	r.tonight = (left + std::min(out, brings) + beams) / std::max(.01f, burn);
	std::array<float, Users> burnt{};
	for (size_t w = 0; w < Users; ++w) for (int i = 0; i < std::min(r.until, int(std::ceil(r.fuelNights))); ++i) burnt[w] += by[w][size_t(i)];
	const bool cold_ = r.fuelNights < float(r.until);
	const float share = damp / std::max(.01f, loads);
	r.whyFuel = sorted({ part(t, so.hearths == 1 ? many(houses, "{0} house with a fire, and the neighbors in it", "{0} houses with a fire, and the neighbors in them") : many(houses, "{0} house with a fire of its own", "{0} houses with a fire of their own"), burnt[Houses], cold_ && so.hearths == 0 ? "hearths_many" : nullptr),
		part(t, "The Common Hearth", burnt[Common]), part(t, "The Sick Room", burnt[Sick]), part(t, cooks, burnt[Oven]), part(t, "Kilns and forges", burnt[Works], "kilns_ate"), part(t, "The watch fire", burnt[Watch]), part(t, "What is being built", burnt[Sites]), part(t, "The fires for the dead", burnt[Dead]),
		part(t, tr("{0} is wet: it smokes and gives half", share < .3f ? "Some of it" : share < .45f ? "A third of it" : share < .7f ? "Half of it" : "Most of it"), wet, "wood_wet"), part(t, tr("What lies so far out that a load of it is half a day's work"), out, "wood_far") });
	for (Part& p : r.whyFuel) if (p.text == "What is being built") p.would = "One house finished before the next is begun.";
	return r;
}
std::string countSays(const Town& t, const Reckoning& r)
{
	struct End { bool wood; float days; };
	std::vector<End> ends{ { false, r.foodDays }, { true, r.fuelNights } };
	std::stable_sort(ends.begin(), ends.end(), [](const End& a, const End& b) { return a.days < b.days; });
	const float until = float(r.until);
	auto name = [](const End& e) { return std::string(e.wood ? "the wood" : "the food"); };
	if (r.waterDays < until && r.waterDays <= ends[0].days) return r.waterDays < 1 ? "The water ends today." : r.waterDays < 2 ? "The water ends tomorrow." : "There isn't enough water for the days when the stream is frozen.";
	// No harvest comes by itself: without a field "before the harvest" would promise one. From autumn on it is the next year's, and in summer an empty field may have been cut already.
	if (t.winter && t.season() < 2 && std::none_of(t.yards.begin(), t.yards.end(), [&](const Yard& y) { return y.kind == YardKind::Field && (t.season() || std::any_of(y.tiles.begin(), y.tiles.end(), [&](int i) { return t.sown[size_t(i)].crop >= 0; })); }))
	{
		const std::string none = t.season() ? "Nothing was sown this spring" : "Nothing is sown yet";
		const int n = int(r.foodDays);
		if (r.sees && n >= r.sees) return none + ".";
		return tr(n < 1 ? "{0}, and the food ends today." : n < 2 ? "{0}, and the food ends tomorrow." : "{0}, and the food ends in {1} days.", none, spelled(n));
	}
	if (ends[0].days >= until + 2) return "Everything lasts until the next harvest.";
	if (ends[0].days >= until) return raised(tr("{0} just about lasts until the next harvest.", name(ends[0])));
	auto much = [&](const End& e) { const int n = r.until - int(e.days); return tr(e.wood ? n == 1 ? "{0} night" : "{0} nights" : n == 1 ? "{0} day" : "{0} days", spelled(n)); };
	auto soon = [&](const End& e) { return e.days < 2 || (e.days < 4 && until - e.days > e.days); };
	auto says = [&](const End& e)
	{
		// Outside winter an empty woodpile is what a day begins with, and somebody goes to the forest; in winter it is the end. Unless it is only the building that wants more than there is.
		if (e.wood && e.days < 1) return tr(r.tonight >= 1 ? "the building takes tonight's wood" : t.season() == 3 ? "there isn't enough wood for tonight" : "tonight's wood isn't in yet");
		return tr(!soon(e) ? "{0} ends {1} before the harvest" : e.days < 1 ? "{0} ends today" : e.days < 2 ? "{0} ends tomorrow" : "{0} ends in {2} days", name(e), much(e), spelled(int(e.days)));
	};
	if (const int more = int(r.fuelAll) - int(r.fuelNights); ends[0].wood && more > 0)
	{
		const int n = int(r.fuelNights);
		const std::string s = raised(tr(n < 1 ? "Not a night's wood at the hearth, {1} more far out in the woods." : n == 1 ? "{0} night at the hearth, {1} more far out in the woods." : "{0} nights at the hearth, {1} more far out in the woods.", spelled(n), spelled(more)));
		return ends[1].days < until ? s + " " + raised(says(ends[1])) + "." : s;
	}
	const std::string s = raised(says(ends[0]));
	return ends[1].days >= until ? s + "." : soon(ends[0]) || soon(ends[1]) ? tr("{0}, and {1}.", s, says(ends[1])) : tr("{0}, {1} {2}.", s, name(ends[1]), much(ends[1]));
}
/** The morning says what the Count knows, as long as something can still be done about it. In winter: the wood won't do for the night; not again within three days unless there was enough in between. Once a year, on the morning after the Tally: full bowls won't last. */
static void warn(Town& t)
{
	const double year = std::fmod(t.day, 20.);
	if (year < 13 || t.people.empty()) return;
	const Reckoning& r = t.reckoning;
	Word& w = t.word;
	auto with = [&](int ration, int hearths) { Customs c = t.customs; c.ration = ration; c.hearths = hearths; return countNow(t, c); };
	if (r.tonight >= 1) w.woodTold = -9;
	else if (year >= 15 && t.day - w.woodTold >= 3)
	{
		w.woodTold = t.day;
		const bool common = std::any_of(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return b.done && t.def(b).id == "ocak"; });
		const bool cut = std::any_of(t.yards.begin(), t.yards.end(), [](const Yard& y) { return y.kind == YardKind::Wood; });
		const int so = t.customs.hearths;
		const float second = so < 1 ? with(t.customs.ration, 1).tonight : r.tonight, one = so < 2 && common ? with(t.customs.ration, 2).tonight : second;
		const bool none = one < .3f;
		const char* would = r.fuelAll >= r.fuelNights + 1 ? "There's more far out: what is carried in before dark is what burns." : cut ? "What is cut before dark is what burns." : "Only standing trees give any now.";      // what lies outside is frozen to the ground
		if (none) {}
		else if (so < 1 && second >= 1) would = "With every second hearth it lasts until morning.";
		else if (so < 2 && common) would = one >= 1 ? "With one fire for everybody it lasts until morning." : "Around one fire for everybody it lasts longest.";
		else if (so < 1) would = "With every second hearth it lasts longer.";
		tell(t, Notice::Say, "The woodpile", tr(none ? "There's hardly any wood left for tonight." : "There isn't enough wood for tonight.") + " " + tr(would));
	}
	if (t.customs.ration == 0 && r.foodDays < float(r.until) && t.day - w.foodTold >= 9)
	{
		w.foodTold = t.day;
		const int ends = r.until - int(r.foodDays);
		std::string would = "With lean ones it lasts.";
		// Before the harvest smaller bowls save nothing: people look for food by what the bowls need, so somebody goes later and brings less.
		if (std::fmod(t.day, 20.) < 10) would = "What people find until then isn't counted.";
		else if (const float lean = with(1, t.customs.hearths).foodDays; lean < float(r.until))
		{
			const float thin = with(2, t.customs.hearths).foodDays;
			const int more = int(thin) - int(r.foodDays);
			would = thin >= float(r.until) ? "With thin ones it lasts." : more < 1 ? "Only what is found now can change that." : tr(more == 1 ? "Thin ones carry it {0} day further." : "Thin ones carry it {0} days further.", spelled(more));
		}
		tell(t, Notice::Say, "The store", tr(ends == 1 ? "With full bowls it's empty {0} day before the harvest." : "With full bowls it's empty {0} days before the harvest.", spelled(ends)) + " " + tr(would));
	}
}
void countMorning(Town& t) { t.reckoning = countNow(t, t.customs); warn(t); }
/** The finished building whose beams burn longest, but nobody's bed as long as there is another. */
static const Building* beamsOf(const Town& t, float& loads)
{
	const Building* best = nullptr;
	loads = 0;
	for (const Building& b : t.buildings)
	{
		const BuildingDef& d = t.def(b);
		if (!b.done || d.id == "ocak") continue;
		float n = 0;
		for (const Amount& a : d.cost) n += a.n * t.defs->goods[size_t(a.good)].burns;
		const bool beds = d.beds > 0;
		if (n > 0 && (!best || (beds != (t.def(*best).beds > 0) ? !beds : n > loads))) best = &b, loads = n;
	}
	return best;
}
/** Between the empty woodpile and the first grave: somebody is half frozen and what there is won't feed the fires tonight. Once until everybody is warm again: who and where, for how many it is the second day, and the one thing that still helps this evening. Whoever freezes beside a full woodpile is told of from the second day on and a little later, with what keeps them cold: from .4 on it would be said in ten towns more of 80, where it went no further. */
void countHour(Town& t)
{
	t.word.hauled *= 1 - 1 / 48.f;                                             // countHauled adds half of it: together the mean of two days
	t.reckoning = countNow(t, t.customs);                                      // the bar and the Tally say the same at any hour
	Word& w = t.word;
	auto cold = [](const Person& p) { return p.body.ill[size_t(Ill::Cold)]; };
	const Person* p = nullptr;
	int more = 0;
	bool all = true;                                                           // are warm
	const bool lasts = t.reckoning.tonight >= 1;
	for (const Person& q : t.people)
	{
		const bool since = q.body.chilled >= 0 && int(q.body.chilled) < int(t.day);
		all &= q.body.chilled < 0 && cold(q) < .2f;                            // a mild afternoon is not the end of it
		more += since;
		if (q.stage >= Stage::Young && (lasts ? since : q.body.chilled >= 0) && (!p || cold(q) > cold(*p))) p = &q;
	}
	if (all) w.coldTold = w.coldWhy = false;
	if (w.coldTold || (lasts && w.coldWhy) || !p || cold(*p) < (lasts ? .5f : .4f)) return;
	(lasts ? w.coldWhy : w.coldTold) = true;
	more -= int(p->body.chilled) < int(t.day);

	const Building* in = p->task.there ? t.building(p->task.place) : nullptr;
	const char* where = !in || !in->done ? "{0} is freezing outside" : in->id == p->home ? "{0} is freezing at home" : t.def(*in).lee <= 0 ? "{0} is freezing by the {1}" : "{0} is freezing in the {1}";
	std::string text = !more ? lasts ? "" : tr("The weakest won't live through another such night.") + " " : (more + 1 == int(t.people.size()) ? tr(lasts ? "Nobody has been warm since yesterday." : "Nobody has been warm since yesterday, and the weakest won't live through another such night.")
		: lasts ? many(more, "{0} more hasn't been warm since yesterday.", "{0} more haven't been warm since yesterday.") : many(more, "{0} more hasn't been warm since yesterday, and the weakest won't live through another such night.", "{0} more haven't been warm since yesterday, and the weakest won't live through another such night.")) + " ";
	const auto hearth = std::find_if(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return b.done && t.def(b).id == "ocak"; });
	Customs one = t.customs;
	one.hearths = 2;
	float loads = 0;
	const Building* house = beamsOf(t, loads);
	const float nights = hearth == t.buildings.end() ? 0 : loads / std::max(.01f, eatsADay(t, *hearth, t.weather().cold, true));      // in one fire, which is where most sleep by then
	int jump = -1;
	if (lasts)
	{
		// There is wood, and still. When half the town is cold it is the fires, else what this one's own chain of causes says.
		int from = p->body.why[size_t(Ill::Cold)];
		bool embers = false;
		if (2 * more >= int(t.people.size()) && std::none_of(t.fires.begin(), t.fires.end(), [](const FireAt& f) { return f.state >= FireAt::Low; }))
		{
			for (const FireAt& f : t.fires)
			{
				if (f.building >= 0 && f.why > 0) from = f.why, embers = false;
				else if (hearth != t.buildings.end() && f.building == hearth->id && f.state == FireAt::Embers) embers = from == p->body.why[size_t(Ill::Cold)];
			}
		}
		std::vector<Part> why = chainOf(t, from);
		if (!why.empty() && causeAt(t, from)->key == "cold") why.erase(why.begin());      // the title has said that
		if (embers) text += tr("At night the Common Hearth lies in embers, and no other fire burns.");
		else if (why.empty()) { w.coldWhy = false; return; }
		else text += (why.size() > 1 ? why[0].text + " " : "") + why.back().text;
	}
	else if (t.customs.hearths < 2 && hearth != t.buildings.end() && countNow(t, one).tonight >= 1) text += tr("The wood lasts one fire until morning: everybody to the Common Hearth."), jump = hearth->id;
	else if (nights >= 1)
	{
		const bool several = std::count_if(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return b.done && b.def == house->def; }) > 1;
		const int n = int(nights);
		text += tr(several ? "Take down one {0}: its beams burn {1}." : "Take down the {0}: its beams burn {1}.", t.def(*house).name, nights >= 20 - std::fmod(t.day, 20.) ? "until the thaw" : tr(n == 1 ? "for {0} night" : "for {0} nights", spelled(n)));
	}
	else text += tr(t.reckoning.fuelAll >= t.reckoning.fuelNights + 1 ? "The wood lies too far out: only what is carried in before dark can still burn." : "Only what is cut before dark can still burn.");
	tell(t, Notice::Say, tr(where, p->name, in ? t.def(*in).name : ""), text, jump, p->id);
}

// ---- the end

/** What so many graves began with, most first: the last cause of each chain (`from` 1: the one before it) that isn't about the body itself. */
static std::vector<Part> beganWith(const Town& t, size_t from)
{
	std::vector<Part> all;
	std::vector<std::string> keys;
	for (const Grave& g : t.graves)
	{
		std::vector<const Cause*> chain;
		for (const Cause* c = causeAt(t, g.why); c; c = causeAt(t, c->because)) chain.push_back(c);
		if (chain.size() < from + 2) continue;                                 // of old age, or nobody wrote down why
		const Cause& c = *chain[chain.size() - 1 - from];
		const size_t k = size_t(std::find(keys.begin(), keys.end(), c.key) - keys.begin());
		if (k == keys.size())
		{
			keys.push_back(c.key); all.push_back({ causeSays(t, c, true), 0, g.why, c.x, c.y });
			for (const Json& j : t.defs->file("causes")["causes"].list) if (j["key"].str() == c.key) all.back().would = j["would"].str();
		}
		++all[k].much;
	}
	std::stable_sort(all.begin(), all.end(), [](const Part& a, const Part& b) { return a.much > b.much; });
	return all;
}
void lastGone(Town& t, const std::string& sailed)
{
	static const char* const Which[] = { "first", "second", "third", "fourth", "fifth", "sixth", "seventh", "eighth", "ninth", "tenth" };
	static const char* const Seasons[] = { "spring", "summer", "autumn", "winter" };
	const Json& says = t.defs->file("story")["ending"];
	Ending& e = t.ending;
	const Grave* last = sailed.empty() && !t.graves.empty() ? &t.graves.back() : nullptr;
	e.day = last ? last->died : t.day;
	e.grave = last ? last->id : -1;
	const auto hearth = std::find_if(t.buildings.begin(), t.buildings.end(), [&](const Building& b) { return b.done && t.def(b).id == "ocak"; });
	const Spot at = hearth == t.buildings.end() ? Spot{ t.land.hearthX + 2.5f, t.land.hearthY + 2.5f } : middle(t, *hearth);
	e.x = at.x; e.y = at.y;

	const int year = int(e.day / 20), dead = int(t.graves.size());
	std::string text = says[!e.left ? "all" : dead ? "both" : "none"].str();
	auto fill = [&](const std::string& mark, const std::string& with) { if (const size_t k = text.find(mark); k != std::string::npos) text.replace(k, mark.size(), with); };
	fill("{n}", spelled(dead + e.left)); fill("{dead}", spelled(dead)); fill("{left}", spelled(e.left));
	fill("{day}", tr(Which[int(e.day) % 5])); fill("{season}", (year < 10 ? tr(Which[year]) + " " : "") + tr(Seasons[int(e.day / 5) % 4]));
	const std::vector<Part> chain = last ? chainOf(t, last->why) : std::vector<Part>();
	e.title = says["title"].str();
	e.text = (last ? chain.empty() ? tr("{0} died.", last->name) : chain[0].text : tr("{0} took the boat.", sailed)) + " " + text + " " + says["after"].str();
	e.causes = beganWith(t, 0);
	if (e.causes.size() < 2) for (const Part& p : beganWith(t, 1)) if (e.causes.size() < 2 && !p.would.empty()) e.causes.push_back(p);
	if (e.causes.size() > 3) e.causes.resize(3);
	t.requests.clear(); t.rites.clear(); t.decided.clear(); t.ringing = {};
}
Json endingWrite(const Town& t)
{
	const Ending& e = t.ending;
	Json causes = Json::array();
	for (const Part& p : e.causes) causes.push(Json::object().set("text", p.text).set("much", p.much).set("cause", p.cause).set("x", p.x).set("y", p.y).set("would", p.would));
	return Json::object().set("day", e.day).set("title", e.title).set("text", e.text).set("causes", causes).set("grave", e.grave).set("x", e.x).set("y", e.y).set("left", e.left);
}
void endingRead(Town& t, const Json& j)
{
	Ending& e = t.ending = {};
	e.left = std::max(0, j["left"].whole());
	if (!t.people.empty()) return;
	if (!j.has("title") || j["title"].str().empty()) { if (!t.graves.empty()) lastGone(t, ""); return; }      // from before this was kept
	e.day = j["day"].number; e.title = j["title"].str(); e.text = j["text"].str(); e.grave = j["grave"].whole(-1); e.x = j["x"].num(-1); e.y = j["y"].num(-1);
	for (const Json& q : j["causes"].list) e.causes.push_back({ q["text"].str(), q["much"].num(), q["cause"].whole(-1), q["x"].num(-1), q["y"].num(-1), q["would"].str() });
}

// ---- why

static const char* const IllNames[size_t(Ill::Count)] = { "Hunger", "Thirst", "Cold", "Tired", "The lungs", "The belly", "Fever", "A wound", "Grief" };
/** What a body lacks. Its numbers are worked out in Lives; here they are only named, with the cause that was written down for each. */
static std::vector<Part> bodyWhy(const Town& t, const Person& p, const std::string& what)
{
	std::vector<Part> all;
	auto ill = [&](Ill i) { if (const float n = p.body.ill[size_t(i)]; n > .02f) all.push_back({ IllNames[size_t(i)], n, p.body.why[size_t(i)], p.x, p.y }); };
	if (what == "strength") { for (size_t i = 0; i < size_t(Ill::Count); ++i) ill(Ill(i)); return all; }
	if (what == "watered") { ill(Ill::Thirst); return all; }
	if (what == "rested") { ill(Ill::Tired); return all; }
	if (what == "fed")
	{
		ill(Ill::Hunger);
		static const char* const Bowls[3] = { "", "A lean bowl", "A thin bowl" };
		const float full = rationOf(t, p, {}), gets = rationOf(t, p, t.customs);
		if (gets < full) all.push_back(part(t, Bowls[std::clamp(int(std::lround((full - gets) / full * 4)), 1, 2)], (full - gets) / full, "bowls_thin"));
		return all;
	}
	if (what != "warm") return all;
	// The cold of this hour, and below 0 what holds against it: as Lives works it out.
	ill(Ill::Cold);
	const size_t i = Land::at(int(p.x), int(p.y));
	const Building* room = p.task.there ? t.building(p.task.place) : nullptr;
	const Weather w = t.weather();
	int others = 0;
	if (room) for (const Person& q : t.people) others += q.id != p.id && q.task.there && q.task.place == room->id;
	all.push_back({ "The frost", w.cold, -1, p.x, p.y });
	if (!room) all.push_back({ "The wind, out in the open", .25f * w.wind * (1 - t.fields.lee[i]), -1, p.x, p.y });
	all.push_back({ "Fire nearby", -t.fields.fire[i], -1, p.x, p.y });
	all.push_back({ others == 1 ? "Somebody else in the room" : "Others in the room", -std::min(.3f, .05f * float(others)) * (t.fields.fire[i] > .05f ? 1 : .5f), -1, p.x, p.y });
	if (p.task.there && p.task.what != Do::Sleep && p.task.skill != Skill::Count) all.push_back({ "Work", -.15f, -1, p.x, p.y });
	return all;
}
static std::vector<Part> fireWhy(const Town& t, const Building& b)
{
	const FireAt* f = fireOf(t, b.id);
	if (!f || f->state == FireAt::Out) return { { "Nobody has lit it.", 1, f ? f->why : -1, float(b.x) + 1.5f, float(b.y) + 1.5f } };
	const int hours = int(hoursLeft(*f));
	std::vector<Part> all{ { hours < 1 ? "Almost nothing lies on it" : tr(hours == 1 ? "What lies on it lasts for {0} hour" : "What lies on it lasts for {0} hours", spelled(hours)), std::max(.02f, float(hours)), f->why, f->x, f->y } };
	if (f->green > .1f) all.push_back(part(t, "Green wood: it smokes and gives half", float(hours) * f->green, "wood_wet"));
	if (f->banked) all.push_back({ "It lies under ash until morning", .5f, -1, f->x, f->y });
	return all;
}
/** What a field brings against what it could: what it lacks takes its part in turn (Yards.cpp: yieldOf). */
static std::vector<Part> yieldWhy(const Town& t, const Yard& y)
{
	if (y.kind != YardKind::Field || y.tiles.empty()) return {};
	float strength = 0, depth = 0, tended = 0, grown = 0, fair = 0, sown = 0;
	const float n = float(y.tiles.size());
	for (int i : y.tiles)
	{
		const Sown& s = t.sown[size_t(i)];
		strength += std::sqrt(t.fields.strength[size_t(i)]) / n; depth += std::sqrt(t.fields.depth[size_t(i)]) / n;
		if (s.crop >= 0) ++sown, tended += std::min(2.f, s.tended), grown += std::min(1.f, s.grown), fair += s.fair;
	}
	std::vector<Part> all{ part(t, "Tired soil", 1 - strength, "soil_tired"), part(t, "Thin soil", 1 - depth, "soil_gone"), Part{ sown > 0 ? "Tiles without a seed" : "Nothing is sown here", 1 - sown / n } };
	all[2].would = sown > 0 ? "A smaller field, or more seed set aside." : "Sowing it in the first days of spring.";
	if (sown <= 0) return all;
	all.push_back(part(t, "Weeds", grown > .3f * sown ? .4f - .2f * tended / sown : 0, "weeds"));
	const Cause* c = causeAt(t, y.why);
	const char* year = !c ? nullptr : c->key == "parched" ? "Too dry" : c->key == "drowned" ? "Too wet" : c->key == "frosted" ? "Frost" : nullptr;
	all.push_back({ year ? year : "Weather it doesn't like", grown > .1f * sown ? std::max(0.f, 1 - fair / grown) : 0, year ? y.why : -1 });
	return all;
}
std::vector<Part> whyOf(const Town& t, const std::string& what, int id)
{
	if (what == "food") return countNow(t, t.customs).whyFood;
	if (what == "fuel") return countNow(t, t.customs).whyFuel;
	if (what == "water") return countNow(t, t.customs).whyWater;
	std::vector<Part> all;
	if (what == "trust")
		for (const Opinion& o : t.opinions)                                     // the same thing twice is one line
		{
			const auto k = std::find_if(all.begin(), all.end(), [&](const Part& p) { return p.text == o.text; });
			if (k == all.end()) all.push_back({ o.text, o.much, o.cause });
			else k->much += o.much, k->cause = o.cause >= 0 ? o.cause : k->cause;
		}
	else if (const Person* p = t.person(id)) all = bodyWhy(t, *p, what);
	else if (const Building* b = t.building(id); b && what == "fire") all = fireWhy(t, *b);
	else if (const Yard* y = t.yard(id); y && what == "yield") all = yieldWhy(t, *y);
	return sorted(all);
}
}
