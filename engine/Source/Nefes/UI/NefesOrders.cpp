#include "Core/Elements.h"
#include "Core/People.h"
#include "Game/NefesTown.h"
#include "UI/NefesPages.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

/** What waits for a word of the Keeper: a yes or a no, the alarm, a cold hearth. Words: data/orders.json. */
using namespace look;

static const nefes::Json& Orders() { return Town()->Defs.file("orders"); }
static constexpr float Broad = 350;                        // of what is written on a slip
/** Not in the calm game, and not where nobody is left to do it. */
static bool Heard() { const nefes::Town& W = Town()->Town; return W.winter && W.ending.day < 0; }

// ---------------------------------------------------------------- a yes or a no
/** What the buttons say and what silence means: by the rite, else by its kind. */
static const nefes::Json& WordsFor(const nefes::Request& R)
{
	const nefes::Json& All = Orders()["requests"];
	for (const nefes::Rite& Q : Town()->Town.rites) if (Q.id == R.id && All.has(Q.key)) return All[Q.key];
	return All[All.has(R.kind) ? R.kind : std::string("rite")];
}
static TSharedRef<SWidget> Asked(const nefes::Request& R)
{
	UNefesTown* T = Town();
	const nefes::Json& J = WordsFor(R);
	const nefes::Person* P = T->Town.person(R.person);
	const int32 Id = R.id;
	const bool bToday = FMath::FloorToDouble(R.until + 1e-6) <= FMath::FloorToDouble(T->Town.day);
	const TSharedRef<SHorizontalBox> Head = SNew(SHorizontalBox);
	if (P) Head->AddSlot().AutoWidth().Padding(0, 0, 12, 0)[Face(*P, 46)];
	Head->AddSlot().FillWidth(1).VAlign(VAlign_Center)[Lines(Say(R.title), P ? Broad - 58 : Broad, look::Title(24))];
	return SNew(SPlate).Frame(TEXT("fis")).Padding(FMargin(22, 14, 26, 16))[SNew(SBox).WidthOverride(Broad)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Head]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)[Lines(Say(R.text), Broad, Text(18))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)[Lines(With(Orders()["by"][size_t(bToday ? 0 : 1)], "h", Clock(float(FMath::Frac(R.until + 1e-6) * 24))) + TEXT(" ") + Say(J["silent"].str()), Broad, Slant(17), Soft)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)[SNew(SWrapBox).PreferredSize(Broad).InnerSlotPadding(FVector2D(10, 8))
			+ SWrapBox::Slot()[TextButton(Say(J["yes"].str()), FSimpleDelegate::CreateLambda([T, Id] { pages::Do(T->Town.answer(Id, true)); }), TEXT("bakir"), true, 18)]
			+ SWrapBox::Slot()[TextButton(Say(J["no"].str()), FSimpleDelegate::CreateLambda([T, Id] { pages::Do(T->Town.answer(Id, false)); }), TEXT("dugme"), true, 18)]]
	]];
}

// ---------------------------------------------------------------- the alarm
/** The loose fire nearest to the Common Hearth, and the building it is at. */
static bool Blaze(FVector2f& At, const nefes::Building*& By)
{
	const nefes::Town& W = Town()->Town;
	float Least = MAX_flt, Near = 6;
	for (int I : W.fields.burns)
	{
		const FVector2f P(I % nefes::MapSize + .5f, I / nefes::MapSize + .5f);
		if (const float D = FVector2f::Distance(P, FVector2f(W.land.hearthX + 2.5f, W.land.hearthY + 2.5f)); D < Least) Least = D, At = P;
	}
	By = nullptr;
	if (Least == MAX_flt) return false;
	for (const nefes::Building& B : W.buildings) { const nefes::Spot M = nefes::middle(W, B); if (const float D = FVector2f::Distance(At, FVector2f(M.x, M.y)); D < Near) Near = D, By = &B; }
	return true;
}
static bool Called() { const nefes::Town& W = Town()->Town; return W.ringing.what == nefes::Do::Quench && W.day < W.ringing.until; }
static TSharedRef<SWidget> Alarm()
{
	UNefesTown* T = Town();
	const nefes::Json& J = Orders()["bell"];
	FVector2f At(0, 0);
	const nefes::Building* By = nullptr;
	const bool bBurns = Blaze(At, By), bCalled = Called();
	if (!bBurns && !bCalled) return SNullWidget::NullWidget;
	const FString Head = !bBurns ? FString() : By ? With(J["near"], "b", Say(T->Town.def(*By).name)) : Say(J["far"].str());
	const FString Line = Say(J[!bBurns ? "over" : bCalled ? "ringing" : "text"].str());
	auto Look = [] { FVector2f P; const nefes::Building* B; if (Blaze(P, B)) pages::See(P.X, P.Y); };
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	if (bBurns) V->AddSlot().AutoHeight()[SNew(SPress).Grow(.02f).Sound(TEXT("sec")).Tip(TextTip(Head, Say(J["see"].str()))).OnPress_Lambda(Look)[Lines(Head, Broad, look::Title(24), Ember)]];
	V->AddSlot().AutoHeight().Padding(0, 6, 0, 0)[Lines(Line, Broad, Text(18))];
	V->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 12, 0, 0)[bCalled
		? TextButton(Say(J["enough"].str()), FSimpleDelegate::CreateLambda([T] { pages::Do(T->Town.ring(0, 0, nefes::Do::None)); }), TEXT("dugme"), true, 19)
		: TextButton(Say(J["ring"].str()), FSimpleDelegate::CreateLambda([T] { FVector2f P; const nefes::Building* B; if (Blaze(P, B) && pages::Do(T->Town.ring(P.X, P.Y, nefes::Do::Quench))) pages::See(P.X, P.Y); }), TEXT("bakir"), true, 21)];
	return SNew(SPlate).Frame(TEXT("fis")).Padding(FMargin(22, 14, 26, 16))[SNew(SBox).WidthOverride(Broad)[V]];
}
TSharedRef<SWidget> pages::Requests()
{
	auto Slip = [](const TSharedRef<SWidget>& W) { return SNew(SBox).HAlign(HAlign_Right).Padding(0, 5)[SNew(SAppear).From(FVector2f(60, 0))[W]]; };
	return SNew(SVerticalBox).Visibility(EVisibility::SelfHitTestInvisible)
		+ SVerticalBox::Slot().AutoHeight()[SNew(SLive).Every(.5f).Sign([]
		{
			FVector2f At; const nefes::Building* By = nullptr;
			const bool bBurns = Heard() && Blaze(At, By);
			return Mark(bBurns, By ? By->id : -1, Heard() && Called());
		}).Make([Slip]() -> TSharedRef<SWidget> { FVector2f At; const nefes::Building* By; return Heard() && (Called() || Blaze(At, By)) ? StaticCastSharedRef<SWidget>(Slip(Alarm())) : SNullWidget::NullWidget; })]
		+ SVerticalBox::Slot().AutoHeight()[SNew(SLive).Every(.25f).Sign([]
		{
			uint32 H = Mark(Heard(), int32(Town()->Town.day));
			for (const nefes::Request& R : Town()->Town.requests) H = Mark(H, R.id);
			return H;
		}).Make([Slip]() -> TSharedRef<SWidget>
		{
			const TSharedRef<SVerticalBox> Col = SNew(SVerticalBox).Visibility(EVisibility::SelfHitTestInvisible);
			if (Heard()) for (const nefes::Request& R : Town()->Town.requests) Col->AddSlot().AutoHeight()[Slip(Asked(R))];
			return Col;
		})];
}

