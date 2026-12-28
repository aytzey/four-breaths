#pragma once
#include <cmath>
#include "../Core/Town.h"

namespace valley
{
/** A field that was just drawn begins with what can be sown today. Town::draw takes the first crop, whatever the day and the seed. When nothing can be sown it stays with that. */
inline void sowToday(nefes::Town& t, int yard)
{
	const float day = float(std::fmod(t.day, 20.));
	auto now = [&](size_t i) { const nefes::Crop& c = t.crops[i]; return day >= float(c.sowFrom) && day < float(c.sowTo) + 1 && c.seed >= 0 && t.store[size_t(c.seed)] > .01f; };      // as yardsTask asks it
	const nefes::Yard* y = t.yard(yard);
	if (!y || y->kind != nefes::YardKind::Field || (y->crop >= 0 && now(size_t(y->crop)))) return;
	for (size_t i = 0; i < t.crops.size(); ++i) if (now(i) && t.setCrop(yard, int(i)).empty()) return;
}
/** A place that was removed comes back as it was: Town::draw gives the ground, the rest was remembered, `stood` by its tiles. What was built on meanwhile stays built. */
inline std::string giveBack(nefes::Town& t, const nefes::Yard& was, const std::vector<nefes::Sown>& stood)
{
	const size_t before = t.yards.size();
	if (const std::string why = t.draw(was.kind, was.tiles, -1); !why.empty() || t.yards.size() == before) return why;
	nefes::Yard& y = t.yards.back();
	bool taken = false;
	for (const nefes::Yard& o : t.yards) taken |= o.id != y.id && o.name == was.name;
	if (!taken) y.name = was.name;
	y.crop = was.crop; y.spare = was.spare; y.first = was.first; y.takes = was.takes; y.hands = was.hands; y.urgency = was.urgency;
	for (size_t i = 0; i < was.tiles.size(); ++i) if (const size_t k = size_t(was.tiles[i]); t.yardOf[k] == y.id && t.sown[k].name < 0) t.sown[k] = stood[i];
	if (y.kind == nefes::YardKind::Store || y.kind == nefes::YardKind::Drying)
		for (nefes::Pile& p : t.piles) if (p.building < 0 && p.yard < 0 && nefes::Land::inside(int(p.x), int(p.y)) && t.yardOf[nefes::Land::at(int(p.x), int(p.y))] == y.id) p.yard = y.id;
	return "";
}
}
