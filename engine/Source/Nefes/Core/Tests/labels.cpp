#ifdef NEFES_TESTS
#include "Test.h"
#include "../../UI/NefesBeside.h"
#include "../Plan.h"

/** Three landings close together on the map "Where?": their words never lie on each other, on a flag or on what stands there already. */
using namespace valley;
int main()
{
	nefes::Dice d(7);
	const std::vector<Box> title = { { 800, 0, 320, 110 } };
	for (int n = 0; n < 400; ++n)
	{
		std::vector<Box> feet, all = title;
		const float x = d.between(500, 1400), y = d.between(260, 760);
		for (int i = 0; i < 3; ++i) feet.push_back({ x + d.between(0, 200), y + d.between(0, 200), d.between(120, 250), 24.f * float(1 + d.below(3)) });
		const std::vector<Box> words = beside(feet, title);
		for (size_t i = 0; i < 3; ++i)
		{
			WANT(over(words[i], all) == 0);
			for (size_t j = 0; j < 3; ++j) WANT(i == j || over(words[i], { flagAt(feet[j]) }) == 0);
			all.push_back(words[i]);
		}
	}
	return Wrong != 0;
}
#endif