// ---------------------------------------------------------------- a cold hearth
/** Whose coal: that of the Common Hearth, else of the nearest fire; -1: none is left anywhere. */
static int32 Coal(const nefes::Building& B)
{
	const nefes::Town& W = Town()->Town;
	int32 From = -1;
	float Least = MAX_flt;
	for (const nefes::FireAt& F : W.fires)
	{
		const nefes::Building* Q = W.building(F.building);
		if (!Q || Q->id == B.id || F.state == nefes::FireAt::Out) continue;
		if (W.def(*Q).id == "ocak") return Q->id;
		if (const float D = FVector2f::Distance(FVector2f(F.x, F.y), FVector2f(B.x, B.y)); D < Least) Least = D, From = Q->id;
	}
	return From;
}
/** Which line of data/orders.json; "" when it burns. By day the town lights every hearth it needs by itself, and the Common Hearth always (elementsHour): the Keeper is asked only at night. */
static const char* Cold(int32 Building, std::string& Why)
{
	const nefes::Town& W = Town()->Town;
	const nefes::Building* B = W.building(Building);
	const nefes::FireAt* F = B ? nefes::fireOf(W, Building) : nullptr;
	if (!Heard() || !B || !B->done || (F && F->state != nefes::FireAt::Out)) return "";
	if (Why = nefes::elementsMayLight(W, Building, Coal(*B)); !Why.empty()) return "cold";
	float Fuel = 0;
	for (size_t G = 0; G < W.store.size(); ++G) Fuel += W.store[G] * W.defs->goods[G].burns;
	if (Fuel < .5f) return "nothing";
	return (F && F->asked) || (W.hour() >= 5 && W.hour() < 20) || W.def(*B).id == "ocak" ? "coming" : "light";
}
TSharedRef<SWidget> pages::Hearth(int32 Building)
{
	return SNew(SLive).Every(.5f).Sign([Building] { std::string Why; const char* Is = Cold(Building, Why); const nefes::Building* B = Town()->Town.building(Building); return Mark(std::string(Is), Why, B && *Is ? Coal(*B) : -1); }).Make([Building]() -> TSharedRef<SWidget>
	{
		UNefesTown* T = Town();
		std::string Why;
		const std::string Is = Cold(Building, Why);
		if (Is.empty()) return SNullWidget::NullWidget;
		const nefes::Json& J = Orders()["hearth"];
		const bool bLight = Is == "light";
		const TSharedRef<SVerticalBox> V = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[Lines(Say(J[bLight ? "night" : Is].str()) + (Why.empty() ? FString() : TEXT(" ") + Tr(Say(Why))), 372, Text(18))];
		if (!bLight) return V;
		const nefes::Building* Q = T->Town.building(Coal(*T->Town.building(Building)));
		V->AddSlot().AutoHeight().Padding(0, 4, 0, 0)[Lines(Q ? With(J["coal"], "b", Say(T->Town.def(*Q).name)) : Say(J["struck"].str()), 372, Slant(17), Soft)];
		V->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 10, 0, 0)[TextButton(Say(J["light"].str()), FSimpleDelegate::CreateLambda([T, Building] { if (const nefes::Building* B = T->Town.building(Building)) pages::Do(T->Town.light(Building, Coal(*B))); }), TEXT("bakir"), true, 19)];
		return V;
	});
}
