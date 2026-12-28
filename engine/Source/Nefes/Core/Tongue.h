#pragma once
#include <initializer_list>
#include <string>

/** The language the player reads. What is written in English, here and in data/<file>.json, is itself the key; data/tr/<file>.json says the same in Turkish, and what isn't in there stays English.
 *  <file> is the one whose texts are exchanged once, while it is read (Defs::add), so that everybody after that has them in the player's language; "code" is what the code itself says. A whole text that "code" does not know is looked for in the others: an older save still says it in English. tools/tr.py knows what is missing. */
namespace nefes
{
struct Json;
void learn(const std::string& file, const Json& table);     // {"English": "the same in the other language"}
void unlearn();                                             // English again
void translate(const std::string& file, Json& data);
bool turkish();

/** What the code says: whole texts are looked up where they are drawn (UI/NefesWidgets.cpp), so only a sentence put together from pieces needs this. Its places are {0}, {1} ...; what goes into them is looked up as well.
 *  In the Turkish text {0:in} gives a name its ending: in, e, i, de, den, le, or da (a word of its own: "Kavret de"), by the vowels and the last letter of the name ("Kavret'in", "Depo'ya", "Su Deposu'nda"). For persons, buildings and yards; goods stand without one ("Eksik: 5 odun"). */
std::string tr(const std::string& english);
std::string filled(const std::string& english, std::initializer_list<std::string> with);
inline std::string worded(const std::string& s) { return s; }
inline std::string worded(int n) { return std::to_string(n); }
template <class A, class... B> std::string tr(const std::string& english, const A& first, const B&... more) { return filled(english, { worded(first), worded(more)... }); }

/** The same for the places of the data files: every {ad} and {ad:in} of this text, when the mark is "ad". */
void setIn(std::string& text, const std::string& mark, const std::string& with);
std::string ended(const std::string& name, const std::string& ending);
std::string raised(std::string s);                          // the first letter as a capital, "iki" as "\xC4\xB0ki" in Turkish
std::string lowered(std::string s);                         // all letters small
}
