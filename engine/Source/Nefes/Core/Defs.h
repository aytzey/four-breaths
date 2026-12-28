#pragma once
#include "Json.h"
#include "Tongue.h"
#include <array>
#include <cstdint>
#include <string>
#include <vector>

/** What the data files say. Read once, never changed while playing. Ids are plain ascii words and never change; an index is only good for this run. */
namespace nefes
{
enum Element : uint8_t { Fire, Water, Earth, Air };
enum class Folk : uint8_t { Kor, Akar, Kaya, Esin, Ortak };
/** How much of fire, water, earth and air. */
using Breath = std::array<float, 4>;
/** What two breaths make where both are 2 or more (docs/TASARIM.md). Four: all of them. */
enum class Union : uint8_t { None, Buhar, Kortasi, Kivilcim, Bereket, Sis, Yanki, Four };
Union unionOf(const Breath& b);
extern const char* const FolkIds[5];       // "kor", "akar", "kaya", "esin", "ortak"
extern const char* const UnionIds[8];      // "", "buhar", "kortasi", "kivilcim", "bereket", "sis", "yanki", "dort"

/** sertlik, esneklik, agirlik, sicaklik, isilti, tini, koku, oz: 0 to 10 each. */
enum Prop : uint8_t { Hard, Supple, Heavy, Warm, Bright, Ring, Scent, Essence, PropCount };
using Props = std::array<float, PropCount>;
extern const char* const PropIds[PropCount];
/** parca, toz, hamur, sivi, lif, iplik, yaprak, govde, akkor */
enum class Form : uint8_t { Parca, Toz, Hamur, Sivi, Lif, Iplik, Yaprak, Govde, Akkor };
extern const char* const FormIds[9];

struct Amount { int good = -1; float n = 0; };

struct Good
{
	std::string id, name, note;
	Folk folk = Folk::Ortak;
	std::string family;          // tas maden kil cam ahsap lif post bitki recine su tuz yiyecek; empty: only a number in the store
	Form form = Form::Parca;
	Props props{};
	Breath breath{};
	float value = 1;             // for barter
	uint32_t color = 0xB0A090;   // rgb
	bool bench = true;           // may lie on the workbench
	int compound = -1;           // made by hand: Craft::compounds. Craft::read adds one good for each, after those of goods.json
	// The new game (docs/WINTER.md, "Units"): one load is what a grown person carries.
	float portions = 0;          // meals or draughts in a load; 0: neither eaten nor drunk
	float keeps = 0;             // days until it is bad; 0: for ever
	float burns = 0;             // what a load is worth in a fire, dry wood 1
	int phase = 0;               // above 0: not in the calm game
};

struct Recipe { std::string id, name; std::vector<Amount> in, out; float hours = 4; };

struct BuildingDef
{
	std::string id, name, note, mesh;  // mesh: art/mesh/<mesh>.glb, the id when left out
	Folk folk = Folk::Ortak;
	std::string kind;            // ev, is, hizmet, ambar, zanaat, liman, anit, sus, yol
	int w = 1, d = 1;            // tiles
	std::vector<Amount> cost;
	int homes = 0, jobs = 0;
	std::vector<Recipe> recipes;
	Breath gives{};              // spread around it, weaker with distance
	float reach = 6;             // tiles
	Union wants = Union::None;   // works at half strength without it
	std::string serves;          // the need it answers: sofra icecek sicaklik huzur ustalik
	float joy = 0;
	int bond = 0;                // opens at this bond with its folk
	bool shore = false;          // may stand in shallow water
	bool once = false;
	bool outside = false;        // its people work in the open, beside it
	// The new game (docs/WINTER.md, "Buildings of phase 1"):
	int phase = 0;               // from which phase it can be built (1 is played now, 2 waits until it does something); 0: only in the calm game
	bool hearth = false;         // has a fire
	int beds = 0;
	int room = 0;                // loads it stores
	std::vector<int> stores;     // of these goods; empty: of all
	int hands = 0;               // so many can work here
	float wear = .02f;           // a year's, in dry weather
	float burns = .5f;           // 0 stone to 1 timber
	float lee = 1;               // how much it keeps the wind off its neighbors
};

/** One way to move a breath (data/callings.json, docs/CALLING.md). */
struct CallingDef
{
	std::string id, name, note, how;   // how: one line on what the hand does
	Folk folk = Folk::Kor;
	std::string shape;           // "spot" follows the cursor while pressed, "line" is drawn, "carry" takes something up where it begins and sets it down where it ends
	float bond = 0;              // taught at this bond with its folk
	float rest = 60;             // seconds at 1x until it can be called again
	float reach = 2;             // tiles to each side of the stroke
	float length = 24;           // tiles, the longest stroke
	std::vector<Amount> cost;
};

struct Defs
{
	std::vector<Good> goods;
	std::vector<BuildingDef> buildings;
	std::vector<CallingDef> callings;
	/** Every data file as it is, by name without .json, for whoever reads more than is above (craft, story). */
	std::vector<std::pair<std::string, Json>> files;
	std::vector<std::string> problems;   // what was wrong in the files, one line each; the test wants none

	void add(const std::string& name, std::string_view source);  // one call for each file, then:
	void finish();
	const Json& file(std::string_view name) const;
	int good(std::string_view id) const;       // -1: none
	int building(std::string_view id) const;
	std::vector<Amount> amounts(const Json& j);  // {"kum": 3, "komur": 1}
	Folk folk(const std::string& id);
	Breath breath(const Json& j) const;          // [ates, su, toprak, hava]
};
}
