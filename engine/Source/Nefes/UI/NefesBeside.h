#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

/** Where the words on the map stand so that none lies on another. Plain C++ without Unreal; tried by Core/Tests/labels.cpp. All in units of the sheet, 1920 x 1080. */
namespace valley
{
struct Box { float x = 0, y = 0, w = 0, h = 0; };                          // from its left top corner
/** How badly this box lies on those: 0 with a little air all around. */
inline float over(const Box& a, const std::vector<Box>& those)
{
	constexpr float Air = 5;
	float sum = 0;
	for (const Box& b : those)
		if (const float w = std::min(a.x + a.w, b.x + b.w) - std::max(a.x, b.x) + Air, h = std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y) + Air; w > 0 && h > 0) sum += 1000 + w * h;
	return sum;
}
/** The flag that stands with its foot here. */
inline Box flagAt(const Box& foot) { return { foot.x - 8, foot.y - 54, 40, 58 }; }
/** `feet`: where the flags stand, with the size of the words of each. The words stand right of their flag or left of it, at its foot if they can, else a little higher or lower. There are three: every way is tried. */
inline std::vector<Box> beside(const std::vector<Box>& feet, const std::vector<Box>& taken)
{
	std::vector<Box> best(feet.size()), now(feet.size());
	float least = 1e30f;
	std::function<void(size_t, float)> put = [&](size_t i, float cost)
	{
		if (cost >= least) return;
		if (i == feet.size()) { least = cost; best = now; return; }
		const Box& f = feet[i];
		for (int k = 0; k < 18; ++k)
		{
			const int step = k / 2;
			const float up = float((step % 2 ? 1 : -1) * ((step + 1) / 2)) * 22;
			now[i] = { k % 2 ? f.x - 12 - f.w : f.x + 34, f.y + 2 - f.h - up, f.w, f.h };
			float c = cost + std::fabs(up) + float(k % 2) * 10 + over(now[i], taken);
			for (size_t j = 0; j < feet.size(); ++j) if (j != i) c += over(now[i], { flagAt(feet[j]) });
			for (size_t j = 0; j < i; ++j) c += over(now[i], { now[j] });
			put(i + 1, c);
		}
	};
	put(0, 0);
	return best;
}
/** The nearest place above or below where this box lies on nothing, or on as little as can be. */
inline Box clear(const Box& at, const std::vector<Box>& taken)
{
	Box best = at;
	float least = 1e30f;
	for (int k = 0; k < 23; ++k)
	{
		const Box b{ at.x, at.y + float((k % 2 ? -1 : 1) * ((k + 1) / 2)) * 16, at.w, at.h };
		if (const float c = over(b, taken); c < least) least = c, best = b;
		if (least <= 0) break;
	}
	return best;
}
}
