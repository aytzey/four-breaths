#ifdef NEFES_TESTS   // Unreal compiles every .cpp of the module; tests are for tools/test.sh only
#include "Test.h"
using namespace nefes;
int main(int, char** a)
{
	std::string e;
	Json j = Json::parse(R"({"a":[1,-2.5e1,{"b":"ş\u015f\n"}],"c":true,"d":{},"e":[]})", e);
	WANT(e.empty()); WANT(j["a"][1].num() == -25); WANT(j["a"][2]["b"].str() == "şş\n"); WANT(j["yok"]["yok"].num(7) == 7);
	WANT(Json::parse(j.write(), e).write() == j.write());
	for (const char* bad : { "{", "[1,]", "{\"a\" 1}", "[1] 2", "\"x", "", "{\"a\":1" }) { Json::parse(bad, e); WANT(!e.empty()); }
	WANT(unionOf({ 3, 2, 0, 0 }) == Union::Buhar); WANT(unionOf({ 3, 1, 0, 0 }) == Union::None); WANT(unionOf({ 2, 2, 2, 2 }) == Union::Four); WANT(unionOf({ 0, 0, 5, 3 }) == Union::Yanki);

	Defs d = readData(a[1]);
	Craft c;
	c.read(d);
	for (const std::string& p : d.problems) std::printf("%s\n", p.c_str());
	WANT(d.problems.empty()); WANT(!d.goods.empty()); WANT(!d.buildings.empty());
	Land one, two;
	one.make(7); two.make(7);
	WANT(one.height == two.height); WANT(one.plants.size() == two.plants.size());
	return Wrong != 0;
}
#endif
