#pragma once
#include "Town.h"

/** Wishes, letters, visitors, festivals and the five chapters. The town calls these; they change it only through its own members and tell what happened with notices. What they remember themselves lives in Town::story, so that it is saved with everything else.
 *
 * Who does what: the town lets newcomers in and opens buildings, techniques and blueprints by bond. The story opens whatever a wish asks for (openBuildings, openBlueprints), brings and sends the visitor (Town::visitor, here and leaves), sets Town::festival, Town::source and Town::chapter. */
namespace nefes
{
/** A new valley: the first wishes, the first letter, what is open at the start. The last thing Town::start does. */
void storyStart(Town& t);
/** Called once for every full hour that goes by, with the hour just begun (0 to 23). 7: visitors and wishes; 9: small events; 20: the evening letter. */
void storyHour(Town& t, int hour);
/** After something happened. `what` and `id`: "built" building, "made" item, "shown" item (it was put into a building), "given" item, "wish" wish, "compound" its index, "bond" folk, "joined" person, "barter" 0,
 * "called" Called::id (the Keeper called; the last thing Town::call does), "taught" a calling (its elder has shown it to the end), "old" the folk of an old neighbor that was met, "scroll" the id of a jar that was reached. */
void storyEvent(Town& t, const char* what, int id);
/** "" when the wish is fulfilled with this (item -1: with goods or buildings), otherwise why not. Takes the goods or the item, gives bond and joy, thanks, takes the wish off the list, opens what follows. */
std::string storyFulfil(Town& t, int wish, int item);
/** Whether it could be fulfilled now, for a mark on the card. */
bool storyCan(const Town& t, const Wish& w);
/** Whether this item would do. */
bool storyFits(const Town& t, const Wish& w, const Item& i);
/** So much of a good do the open wishes ask for, or cost the buildings they still miss. People leave that much in the store, or a big town would eat every wish away. */
float storyAsks(const Town& t, int good);
/** One gentle line: what might be done next. The first half hour is taught this way, without ever holding the player up. Empty: nothing to say. */
std::string storyNow(const Town& t);
/** What a new town should do next: the first entry of "winter" in data/story.json that is due and not done. `open` is the page or the tool that does it, for pages::Go; empty key: nothing, all is well. */
struct Advice { std::string key, text, open; int n = 0, place = -1; std::string cost; };       // n: how many, as the text says; place: the yard or the building it speaks of; cost: a sentence on the wood of what is to be built, when that is much
Advice storyAdvice(const Town& t);
/** One line on what the story still waits for, so that no condition stays hidden: that of a folk's Source, or (-1) what comes next at all. Empty: nothing. */
std::string storyWaits(const Town& t, int folk = -1);
/** What an elder teaches just now. stage 0: nothing; 1: a letter came, the elder waits at the hearth; 2: the elder calls; 3: it is the Keeper's turn; 4: the Night, the kettle is on and the Keeper has not come yet; 5: the Keeper holds the ladle. */
struct Lesson { int calling = -1, stage = 0, person = -1; };
Lesson storyLesson(const Town& t);
/** The Keeper is at the hearth: now the elder begins (stage 1 to 2), or all four do (4 to 5). Nobody has to come, it only waits a while. */
void storyCome(Town& t);
/** The Keeper says the tea is ready: "" and the Night is whole, or a friendly "not yet". */
std::string storyReady(Town& t);
/** The Keeper knows this calling from now on. */
void storyTeach(Town& t, int calling);
/** Whether the notebook has the riddle of this compound: the bonds are close enough, or a note in a jar speaks of it. */
bool storyHinted(const Town& t, int compound);
/** Where somebody waits for just this calling: the middles of their houses. */
std::vector<Spot> storyCalls(const Town& t, int calling);
/** Far Whistle: whoever would come next comes now, or somebody who was here before. */
void storyWhistle(Town& t);
/** "six"; from thirteen on in digits. */
std::string inWords(size_t n);
/** A wish for the save, with ids in place of indices, and back. */
Json storyWrite(const Town& t, const Wish& w);
Wish storyRead(const Town& t, const Json& j);
}
