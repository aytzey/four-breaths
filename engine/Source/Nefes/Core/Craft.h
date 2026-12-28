#pragma once
#include "Defs.h"

/** Working matter by hand (docs/TASARIM.md, "Zanaat"). Everything here is a pure function of what goes in: the interface may try and undo as often as it likes, only Town::finish spends goods. */
namespace nefes
{
/** What has happened to matter and stays with it. Bits of Substance::marks; ids in MarkIds. */
enum Mark : uint32_t
{
	Cracked = 1 << 0, Fired = 1 << 1, Glazed = 1 << 2, Smoked = 1 << 3, Frozen = 1 << 4, Sung = 1 << 5, Dyed = 1 << 6, Carved = 1 << 7, Woven = 1 << 8, Fermented = 1 << 9, Quenched = 1 << 10,
	Tempered = 1 << 11, Folded = 1 << 12, Dewed = 1 << 13, Distilled = 1 << 14, Burnt = 1 << 15, Mended = 1 << 16, Spun = 1 << 17, Sparked = 1 << 18, Blown = 1 << 19, Felted = 1 << 20,
	HandCalled = 1 << 21                                           // the breath was called for a step of it, with no tool in between (docs/CALLING.md)
};
extern const char* const MarkIds[22];

/** From one number to another, both included. */
struct Span { float lo = -1, hi = 100; bool has(float v) const { return v >= lo && v <= hi; } };

/** One line of techniques.json: what a technique does to a family in a certain state (docs/ZANAAT.md). */
struct Rule
{
	uint16_t families = 0, forms = 0, with = 0;                // bit sets; `with`: one of these families has to be there too
	uint32_t has = 0, hasNot = 0, mark = 0, clear = 0;         // marks
	Span heat, wet, dye, power;
	std::string no;                                            // it is refused, and this is why
	Props add{};                                               // for strength 1
	int to = -1;                                               // Form
	float wetTo = -1, tint = 0;
	uint32_t color = 0;
	std::string says;
};
struct Technique
{
	std::string id, name, note;
	Element element = Fire;                                    // the six union techniques: the first of the two
	Union opens = Union::None;                                 // the union technique needs two bonds, see Craft::knows
	std::string done;                                          // "Baked", for names and the history
	int bond = 0;                                              // see Craft::knows
	std::string more, less, miss, no;                          // near misses: "the kiln should be hotter", "... milder", and what "it still needs": "a turn in the kiln"; `no`: nothing to do here for this matter
	std::array<float, 3> heat{ -1, -1, -1 };                   // by strength; -1: does not heat
	float cools = 3, wet = 0;
	std::vector<Rule> rules;
};
struct Step { int technique = 0; int strength = 1; bool called = false; };   // strength 1 to 3; called: by calling, not with the tool

struct Substance
{
	std::vector<Amount> mix;                                   // what it was made of
	std::vector<Step> steps;
	Form form = Form::Parca;
	Props props{};
	Breath breath{};
	std::array<float, 12> family{};                            // shares, in the order of FamilyIds, together 1
	float heat = 0;                                            // 0 to 10; falls with every step that is not fire
	float wet = 0;                                             // 0 to 10
	uint32_t marks = 0;
	Form rest = Form::Parca;                                   // what it will be when it has cooled down, while it glows
	int compound = -1;                                         // the named thing it has become
	int touched = 0;                                           // steps since it got its name: every further touch takes a little of its harmony, see Craft::fits
	std::vector<int> traits;
	std::string name;                                          // "Hammered Copper", "Porcelain"
	std::string base;                                          // the name without what was done to it
	uint32_t color = 0xB0A090;
	bool empty() const { return mix.empty(); }
	/** The form it has when it lies in a slot: nobody has to wait until it has cooled down. */
	Form cold() const { return form == Form::Akkor ? rest : form == Form::Sivi && heat >= 6 ? Form::Govde : form; }
};
extern const char* const FamilyIds[12];                        // tas maden kil cam ahsap lif post bitki recine su tuz yiyecek

/** What a step would do, for the preview. `says`: one line of what happens. */
struct Outcome { bool possible = false; std::string why, says; Substance after; };

/** Every compound is a good as well (Good::compound): Town::keep puts it into the store and from there it goes back onto the bench, for the longer chains. */
struct Compound
{
	std::string id, name, note, hint;
	Folk folk = Folk::Ortak, other = Folk::Ortak;              // whose line it is; the best need two
	int bond = 0;                                              // the book shows its shadow and its hint from here on, see Craft::hinted; it may be found before
	int stage = 1;                                             // 2, 3: made of other compounds
	int good = -1;                                             // Defs::goods
	Substance sample;                                          // what the good is like on the bench

