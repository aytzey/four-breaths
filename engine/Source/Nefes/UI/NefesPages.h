#pragma once
#include "Core/Life.h"
#include "UI/NefesWidgets.h"

/** Every page has a function that builds it. UNefesTown::Page opens them by name; what stands after a colon goes to the page: "istekler:12", "defter:kaliplar", "zanaat:kum=3|erit2|fener". */
namespace pages
{
TSharedRef<SWidget> Bar();
TSharedRef<SWidget> Slips();                                // always there while playing
TSharedRef<SWidget> Cards();                              // the building or person that is picked
TSharedRef<SWidget> HereCard();                           // the tree, the heap or the piece of ground that is picked
TSharedRef<SWidget> Requests();                           // who waits for a yes or a no, and the alarm while something burns that shouldn't
TSharedRef<SWidget> Hearth(int32 Building);               // on its card: a hearth that is cold, and what can be done about it
TSharedRef<SWidget> Title();
/** A new game: who, then where. Leaves of the title, "baslik:kim" and "baslik:yer". */
TSharedRef<SWidget> Who();
TSharedRef<SWidget> Where();
void Begin(uint32 Seed, nefes::Folk People, int32 Landing, int32 Hard);     // in the slot that was chosen on the title
TSharedRef<SWidget> Ending();                             // nobody is left
void Again(bool bSame);                                   // after that, in the same slot: this valley once more, or the pages of a new game
TSharedRef<SWidget> Rest();                               // the pause menu
TSharedRef<SWidget> Settings(bool bClose = true);
TSharedRef<SWidget> Build(const FString& With);
TSharedRef<SWidget> Wishes(const FString& With);
TSharedRef<SWidget> Store();
TSharedRef<SWidget> Trade();
TSharedRef<SWidget> Letter(const FString& With);
TSharedRef<SWidget> Item(const FString& With);
TSharedRef<SWidget> Bench(const FString& With);
TSharedRef<SWidget> Book(const FString& With);
TSharedRef<SWidget> TheCount(const FString& With); // the Tally: how long things last; "ornek" with made-up numbers, "ornek/kisiler" everybody as a table

void Go(const FString& Page);
extern FString Open;                                      // the page that lies open, empty: none; the HUD sets it
extern FString Lead;                                      // where the advice at the lower edge leads: a page, "yapi:<kind>" for the card of a building, or nothing
/** Shows what a verb of the town answered; true when it was done. */
bool Do(const std::string& Why, const TCHAR* Sound = TEXT("bakir"));
void ForgetSlips();                                       // another valley
void Slip(const nefes::Notice& N, bool bStays = false);   // a short paper slip that goes by itself, or stays until it is clicked
FString Beds(bool bShort = false);                       // "2 families have no home. 7 beds are free, but too few in any one house."; short: only the first sentence; empty when there is nothing to say
void See(float X, float Y);                               // the camera glides there
/** Which item? A list to choose from, laid over the page; the answer is its id. */
TSharedRef<SWidget> ChooseItem(TFunction<bool(const nefes::Item&)> Fits, TFunction<void(int32)> Chosen, const FString& Empty);
/** Calling: what lies on the ground while the hand calls, and the ring of twelve with the board at the lower edge. */
TSharedRef<SWidget> Reach();
TSharedRef<SWidget> Calls();
void Ring(bool bOpen, bool bKey = false);                 // opens around the cursor; bKey: V is held, letting go over one takes it
void RingLet();
void RingPick(int32 Folk);                                // the next one of this folk that can be called now
bool Ringing();
bool Hold(int32 Calling);                                 // puts it into the hand; false, and says why, when it cannot be called now
/** Yards: what the brush says at the cursor. */
TSharedRef<SWidget> BrushLine();
FString Feeds(float Portions);                             // about so many meals, and how long they last for everybody
TSharedRef<SWidget> PlaceNames();                         // the names of all places over their ground, while the drawer lies open; a click on one opens its card
void TakeDown();                                          // what is chosen goes, a building or a place: it asks once. The button on the card and the Delete key
TSharedRef<SWidget> Portrait(const nefes::Person& P);    // a face that leads to its person, everywhere; whoever is in trouble wears it, every trouble in its own corner
FString Still(const nefes::Building& B, bool& bNone);      // what a building site waits for and how many build; bNone: of something it lacks the town has nothing at all
FString Does(const nefes::Person& P);                      // what somebody does at this moment, one sentence
TSharedRef<SWidget> Soon(int32 Place, int32 Hands, int32 Urgency);                  // three words to press: when there's time, today, before all else
TSharedRef<SWidget> Crew(int32 Place, int32 Shall, int32 Urgency, float Wide);      // one fewer, who works there, and a figure for everybody more there is room for: pressed, so many shall
int32 Room(int32 Place);                                  // how many heads a place shows: there is something to do for so many
const char* YardId(nefes::YardKind Kind);                 // in data/yards.json: field wood store drying burial gather fish
/** What the elder waits for at the hearth: the camera goes there and the lesson (or the tea) begins. */
void Come();
/** The bench forgets what lies on it: another valley. */
void ForgetBench();
/** "Why?": a strip of paper that unfolds beside what was clicked. Either the parts of a number, each with a stroke as long as it is large, or a chain of sentences, each the cause of the one before. */
struct FLink
{
	FString Text;
	float Much = 0;
	FVector2f At = FVector2f(-1, -1);                      // its place in the valley: lights up under the mouse, a click takes the camera there
	FString Page, Label;                                  // where the Keeper could have done something about it
	FString Would;                                        // of a cause: what would have helped
	bool bOurs = false;                                   // it was in the Keeper's hands
	TArray<FLink> Chain;                                  // of a part: what lies behind it
};
void Why(const FString& Head, const TArray<FLink>& Links, FVector2D Beside);      // Beside: of the screen, as the mouse gives it
void Why(const FString& Head, const std::vector<nefes::Part>& Parts, FVector2D At);      // of a number: Town::why
void Story(const FString& Head, int32 Cause, FVector2D At);      // of an event or a trouble
void WhyOf(const FString& Keys);                          // for looking at it: "died_cold", or "cough>smoky>wood_wet"; with "=9" behind it so many sentences at once
bool Asking();
void EndWhy();
TSharedRef<SWidget> Whys();
extern FVector2f Lit;                                     // the place of the valley the reading finger lies on, below 0: none
bool Choosing();                                         // the list beside a card is open
bool EndFeast();                                         // Escape in a small feast ends that, not the bench

/** The three save slots, "vadi1" to "vadi3". */
FString Slot();
bool Save();                                               // false, and says so, when it could not
bool AnySave();
/** Reads the settings and puts them to work. */
void ApplySettings();
float UserScale();
}
