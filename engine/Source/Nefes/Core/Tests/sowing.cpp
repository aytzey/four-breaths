#ifdef NEFES_TESTS
#include "Test.h"
#include "../../Game/NefesSow.h"

/** What a field begins with that was just drawn by hand, and that a removed place comes back as it was. */
using namespace nefes;
int main(int, char** a)
{
	Defs D = readData(a[1]);
	Craft C;
	C.read(D);
	auto fieldOn = [&](double day, float barley, float beans)
	{
		Town t;
		t.start(D, C, 7, Folk::Kor, 0, 1);
		t.day = day;
		std::vector<int> tiles;
		for (int y = -9; y <= 9; ++y) for (int x = -9; x <= 9; ++x) if (const int i = t.land.hearthX + x, k = t.land.hearthY + y; Land::inside(i, k) && t.land.lie.warm[Land::at(i, k)] < .1f && tiles.size() < 60) tiles.push_back(int(Land::at(i, k)));
		WANT(t.draw(YardKind::Field, tiles) == "");
		const int id = t.yards.back().id;
		t.store[size_t(D.good("arpa"))] = barley; t.store[size_t(D.good("fasulye"))] = beans; t.store[size_t(D.good("kok"))] = 0;
		valley::sowToday(t, id);
		return t.crops[size_t(t.yard(id)->crop)].id;
	};
	WANT(fieldOn(.3, 5, 5) == "arpa");
	WANT(fieldOn(6.5, 5, 5) == "fasulye");       // too late for barley
	WANT(fieldOn(2.3, 0, 5) == "fasulye");       // no seed of it
	WANT(fieldOn(12.3, 5, 5) == "arpa");         // nothing can be sown: as the town had it
	{
		Town t;
		t.start(D, C, 7, Folk::Kor, 0, 1);
		std::vector<int> tiles;
		for (int y = -9; y <= 9; ++y) for (int x = -9; x <= 9; ++x) if (const int i = t.land.hearthX + x, k = t.land.hearthY + y; Land::inside(i, k) && t.land.lie.warm[Land::at(i, k)] < .1f && tiles.size() < 60) tiles.push_back(int(Land::at(i, k)));
		WANT(t.draw(YardKind::Field, tiles) == "");
		const int id = t.yards.back().id;
		WANT(t.setCrop(id, 1) == "" && t.ask(id, 3, 2) == "");
		const size_t k = size_t(t.yard(id)->tiles[5]);
		t.sown[k].crop = 0; t.sown[k].grown = .5f;
		const Yard was = *t.yard(id);
		std::vector<Sown> stood;
		for (int i : was.tiles) stood.push_back(t.sown[size_t(i)]);
		WANT(t.rub(was.tiles) == "" && t.yards.empty() && t.sown[k].crop < 0);
		WANT(valley::giveBack(t, was, stood) == "" && t.yards.size() == 1);
		const Yard& y = t.yards.back();
		WANT(y.name == was.name && y.crop == 1 && y.hands == 3 && y.urgency == 2 && y.tiles.size() == was.tiles.size());
		WANT(t.sown[k].crop == 0 && t.sown[k].grown == .5f);
		// Somebody drew there meanwhile: nothing is overwritten.
		WANT(valley::giveBack(t, was, stood) != "" && t.yards.size() == 1);
	}
	return Wrong != 0;
}
#endif