	struct Share { std::vector<int> goods; uint16_t families = 0; float min = 0, max = 1; };
	struct Move { int technique = 0, lo = 1, hi = 3; };
	std::vector<Share> of;
	std::vector<Move> moves;                                   // in this order, others may lie between; the last one is the last
	uint16_t forms = 0;
	uint32_t has = 0, hasNot = 0;
	std::array<Span, PropCount> props;
	Props gives{};
	uint32_t mark = 0;                                         // sticks to it, with what else it gives
	int to = -1, family = -1;
	uint32_t color = 0;
	int weight = 0;                                            // the more a rule asks for, the sooner it wins
};
struct Trait
{
	std::string id, name, note;                                // name: an adjective, "Singing"
	std::string group;                                         // only the first of a group sticks: "Feather-Light" is also "Lightweight"
	std::array<float, 4> love{};                               // how much each folk likes it, -1 to 1
	uint32_t has = 0, hasNot = 0;
	std::array<Span, PropCount> props;
	Breath breath{};                                           // at least
	Span steps, goods;
	int rank = 0;                                              // the higher, the sooner it is in the name of an item
	int place = 0;                                             // where it stands if there are two: 0 opinion, 1 weight and body, 2 warmth, sound, scent, 3 light, 4 color, 5 what was done to it
};

struct Slot
{
	std::string id, name;
	std::vector<Form> forms;                                   // accepted
	Props weight{};                                            // how much each quality matters; 0: not at all
	Props want{};                                              // the best value of it
	std::array<int8_t, PropCount> side{};                      // 1: at least this much, more is as good; -1: at most; 0: about this much
	uint16_t families = 0;                                     // accepted, as bits; 0: all
};
struct Blueprint
{
	std::string id, name, note, kind;                          // kind: ses isik giyim sofra oyun yol sifa alet sus
	std::vector<Slot> slots;
	int bond = 0;
	Folk folk = Folk::Ortak;
	// What it is good for in the town:
	std::string serves;                                        // the need it answers, as in NeedIds: sofra icecek sicaklik huzur ustalik
	std::vector<int> makers;                                   // buildings (def) that can make it again and again
	std::vector<int> helps;                                    // buildings (def) it makes faster as a tool
	bool eaten = false;                                        // gone after use: tea, soup, incense
	float light = 0, sound = 0, scent = 0;                     // 0 to 1: how much of the matter's shine, ring and smell gets out into the street
	std::string voice;                                         // which sound: can davul kaval tel cingirak kutu; empty: silent
	std::string monument;                                      // building id whose source it wakes; empty for all but four
};
struct Item
{
	int id = 0;                                                // set by Town
	int blueprint = -1;
	std::string name;
	std::vector<Substance> parts;
	float quality = 0;                                         // 0 to 100
	Props props{};
	Breath breath{};
	Union unity = Union::None;                                 // what its breaths make
	float light = 0, sound = 0, scent = 0;                     // 0 to 10, what it gives off where it stands
	std::array<float, 4> love{};                               // how much each folk likes it, about -1 to 2, by its traits, breaths and maker
	std::vector<int> traits;
	int building = -1;                                         // the one it stands in or serves as a tool, -1: on the shelf
	int person = -1;                                           // whom it was given to
	uint32_t color = 0xB0A090;
	float stock = 0;                                           // copies in the store, made by a workplace that has it as its pattern
};
const char* gradeOf(float quality);                            // "apprentice's work" and up to "masterpiece"

/** A named thing that was nearly made: "Nearly Porcelain: the kiln should be hotter." */
struct Near { int compound = -1; float close = 0; std::string advice, line; };   // close: 0 to 1; advice: the line without the name

struct Craft
{
	std::vector<Technique> techniques;
	std::vector<Compound> compounds;
	std::vector<Trait> traits;
	std::vector<Blueprint> blueprints;

	/** techniques.json compounds.json traits.json blueprints.json. Adds a good for every compound. */
	void read(Defs& defs);
	Substance begin(const Defs& defs, const std::vector<Amount>& mix) const;
	Outcome apply(const Substance& s, Step step) const;
	/** Whether the rule of a compound holds for what was just done. Of several the one that asks for the most wins. */
	bool is(int compound, const Substance& s) const;
	/** What it nearly became, the nearest first, three at most. */
	std::vector<Near> near(const Substance& s) const;
	/** Whether a technique is open with these bonds: its folk's bond is high enough; for a union technique both folks' (35). */
	bool knows(int technique, const std::array<float, 4>& bond) const;
	/** Whether the book already shows the shadow and the riddle of a compound: the bonds are there and so are all techniques it takes. */
	bool hinted(int compound, const std::array<float, 4>& bond) const;
	/** How well a substance fits a slot, 0 to 100; -1: wrong form or family. */
	float fits(const Substance& s, const Slot& slot) const;
	/** One line: what this slot misses most. Empty: nothing. */
	std::string wish(const Substance& s, const Slot& slot) const;
	Item assemble(int blueprint, const std::vector<Substance>& parts) const;
	int technique(std::string_view id) const;
	int compound(std::string_view id) const;
	int blueprint(std::string_view id) const;
	int trait(std::string_view id) const;

	Json write(const Substance& s, const Defs& d) const;       // by ids, for saves
	Substance readSubstance(const Json& j, const Defs& d) const;
	Json write(const Item& i, const Defs& d) const;
	Item readItem(const Json& j, const Defs& d) const;

	/** What the bench knows of a good beyond Defs, by good. */
	struct Matter { Props props{}; Breath breath{}; std::array<float, 12> family{}; Form form = Form::Parca; float wet = 0, dye = 0; uint32_t marks = 0, color = 0; int compound = -1; };
	std::vector<Matter> matter;
	std::vector<std::vector<int>> endsWith;                    // compounds by their last technique
};
}
