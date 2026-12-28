#ifdef NEFES_TESTS
#include "Test.h"
#include "../Calling.h"
#include <cmath>

/** Callers at work (docs/CALLERS.md). */
using namespace nefes;
static Defs D;
static Craft C;

static Town town(uint32_t seed = 7)
{
	Town t;
	t.start(D, C, seed, Folk::Kor, 0, 1);
	for (int m = 0; m < 30; ++m) t.tick(1. / 1440);                            // the first calling is known
	return t;
}
/** One caller only, who stands by the fire. */
static Person& only(Town& t, Folk breath)
{
	Person* one = nullptr;
	for (Person& p : t.people) if (p.caller = false; !one && p.stage == Stage::Grown) one = &p;
	one->caller = true; one->breath = breath; one->body = {}; one->x = t.land.hearthX + 4.5f; one->y = t.land.hearthY + 4.5f;
	return *one;
}
/** An empty ring on a face and a "no" are the same thing, and nobody rings who cannot call. */
static void left()
{
	Town t = town();
	int warm = 0;
	while (D.callings[size_t(warm)].id != "sicak_eller") ++warm;
	Person& p = only(t, Folk::Ortak);
	WANT(calls(p) && breathOf(p) == Folk::Kor && callingLeft(t, p) > .99f);
	for (FireAt& f : t.fires) f.fuel = 5, f.state = FireAt::Burning;
	const std::vector<Spot> stroke{ { p.x + 1, p.y }, { p.x + 4, p.y } };
	Dice dice(3);
	int no = 0, yes = 0;
	for (int k = 0; k < 400; ++k)
	{
		const float tired = dice.between(0, .75f);
		p.body.rested = dice.unit(); p.body.ill[size_t(Ill::Tired)] = tired; p.body.strength = std::max(.01f, 1 - 1.25f * tired);
		const Price is = callingPrice(t, warm, stroke);
		const float takes = is.strain * (.4f + .6f * p.body.rested), has = callingLeft(t, p);
		WANT(is.person == p.id);
		if (std::fabs(takes - has) > 1e-4f) WANT(is.no.empty() == (takes < has));
		++(is.no.empty() ? yes : no);
	}
	std::printf("asked 400 times: %d yes, %d no\n", yes, no);
	WANT(yes > 50 && no > 50);

	// Whoever calls is found as long as it is to be seen, and everything somebody can be at has its line on the page.
	p.body = {};
	t.callings[size_t(warm)].known = true;
	WANT(!callingNow(t, p) && t.call(warm, stroke).empty());
	const Called* now = callingNow(t, p);
	WANT(now && now->calling == warm);
	if (now) t.day = now->shown;
	WANT(!callingNow(t, p) && callingLeft(t, p) < 1);
	WANT(D.file("count")["people"]["does"].list.size() == size_t(Do::Count));

	// The gift is seen in a child, but it can't call yet.
	p.body = {}; p.stage = Stage::Child;
	WANT(!calls(p) && callingPrice(t, warm, stroke).person < 0);
}
/** Somebody of the Emberfolk who grew up with stone calls stone, and no fire. An old save knows only the folk. */
static void breath()
{
	Town t = town();
	int warm = 0, walk = 0;
	while (D.callings[size_t(warm)].id != "sicak_eller") ++warm;
	while (D.callings[size_t(walk)].id != "tas_kaldir") ++walk;
	Person& p = only(t, Folk::Kaya);
	p.post = Post::Rest;
	const std::vector<Spot> stroke{ { p.x + 1, p.y }, { p.x + 4, p.y } };
	WANT(p.folk == Folk::Kor && breathOf(p) == Folk::Kaya);
	WANT(callingPrice(t, warm, stroke).person < 0 && callingPrice(t, walk, stroke).person == p.id);
	const std::string text = t.save();
	Town u;
	WANT(u.load(D, C, text) && u.person(p.id)->breath == Folk::Kaya && u.person(p.id)->post == Post::Rest && u.save() == text);
	std::string old = text;
	for (const char* key : { "\"breath\":2,", "\"breath\":4,", "\"post\":0,", "\"post\":5," }) for (size_t i; (i = old.find(key)) != std::string::npos;) old.erase(i, std::string(key).size());
	WANT(old.size() < text.size() && u.load(D, C, old) && breathOf(*u.person(p.id)) == Folk::Kor && u.person(p.id)->post == Post::Free);
}
int main(int, char** a)
{
	D = readData(a[1]);
	C.read(D);
	left();
	breath();
	return Wrong != 0;
}
#endif
