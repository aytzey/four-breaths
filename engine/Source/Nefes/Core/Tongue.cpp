#include "Tongue.h"
#include "Json.h"
#include <unordered_map>

namespace nefes
{
static std::unordered_map<std::string, std::unordered_map<std::string, std::string>> Tables;

void unlearn() { Tables.clear(); }
bool turkish() { return !Tables.empty(); }
void learn(const std::string& file, const Json& table) { for (const auto& [english, said] : table.fields) if (!said.str().empty()) Tables[file][english] = said.str(), Tables["any"].emplace(english, said.str()); }
void translate(const std::string& file, Json& data)
{
	const auto table = Tables.find(file);
	if (table == Tables.end()) return;
	auto walk = [&](auto& self, Json& j) -> void
	{
		if (j.kind == Json::String) { if (const auto it = table->second.find(j.text); it != table->second.end()) j.text = it->second; }
		for (Json& k : j.list) self(self, k);
		for (auto& [key, k] : j.fields) self(self, k);
	};
	walk(walk, data);
}
std::string tr(const std::string& english)
{
	for (const char* const file : { "code", "any" })
		if (const auto table = Tables.find(file); table != Tables.end())
			if (const auto it = table->second.find(english); it != table->second.end()) return it->second;
	return english;
}
void setIn(std::string& text, const std::string& mark, const std::string& with)
{
	const std::string open = "{" + mark;
	for (size_t at = 0; (at = text.find(open, at)) != std::string::npos;)
	{
		const size_t after = at + open.size(), end = text.find('}', after);
		if (end == std::string::npos) return;
		if (after != end && text[after] != ':') { at = end; continue; }        // {n} is not the beginning of {name}
		const std::string word = after == end ? with : ended(with, text.substr(after + 1, end - after - 1));
		text.replace(at, end + 1 - at, word);
		at += word.size();
	}
}
std::string filled(const std::string& english, std::initializer_list<std::string> with)
{
	std::string s = tr(english);
	int n = 0;
	for (const std::string& w : with) setIn(s, std::to_string(n++), tr(w));
	return s;
}

// ---------------------------------------------------------------- Turkish letters, as UTF-8: each of them has two bytes
static constexpr const char* Large[] = { "\xC3\x87", "\xC4\x9E", "\xC4\xB0", "\xC3\x96", "\xC5\x9E", "\xC3\x9C" };   // C, G, I with a dot, O, S, U
static constexpr const char* Small[] = { "\xC3\xA7", "\xC4\x9F", "i", "\xC3\xB6", "\xC5\x9F", "\xC3\xBC" };
static const std::string Dotless = "\xC4\xB1";

std::string raised(std::string s)
{
	if (s.empty()) return s;
	if (turkish())
	{
		if (s.rfind(Dotless, 0) == 0) return "I" + s.substr(2);
		for (size_t k = 0; k < 6; ++k) if (const std::string is = Small[k]; s.rfind(is, 0) == 0) return Large[k] + s.substr(is.size());
	}
	if (s[0] >= 'a' && s[0] <= 'z') s[0] = char(s[0] - 32);
	return s;
}
std::string lowered(std::string s)
{
	std::string all;
	for (size_t i = 0; i < s.size(); ++i)
	{
		size_t k = 0;
		while (k < 6 && s.compare(i, 2, Large[k]) != 0) ++k;
		if (k < 6) all += Small[k], ++i;
		else if (s[i] == 'I' && turkish()) all += Dotless;
		else all += s[i] >= 'A' && s[i] <= 'Z' ? char(s[i] + 32) : s[i];
	}
	return all;
}
std::string ended(const std::string& name, const std::string& ending)
{
	const std::string s = lowered(name);
	// The last vowel: after a back one comes a, after a front one e; after a round one u where the others have i.
	int vowels = 0;
	bool back = false, round = false, open = false;                            // open: it ends in one
	const size_t gap = s.rfind(' '), word = gap == std::string::npos ? 0 : gap + 1;
	for (size_t i = s.size(); i-- > word;)
	{
		const std::string two = i > word ? s.substr(i - 1, 2) : "";
		const bool dotless = two == Dotless, soft = two == Small[3] || two == Small[5];
		if (!dotless && !soft && std::string("aeiou").find(s[i]) == std::string::npos) continue;
		if (vowels++) continue;
		back = dotless || s[i] == 'a' || s[i] == 'o' || s[i] == 'u';
		round = soft || s[i] == 'o' || s[i] == 'u';
		open = i + 1 == s.size();
	}
	const std::string wide = back ? "a" : "e", close = round ? back ? "u" : Small[5] : back ? Dotless : "i", last = s.size() > 1 ? s.substr(s.size() - 2) : "";
	const bool hard = !s.empty() && (std::string("fstkhp").find(s.back()) != std::string::npos || last == Small[0] || last == Small[4]);
	const bool owned = open && gap != std::string::npos && std::string("aeo").find(s.back()) == std::string::npos;      // "Su Deposu", "Kavret'in evi": the noun has an ending already, and the next one is joined to it by an n
	const std::string join = !open ? "" : owned ? "n" : "y";
	if (ending == "da") return name + (back ? " da" : " de");
	std::string end = ending, stem = name;
	if (ending == "in") end = (open ? "n" : "") + close + "n";
	else if (ending == "i") end = join + close;
	else if (ending == "e") end = join + wide;
	else if (ending == "de" || ending == "den") end = (owned ? "nd" : hard ? "t" : "d") + wide + (ending == "den" ? "n" : "");
	else if (ending == "le") end = (open ? "yl" : "l") + wide;
	if (word < name.size() && raised(name.substr(word)) == name.substr(word)) return name + "'" + end;
	if (!open && vowels > 1 && s.back() == 'k' && ending.size() < 3 && ending[0] != 'd' && ending[0] != 'l') stem = name.substr(0, name.size() - 1) + Small[1];      // a common noun: "mezarlik" becomes softer before a vowel
	return stem + end;
}
}
