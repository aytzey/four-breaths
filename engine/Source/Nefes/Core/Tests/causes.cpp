#ifdef NEFES_TESTS   // Unreal compiles every .cpp of the module; tests are for tools/test.sh only
#include "Test.h"
#include <functional>
#include <map>
#include <set>
using namespace nefes;
/** data/causes.json: every chain of "why?" can be told, comes to an end, and leads to something. */
int main(int, char** a)
{
	std::ifstream in(std::string(a[1]) + "/causes.json"); std::stringstream s; s << in.rdbuf(); std::string e;
	const Json all = Json::parse(s.str(), e)["causes"];
	WANT(e.empty()); WANT(all.size() > 0);
	std::map<std::string, const Json*> by; std::set<std::string> used;
	for (const Json& c : all.list) WANT(by.emplace(c["key"].str(), &c).second);
	auto weather = [&](const std::string& k) { const Json& c = *by[k]; return c["from"].size() == 0 && !c["ours"].yes() && !c["element"].str().empty(); };
	for (const Json& c : all.list)
	{
		const std::string& key = c["key"].str(); const std::string& says = c["says"].str(); const std::string& el = c["element"].str();
		bool ok = !says.empty() && !c["would"].str().empty() && (el.empty() || el == "fire" || el == "water" || el == "earth" || el == "wind");
		for (const char* f : { "says", "then", "would" })   // only what a Cause can fill in
			for (size_t i = c[f].str().find('{'); i != std::string::npos; i = c[f].str().find('{', i + 1))
			{
				const std::string w = c[f].str().substr(i, c[f].str().find('}', i) - i + 1);
				ok = ok && (w == "{ad}" || w == "{yer}" || w == "{mal}" || w == "{n}" || w == "{since}") && std::string(f) != "would";
			}
		bool late = false;   // weather comes last: before it stands what the Keeper could have changed
		for (const Json& f : c["from"].list)
		{
			if (!by.count(f.str())) { std::printf("%s: there is no \"%s\"\n", key.c_str(), f.str().c_str()); ++Wrong; return 1; }
			used.insert(f.str()); ok = ok && !(late && !weather(f.str())); late = late || weather(f.str());
		}
		if (!ok) { std::printf("%s: wrong text, place name, element or order of \"from\"\n", key.c_str()); ++Wrong; }
	}
	std::set<std::string> open;
	std::map<std::string, std::pair<int, int>> links;    // fewest and most sentences
	std::function<std::pair<int, int>(const std::string&)> go = [&](const std::string& k) -> std::pair<int, int>
	{
		if (const auto known = links.find(k); known != links.end()) return known->second;
		if (!open.insert(k).second) { std::printf("%s comes from itself\n", k.c_str()); ++Wrong; return { 0, 0 }; }
		std::pair<int, int> n{ 99, 0 };
		for (const Json& f : (*by[k])["from"].list) { const auto m = go(f.str()); n = { std::min(n.first, m.first), std::max(n.second, m.second) }; }
		open.erase(k);
		return links[k] = { n.second ? n.first + 1 : 1, n.second + 1 };
	};
	for (const Json& c : all.list)
	{
		const std::string& k = c["key"].str(); const auto n = go(k); const bool end = k.rfind("died_", 0) == 0 || k == "left" || k == "hid" || k == "beams";
		WANT(end || used.count(k));                      // a key nothing leads to is never told
		if (end && k != "died_old") { if (n.first < 3) std::printf("%s: %d\n", k.c_str(), n.first); WANT(n.first >= 3); }
	}
	std::printf("%zu causes, the longest chain has %d sentences\n", all.size(), links["left"].second);
	return Wrong != 0;
}
#endif
