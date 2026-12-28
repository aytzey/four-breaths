#ifdef NEFES_TESTS
#include "Village.h"

/** The weather of twenty valleys, and one year of rain, snow and river in two of them. */
/** The year stands the right way up: the coldest days lie in 16 to 20, the mildest in 6 to 10. */
static void year()
{
	double storms = 0, still = 0, windy = 0, ruled = 0, wanted = 0;
	float frozen = 0;
	for (uint32_t seed = 1; seed <= 20; ++seed)
	{
		Plan plan;
		plan.draw(seed);
		wanted += plan.year.steady / 20;
		float mean[3] = {};
		for (int hard = 0; hard < 3; ++hard)
			for (int y = 0; y < 3; ++y)
			{
				float cold[20] = {};
				for (int d = 0; d < 20; ++d) for (int h = 0; h < 24; ++h)
				{
					const Weather w = weatherAt(seed, y * 20 + d + h / 24., hard);
					WANT(w.cold >= 0 && w.cold <= 1 && w.wind >= 0 && w.wind <= 1 && w.rain >= 0 && w.rain <= 1 && w.sun >= 0 && w.sun <= 1 && w.from >= 0 && w.from <= 360);
					cold[d] += w.cold / 24;
					storms += w.wind > .8f; still += w.wind < .12f; frozen += !streamOpen(w.cold);
					if (w.wind > .15f) ++windy, ruled += std::fabs(std::remainder(w.from - plan.year.from, 360.f)) < 35;
				}
				const int most = int(std::max_element(cold, cold + 20) - cold), least = int(std::min_element(cold, cold + 20) - cold);
				WANT(most >= 16); WANT(least >= 6 && least < 10);
				if (most < 16 || least < 6 || least >= 10) printf("seed %u hard %d year %d: coldest day %d, mildest %d\n", seed, hard, y, most, least);
				WANT(std::accumulate(cold + 16, cold + 20, 0.f) > std::accumulate(cold + 6, cold + 10, 0.f) + 1.6f);
				mean[hard] += std::accumulate(cold + 15, cold + 20, 0.f) / 15;
			}
		WANT(mean[0] < mean[1] && mean[1] < mean[2]);
		// Nothing jumps, not over a new year either, and one asks as often as one likes.
		for (double day = 18; day < 23; day += .01)
		{
			const Weather a = weatherAt(seed, day), b = weatherAt(seed, day + .01), c = weatherAt(seed, day);
			WANT(std::fabs(a.cold - b.cold) < .08f && std::fabs(a.wind - b.wind) < .15f && std::fabs(a.rain - b.rain) < .3f && std::fabs(std::remainder(a.from - b.from, 360.f)) < 30);
			WANT(a.cold == c.cold && a.wind == c.wind && a.from == c.from);
		}
	}
	const double all = 20. * 9 * 480;
	printf("storm %.1f%% of all hours, still air %.1f%%, stream frozen %.1f%%; the ruling wind blows in %.0f%% of them, %.0f%% in the plan\n", storms / all * 100, still / all * 100, frozen / all * 100, ruled / windy * 100, wanted * 100);
	WANT(storms / all > .005 && storms / all < .06 && still / all > .01 && frozen / all < .04 && std::fabs(ruled / windy - wanted) < .1);
}

int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	year(); fields(7, 10);
	return Wrong != 0;
}
#endif
