#include "Core/Cistern.h"
#include "Core/Customs.h"
#include "Core/Elements.h"
#include "Core/Goods.h"
#include "Core/Lives.h"
#include "Core/Story.h"
#include "Core/Yards.h"
#include "Algo/AnyOf.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/NefesMode.h"
#include "Game/NefesTown.h"
#include "UI/NefesPages.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SEditableText.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

/** The paper card of a building or a person at the left, and the page of a single item. */
using namespace look;

constexpr float Wide = 372;                                // of what is written on a card
static double Sure = 0;                                    // when "Take down" or "Remove" was pressed the first time; 0: it was not
static int32 Asks = 0;                                     // what the card lets one choose: 0 nothing, 1 pattern, 2 tool, 3 shown item, 4 gift

static TSharedRef<SWidget> Head(TSharedRef<SWidget> Picture, const FString& Name, const FString& Under)
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Picture]
		+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(14, 0, 30, 0)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Lines(Name, Wide - 140, look::Title(29))] + SVerticalBox::Slot().AutoHeight()[Lines(Under, Wide - 130, Text(17), Soft)]];
}
TSharedRef<SWidget> CardHead(TSharedRef<SWidget> Picture, const FString& Name, const FString& Under) { return Head(Picture, Name, Under); }
static FString Said(const nefes::Json& J, int32 N) { return Say(J.str()).Replace(TEXT("{n}"), *FString::FromInt(N)); }
static TSharedRef<SWidget> Label(const FString& S) { return SNew(SBox).Padding(FMargin(0, 14, 0, 5))[Words(S, Bold(17), Soft)]; }
static TSharedRef<SWidget> PersonButton(int32 Id, float Size)
{
	UNefesTown* T = Town();
	const nefes::Person* P = T->Town.person(Id);
	if (!P) return SNullWidget::NullWidget;
	return SNew(SPress).Grow(.1f).Sound(TEXT("sec")).Tip(TextTip(Say(P->name), Say(P->nature))).OnPress_Lambda([T, Id] { T->PickedPerson = Id; T->PickedBuilding = -1; if (const nefes::Person* Q = T->Town.person(Id)) pages::See(Q->x, Q->y); })[Face(*P, Size)];
}
/** A hollow for an item: empty, or with what lies in it. */
static TSharedRef<SWidget> Hollow(const FString& Name, const FString& Why, int32 Item, FSimpleDelegate Press, FSimpleDelegate Right)
{
	const nefes::Item* I = Town()->Town.item(Item);
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			SNew(SBox).WidthOverride(86).HeightOverride(86)
			[
				SNew(SPress).Frame(TEXT("yuva")).Grow(.06f).OnPress(Press).OnRight(Right).Tip(I ? FMake([Item]() -> TSharedRef<SWidget> { return ItemTip(Item); }) : TextTip(Name, Why))
				[SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[I ? ItemIcon(*I, 66) : StaticCastSharedRef<SWidget>(Words(TEXT("+"), look::Title(34), Soft))]]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(Name, Text(16), Soft)];
}

/** The blueprints a workplace can make again, or whose tools quicken it. */
static bool Suits(const nefes::Blueprint& B, int32 Def, bool bTool) { const std::vector<int>& In = bTool ? B.helps : B.makers; return std::find(In.begin(), In.end(), Def) != In.end(); }
static FString Suiting(int32 Def, bool bTool)
{
	FString All;
	for (const nefes::Blueprint& B : Town()->Craft.blueprints) if (Suits(B, Def, bTool)) All += (All.IsEmpty() ? TEXT("") : TEXT(", ")) + Say(B.name);
	return All;
}
/** A picture with its name below: many goods of the winter have no picture yet, and a letter says nothing. */
static TSharedRef<SWidget> Under(TSharedRef<SWidget> W, const FString& Name, bool bChosen = false)
{
	const TSharedRef<STextBlock> S = Lines(Name, 86, Bold(15), bChosen ? Ink : Rgb(0x6B5444));
	S->SetJustification(ETextJustify::Center);
	return SNew(SBox).WidthOverride(88)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[W] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[S]];
}
/** Whom Core/Work.cpp could send to a new place without taking them from another. */
static int32 Free()
{
	int32 N = 0;
	for (const nefes::Person& P : Town()->Town.people) N += P.job < 0 && P.stage != nefes::Stage::New && P.stage != nefes::Stage::Child && P.body.strength >= .3f;
	return N;
}
/** Words to press, one of them underlined: the one that holds. */
static TSharedRef<SWidget> OneOf(const TArray<FString>& Of, int32 Holds, TFunction<void(int32)> Then)
{
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 I = 0; I < Of.Num(); ++I)
		Row->AddSlot().AutoWidth()[SNew(SPress).Padding(FMargin(I ? 9 : 0, 4, 9, 4)).Sound(TEXT("sec")).OnPress_Lambda([Then, I] { Then(I); })
		[
			SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Words(Of[I], Bold(17), I == Holds ? Ink : Rgb(0x6B5444, .62f))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 1, 0, 0)[SNew(SBox).HeightOverride(2.5f)[SNew(SImage).Image(Soft_(6)).ColorAndOpacity(I == Holds ? Copper : FLinearColor::Transparent)]]
		]];
	return Row;
}
TSharedRef<SWidget> pages::Soon(int32 Place, int32 Asked, int32 Urgency)
{
	UNefesTown* T = Town();
	TArray<FString> When;
	for (const nefes::Json& J : T->Defs.file("count")["hands"]["when"].list) When.Add(Say(J.str()));
	return OneOf(When, Urgency, [T, Place, Asked](int32 I) { pages::Do(T->Town.ask(Place, Asked, I)); });
}
/** How many shall work at a place, and how soon: a head for each there is room for. Nothing is worked where nobody was asked.
 *  On a card nothing that comes and goes by itself stands above something to press: the click would hit what slid under the mouse. */
static void Hands(SVerticalBox& V, int32 Place, int32 Asked, int32 Urgency)
{
	UNefesTown* T = Town();
	const nefes::Json& J = T->Defs.file("count")["hands"];
	const int32 Rest = Free();
	V.AddSlot().AutoHeight().Padding(0, 14, 0, 5)
	[
		SNew(SHorizontalBox) + SHorizontalBox::Slot().FillWidth(1)[Words(Say(J[Asked ? "name" : "ask"].str()), Bold(17), Soft)]
		+ SHorizontalBox::Slot().AutoWidth()[Words(Said(J["free"].list[size_t(FMath::Min(Rest, 2))], Rest), Slant(17), Soft)]
	];
	V.AddSlot().AutoHeight()[pages::Crew(Place, Asked, Urgency, Wide)];
	const TSharedRef<SWidget> When = pages::Soon(Place, Asked, Urgency);
	When->SetVisibility(Asked ? EVisibility::SelfHitTestInvisible : EVisibility::Hidden);      // hidden it keeps its room
	const TSharedRef<SOverlay> Foot = SNew(SOverlay) + SOverlay::Slot()[When];
	if (!Asked) Foot->AddSlot().VAlign(VAlign_Center)[Lines(Say(J["none"].str()), Wide, Bold(20), Mix(Ember, Ink, .25f))];
	V.AddSlot().AutoHeight().Padding(0, 6, 0, 0)[Foot];
}
void pages::TakeDown()
{
	UNefesTown* T = Town();
	const int32 Id = T->PickedBuilding;
	const nefes::Building* B = T->Town.building(Id);
	const nefes::Yard* Y = T->Town.yard(Id);
	ANefesController* C = Cast<ANefesController>(T->GetWorld()->GetFirstPlayerController());
	if ((!B && !Y) || !C) return;
	// What can't go says so at once. Everything else is asked for, because work or a harvest goes with it; a double click is no answer.
	const bool bStays = B ? T->Town.def(*B).id == "ocak" : Algo::AnyOf(Y->tiles, [T](int I) { return T->Town.sown[size_t(I)].name >= 0; });
	const double Now = FPlatformTime::Seconds();
	if (!bStays && Sure <= 0) { Sure = Now; return; }
	if (!bStays && Now - Sure <= .5) return;
	Sure = 0;
	if (pages::Do(C->Away(Id), TEXT("al"))) T->PickedBuilding = -1;
}
/** What is lost with a drawn place; empty: nothing. */
static FString Lost(const nefes::Yard& Y)
{
	const nefes::Town& T = Town()->Town;
	const nefes::Json& J = Town()->Defs.file("yards")["remove"];
	const int32 Crops = Y.kind == nefes::YardKind::Field ? int32(std::count_if(Y.tiles.begin(), Y.tiles.end(), [&T](int I) { return T.sown[size_t(I)].crop >= 0; })) : 0, Heaps = int32(std::count_if(T.piles.begin(), T.piles.end(), [&Y](const nefes::Pile& P) { return P.yard == Y.id; }));
	return Crops ? Said(J[Crops == 1 ? "crop1" : "crop"], Crops) : Heaps ? Said(J[Heaps == 1 ? "heap1" : "heap"], Heaps) : FString();
}
int32 pages::Room(int32 Place)
{
	const UNefesTown* T = Town();
	if (const nefes::Building* B = T->Town.building(Place)) return T->Town.def(*B).hands;
	const nefes::Yard* Y = T->Town.yard(Place);
	if (!Y || Y->kind == nefes::YardKind::Store || Y->kind == nefes::YardKind::Drying || Y->kind == nefes::YardKind::Burial) return 0;      // nobody works there
	const nefes::Advice A = nefes::storyAdvice(T->Town);      // as many as the advice asks for have to find room
	return FMath::Max(FMath::Clamp(FMath::Max(int32(Y->tiles.size() + 14) / 15 + 1, Y->hands), 3, 12), A.place == Place ? A.n : 0);
}
/** What a place has to say: first who left it to look for food, or its empty benches stay a riddle. */
static FString Speaks(int32 Place, const std::string& Says)
{
	const std::string Gone = Town()->Town.winter ? nefes::goneForFood(Town()->Town, Place) : std::string();
	return Say(Gone) + (Gone.empty() || Says.empty() ? TEXT("") : TEXT(" ")) + Tr(Say(Says));
}
static TSharedRef<SWidget> Slip(const FString& S, float Size = 18) { return SNew(SOverlay) + SOverlay::Slot()[SNew(SImage).Image(Soft_(12)).ColorAndOpacity(Rgb(0xC99A5A, .22f))] + SOverlay::Slot().Padding(14, 8)[Lines(S, Wide - 28, Text(Size))]; }
static TSharedRef<SWidget> YardCard(const nefes::Yard& Y)
{
	UNefesTown* T = Town();
	const nefes::Json& K = T->Defs.file("yards")["kinds"][pages::YardId(Y.kind)];
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	const int32 Id = Y.id;
	const FString Title_ = Big(Say(Y.name));               // within a sentence it is small
	V->AddSlot().AutoHeight()[Head(Icon(Say(K["icon"].str()), 92), Title_, Say(K["name"].str()))];
	if (Y.kind == nefes::YardKind::Field)
	{
		if (const nefes::Growth G = nefes::growthOf(T->Town, Y.tiles, Y.crop); G.sown || Y.crop >= 0)
		{
			const nefes::Json& J = T->Defs.file("yards")["stand"];
			const int32 Days = FMath::CeilToInt32(G.days);
			const FString How = !G.sown ? Say(J["bare"].str()) : G.ripe ? Said(J[G.ripe == 1 ? "ripe1" : "ripe"], G.ripe) : Said(J[Days <= 1 ? "in1" : "in"], Days).Replace(TEXT("{p}"), *FString::FromInt(FMath::FloorToInt32(G.grown * 100)));
			V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14, 0, 6)[SNew(SOverlay) + SOverlay::Slot()[SNew(SGauge).Size(96).Thick(9).Value(G.grown)] + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Y.crop >= 0 ? GoodIcon(T->Town.crops[size_t(Y.crop)].good, 48) : SNullWidget::NullWidget]];
			V->AddSlot().AutoHeight().HAlign(HAlign_Center)[Words(How, Bold(19), Ink)];
			V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 2, 0, 0)[Words(pages::Feeds(G.sown ? G.brings : G.could), Slant(18), Soft)];
		}
		V->AddSlot().AutoHeight()[Label(Say(T->Defs.file("yards")["crop"].str()))];
		const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Wide).InnerSlotPadding(FVector2D(8, 8));
		for (size_t I = 0; I < T->Town.crops.size(); ++I)
		{
			const nefes::Crop& C = T->Town.crops[I];
			Row->AddSlot()[Under(SNew(SBox).WidthOverride(78).HeightOverride(78)[SNew(SPress).Frame(TEXT("yuva")).Grow(.07f).Sound(TEXT("sec")).Tip(TextTip(Say(C.name), Say(C.note))).OnPress_Lambda([T, Id, I] { pages::Do(T->Town.setCrop(Id, int(I))); })
			[
				SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[GoodIcon(C.good, 54)]
				+ SOverlay::Slot()[SNew(SGauge).Size(78).Thick(6).Color(Copper).Track(FLinearColor::Transparent).Value(Y.crop == int(I) ? 1.f : 0.f)]
			]], Say(C.name), Y.crop == int(I))];
		}
		V->AddSlot().AutoHeight()[Row];
	}
	if (const std::vector<nefes::Find> All = nefes::findsOf(T->Town, Y); !All.empty())
	{
		// What is left of what this season had; on a patch they can be told what to look for first.
		const nefes::Json& J = T->Defs.file("yards")["finds"];
		const bool bDig = Y.kind == nefes::YardKind::Dig, bAsk = bDig || Y.kind == nefes::YardKind::Gather;
		V->AddSlot().AutoHeight()[Label(Say(J[bDig ? "dig" : bAsk ? "first" : "here"].str()))];
		const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Wide).InnerSlotPadding(FVector2D(8, 8));
		for (const nefes::Find& F : All)
		{
			const bool bFirst = Y.first == F.good, bGone = F.left < .05f;
			const FString Name = Say(T->Defs.goods[size_t(F.good)].name);
			const TSharedRef<SWidget> Picture = SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).RenderOpacity(bGone && !bDig ? .35f : 1.f)[GoodIcon(F.good, 54)]]
				+ SOverlay::Slot()[SNew(SGauge).Size(78).Thick(6).Color(Copper).Track(FLinearColor::Transparent).Value(bFirst ? 1.f : 0.f)];
			Row->AddSlot()[Under(SNew(SBox).WidthOverride(78).HeightOverride(78)
			[
				bAsk ? StaticCastSharedRef<SWidget>(SNew(SPress).Frame(TEXT("yuva")).Grow(.07f).Sound(TEXT("sec")).Tip(TextTip(Name, Say(J[bFirst ? "yes" : "no"].str()))).OnPress_Lambda([T, Id, Good = bFirst ? -1 : F.good] { pages::Do(T->Town.setFirst(Id, Good)); })[Picture]) : Picture
			], Name + TEXT("\n") + (bDig ? Said(J["ready"], FMath::RoundToInt32(T->Town.store[size_t(F.good)])).Replace(TEXT("{m}"), *FString::FromInt(FMath::RoundToInt32(nefes::digKeeps(T->Town, Y, F.good)))) : bGone ? Say(J["gone"].str()) : Said(J[F.left < 1.5f ? "left1" : "left"], FMath::RoundToInt32(F.left))), bFirst)];
		}
		V->AddSlot().AutoHeight()[Row];
		if (bDig)
		{
			// What comes quickly, and how much of each shall lie ready before the hands rest. That it goes slowly now, the pit says itself.
			FString Quick;
			for (const nefes::Find& F : All) if (F.left >= .5f) Quick += (Quick.IsEmpty() ? TEXT("") : TEXT(", ")) + Say(nefes::lowered(nefes::tr(T->Defs.goods[size_t(F.good)].name))) + TEXT(" ") + FString::FromInt(FMath::RoundToInt32(F.left));
			if (!Quick.IsEmpty()) V->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[Lines(Say(J["quick"].str()).Replace(TEXT("{all}"), *Quick), Wide, Slant(17), Soft)];
			static const int32 Keeps[] = { -1, 20, 40, 60, 100, 200 };
			TArray<FString> Of;
			for (const int32 N : Keeps) Of.Add(N < 0 ? Say(J["room"].str()) : FString::FromInt(N));
			int32 Holds = INDEX_NONE; for (int32 I = 0; I < int32(UE_ARRAY_COUNT(Keeps)); ++I) if (Keeps[I] == Y.keep) Holds = I;
			V->AddSlot().AutoHeight()[Label(Say(J["keep"].str()))];
			V->AddSlot().AutoHeight()[OneOf(Of, Holds, [T, Id](int32 I) { pages::Do(T->Town.setKeep(Id, Keeps[I])); })];
		}
	}
	if (Y.kind == nefes::YardKind::Store)
	{
		// What there is in the town, and what was sent away from here; anything new is taken. Logs lie outside unless they are asked for (Goods.cpp).
		const nefes::Json& J = T->Defs.file("yards")["takes"];
		std::vector<uint8_t> Usual(T->Defs.goods.size(), 1);
		if (const int Logs = T->Defs.good("tomruk"); Logs >= 0) Usual[size_t(Logs)] = 0;
		const std::vector<uint8_t> Takes = Y.takes.empty() ? Usual : Y.takes;
		V->AddSlot().AutoHeight()[Label(Say(J["name"].str()))];
		V->AddSlot().AutoHeight().Padding(0, -4, 0, 7)[Lines(Say(J["how"].str()), Wide, Slant(17), Soft)];
		// shortcut: one icon for each good in the town, fine for the thirty of the first years; shelves by kind when there are more
		const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Wide).InnerSlotPadding(FVector2D(6, 6));
		for (size_t G = 0; G < Takes.size(); ++G)
		{
			if (T->Town.store[G] < .01f && Takes[G] == Usual[G]) continue;
			Row->AddSlot()[SNew(SPress).Grow(.1f).Sound(TEXT("sec")).Tip(TextTip(Say(T->Defs.goods[G].name), Say(J[Takes[G] ? "yes" : "no"].str()))).OnPress_Lambda([T, Id, G, Takes, Usual] { std::vector<uint8_t> Next = Takes; Next[G] ^= 1; pages::Do(T->Town.setTakes(Id, Next == Usual ? std::vector<uint8_t>() : Next)); })
			[
				Under(SNew(SOverlay)
				+ SOverlay::Slot()[SNew(SBox).RenderOpacity(Takes[G] ? 1.f : .3f)[GoodIcon(int32(G), 46)]]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Words(Takes[G] ? FString() : FString(TEXT("×")), Bold(34), Ember)], Say(T->Defs.goods[G].name), Takes[G] != 0)
			]];
		}
		V->AddSlot().AutoHeight()[Row];
	}
	if (const nefes::Stand S = nefes::standOf(T->Town, Y); S.trees > 0)
	{
		const int32 Loads = FMath::RoundToInt32(S.loads);
		V->AddSlot().AutoHeight().Padding(0, 6, 0, 0)[Lines(Said(K[S.trees == 1 ? "one" : "many"], S.trees) + TEXT(", ") + Said(T->Defs.file("yards")["finds"][Loads == 1 ? "left1" : "left"], Loads), Wide, Text(19))];
	}
	if (pages::Room(Id)) Hands(*V, Id, Y.hands, Y.urgency);
	const TSharedRef<SHorizontalBox> Ways = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 14, 0)[TextButton(Say(T->Defs.file("yards")["draw"].str()), FSimpleDelegate::CreateLambda([K = FString(UTF8_TO_TCHAR(pages::YardId(Y.kind)))] { pages::Go(TEXT("insa:yard=") + K); }), TEXT("dugme"), true, 19)];
	if (Y.kind == nefes::YardKind::Wood) Ways->AddSlot().AutoWidth()[TextButton(Say(T->Defs.file("yards")[Y.spare ? "cut" : "spare"].str()), FSimpleDelegate::CreateLambda([T, Id, Spare = !Y.spare] { pages::Do(T->Town.setSpare(Id, Spare)); }), TEXT("dugme"), true, 19)];
	const nefes::Json& R = T->Defs.file("yards")["remove"];
	const TSharedRef<SWidget> Off = TextButton(Say(R[Sure > 0 ? "sure" : "name"].str()), FSimpleDelegate::CreateStatic(&pages::TakeDown), TEXT("dugme"), true, 19, TEXT("tik"), TextTip(FString(), Say(R["key"].str())));
	// Asking it is wider. On the card of a wood there are three, so it has a line of its own from the beginning: nothing may jump.
	if (Y.kind != nefes::YardKind::Wood) Ways->AddSlot().AutoWidth()[Off];
	V->AddSlot().AutoHeight().Padding(0, 18, 0, 0)[Ways];
	if (Y.kind == nefes::YardKind::Wood) V->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 10, 0, 0)[Off];
	if (const FString S = Sure > 0 ? Lost(Y) : FString(); !S.IsEmpty()) V->AddSlot().AutoHeight().Padding(0, 10, 0, 0)[Lines(S, Wide, Slant(18), Mix(Ember, Ink, .25f))];
	if (const FString S = Speaks(Id, Y.says); !S.IsEmpty()) V->AddSlot().AutoHeight().Padding(0, 16, 0, 0)
		[SNew(SPress).Sound(nullptr).OnPress_Lambda([T, Id] { if (const nefes::Yard* Q = T->Town.yard(Id); Q && Q->why >= 0) pages::Story(Say(Q->name), Q->why, FSlateApplication::Get().GetCursorPos()); })[Slip(S)]];
	return V;
}
/** What the card of a field says of its corn: when this changes, it is written anew. */
static uint32 Grows(const nefes::Yard& Y)
{
	if (Y.kind != nefes::YardKind::Field) return 0;
	const nefes::Growth G = nefes::growthOf(Town()->Town, Y.tiles, Y.crop);
	return Mark(G.sown, G.ripe, FMath::FloorToInt32(G.grown * 100), FMath::CeilToInt32(G.days), FMath::RoundToInt32((G.sown ? G.brings : G.could) / 10));
}
/** Loads of wood by the fire of a building, and on it. Coal counts twice, as for the fire itself (Core/Elements.cpp: elementsWant). */
static float WoodBy(const nefes::Building& B)
{
	const nefes::Town& T = Town()->Town;
	const int Coal = T.defs->good("komur");
	const nefes::FireAt* F = nefes::fireOf(T, B.id);
	return nefes::lies(T, B.id, T.defs->good("odun")) + (Coal >= 0 ? 2 * nefes::lies(T, B.id, Coal) : 0) + (F ? F->fuel : 0);
}
static int32 Nights(const nefes::Building& B)
{
	const nefes::Town& T = Town()->Town;
	return FMath::FloorToInt32(WoodBy(B) / FMath::Max(.1f, nefes::eatsADay(T, B, T.weather().cold, nefes::keptAtNight(T, B, T.customs))));
}
/** Somebody is bringing fuel to this fire, or sees to it. */
static bool Tends(const nefes::Person& P, int32 Place)
{
	const nefes::Defs& D = Town()->Defs;
	using E = nefes::Do;
	return P.task.place == Place && (P.task.what == E::Feed || P.task.what == E::Light || P.task.what == E::Watch || (P.task.what == E::Carry && P.task.good >= 0 && (P.task.good == D.good("odun") || P.task.good == D.good("komur"))));
}
/** How a fire burns and for how long there is wood by it. At the Common Hearth also by how many fires the town sleeps, and who brings the wood: that comes and goes, so it stands below what can be pressed. */
static void Fire(SVerticalBox& V, const nefes::Building& B, bool bHeart)
{
	UNefesTown* T = Town();
	const nefes::Json& J = T->Defs.file("count")["fire"];
	const nefes::FireAt* F = nefes::fireOf(std::as_const(T->Town), B.id);
	const int32 How = F ? int32(F->state) : 0, Loads = FMath::RoundToInt32(WoodBy(B)), Id = B.id;
	const bool bIdle = !How && F && F->want == nefes::FireAt::Out;
	V.AddSlot().AutoHeight().Padding(0, 14, 0, 0)[SNew(SPress).Sound(TEXT("sec")).OnPress_Lambda([T, Id] { if (const nefes::Building* Q = T->Town.building(Id)) pages::Why(Say(T->Town.def(*Q).name), T->Town.why("fire", Id), FSlateApplication::Get().GetCursorPos()); })
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).RenderOpacity(How ? 1.f : .4f)[Icon(TEXT("ihtiyac_sicaklik"), 34, How > 1 ? Rgb(0xE4572E) : Soft)]]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)[Lines(Say(bIdle ? J["idle"].str() : J["states"].list[size_t(How)].str()), Wide - 46, Bold(20), How || bIdle ? Ink : Rgb(0x9A2E26))]
	]];
	// Little wood beside a fire is no danger while the town has more: it is said, and red only where the bar is red, too.
	const int32 N = Nights(B), All = FMath::FloorToInt32(T->Town.reckoning.fuelNights);
	FString Wood = Loads < 1 ? Say(J["none"].str()) : Said(J[Loads == 1 ? "wood1" : "wood"], Loads) + TEXT(" ") + Said(J["lasts"].list[size_t(FMath::Min(N, 2))], N);
	if (N < 2 && All > N) Wood += TEXT(" ") + Said(J["town"].list[All > 1], All);
	V.AddSlot().AutoHeight().Padding(0, 4, 0, 0)[Lines(Wood, Wide, Text(18), N < 1 && All < 1 && !bIdle ? Rgb(0x9A2E26) : Ink)];
	if (!bHeart) return;
	const nefes::Json& K = T->Defs.file("count")["hearths"];
	TArray<FString> Of;
	for (const nefes::Json& Step : K["steps"].list) Of.Add(Say(Step["name"].str()));
	V.AddSlot().AutoHeight()[Label(Say(K["name"].str()))];
	V.AddSlot().AutoHeight()[OneOf(Of, T->Town.customs.hearths, [T](int32 I) { nefes::Customs Next = T->Town.customs; Next.hearths = I; pages::Do(T->Town.decide(Next)); })];
	V.AddSlot().AutoHeight().Padding(0, 4, 0, 0)[Lines(Say(K["steps"].list[size_t(T->Town.customs.hearths)]["text"].str()), Wide, Slant(17), Soft)];
	const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Wide).InnerSlotPadding(FVector2D(5, 5));
	int32 Who = 0;
	for (const nefes::Person& P : T->Town.people) if (Tends(P, Id)) Row->AddSlot()[pages::Portrait(P)], ++Who;
	V.AddSlot().AutoHeight()[Label(Say(J["by"].str()))];
	V.AddSlot().AutoHeight()[Who ? StaticCastSharedRef<SWidget>(Row) : Lines(Say(J["nobody"].str()), Wide, Slant(17), Soft)];
}
/** What of it stands on the card, for its sign. */
static uint32 Burns(const nefes::Building& B)
{
	const nefes::Town& T = Town()->Town;
	const nefes::FireAt* F = nefes::fireOf(T, B.id);
	uint32 H = Mark(F ? int32(F->state) : 0, F && F->want == nefes::FireAt::Out, FMath::RoundToInt32(WoodBy(B)), Nights(B), T.customs.hearths, FMath::FloorToInt32(T.reckoning.fuelNights));
	for (const nefes::Person& P : T.people) if (Tends(P, B.id)) H = Mark(H, P.id);
	return H;
}
/** How far a house is: 0 laid out, 1 begun, 2 nearly there, 3 it stands. */
static int32 Stage(const nefes::Building& B) { return B.built >= 1 ? 3 : B.built >= .75f ? 2 : B.built >= .02f; }
static TSharedRef<SWidget> BuildingCard(int32 Id)
{
	UNefesTown* T = Town();
	const nefes::Building* B = T->Town.building(Id);
	if (!B) return SNullWidget::NullWidget;
	const nefes::BuildingDef& D = T->Town.def(*B);
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()[Head(BuildingIcon(D, 104), Say(D.name), D.folk == nefes::Folk::Ortak ? FString(TEXT("belongs to everyone")) : FString(FolkName(D.folk)))];
	if (B->built < 1)
	{
		V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 18)[SNew(SOverlay) + SOverlay::Slot()[SNew(SGauge).Size(96).Thick(9).Value_Lambda([T, Id] { const nefes::Building* Q = T->Town.building(Id); return Q ? Q->built : 1.f; })] + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Icon(TEXT("si_insa"), 48)]];
		bool bNone;
		if (T->Town.winter) V->AddSlot().AutoHeight()[SNew(SBox).MinDesiredHeight(44)[Lines(pages::Still(*B, bNone), Wide, Bold(18))]];
		if (!Whence(*V, D.cost, Wide) && !T->Town.winter) V->AddSlot().AutoHeight().HAlign(HAlign_Center)[Words(Stage(*B) == 0 ? TEXT("Laid out. Nothing stands yet.") : Stage(*B) == 1 ? TEXT("Being built.") : TEXT("Being built. Almost there."), Slant(19), Soft)];
		if (T->Town.winter) V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14, 0, 0)[pages::Soon(Id, B->hands, B->urgency)];
	}
	else
	{
		if (!D.note.empty()) V->AddSlot().AutoHeight().Padding(0, 10, 0, 0)[Lines(Say(D.note), Wide, Slant(18), Soft)];
		if (B->unity != nefes::Union::None) V->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(0, 10, 0, 0)[SNew(SPress).Sound(nullptr).Tip(TextTip(UnionName(B->unity), UnionWhy(B->unity)))[Chip(Tr(TEXT("{0} here"), UnionName(B->unity)), Union(B->unity), 17)]];
		if (const std::vector<std::string> Water = nefes::cisternSays(T->Town, *B); !Water.empty())
		{
			V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14, 0, 4)[SNew(SOverlay) + SOverlay::Slot()[SNew(SGauge).Size(96).Thick(9).Color(Rgb(0x4AA3D8)).Value_Lambda([T, Id] { const nefes::Building* Q = T->Town.building(Id); return Q ? nefes::cisternLevel(T->Town, *Q) : 0.f; })] + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[GoodIcon(T->Defs.good("su"), 48)]];
			for (const std::string& S : Water) V->AddSlot().AutoHeight().Padding(0, 6, 0, 0)[Lines(Say(S), Wide, Text(19), Ink)];
		}
		const bool bHeart = T->Town.winter && D.kind == "anit";      // everybody sees to its fire, and in winter nobody gathers anything there
		if (T->Town.winter && D.hearth) Fire(*V, *B, bHeart);
		if (T->Town.winter && D.hands && !bHeart) Hands(*V, Id, B->hands, B->urgency);
		else if (D.homes || D.jobs)
		{
			V->AddSlot().AutoHeight()[Label(Tr(D.homes ? TEXT("Living here, {0} of {1}") : TEXT("Working here, {0} of {1}"), int32(B->people.size()), !D.homes ? D.jobs : T->Town.winter ? D.beds : D.homes))];
			const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Wide).InnerSlotPadding(FVector2D(5, 5));
			for (int P : B->people) Row->AddSlot()[PersonButton(P, 54)];
			if (B->people.empty()) Row->AddSlot()[Words(D.homes ? TEXT("The light is on and the owner is on the way.") : TEXT("Could use a pair of hands."), Slant(18), Soft)];
			V->AddSlot().AutoHeight()[Row];
		}
		if (!D.recipes.empty() && !bHeart)
		{
			V->AddSlot().AutoHeight()[Label(TEXT("What should they make?"))];
			const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Wide).InnerSlotPadding(FVector2D(5, 8));      // four in a row, with their names
			auto Add = [&](int32 R, TSharedRef<SWidget> Picture, const FString& Name, FMake Tip)
			{
				const TSharedRef<SWidget> One = SNew(SBox).WidthOverride(78).HeightOverride(78)[SNew(SPress).Frame(TEXT("yuva")).Grow(.07f).Sound(TEXT("sec")).Tip(Tip).OnPress_Lambda([T, Id, R] { pages::Do(T->Town.setRecipe(Id, R)); })
				[
					SNew(SOverlay)
					+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Picture]
					+ SOverlay::Slot()[SNew(SGauge).Size(78).Thick(6).Color(Copper).Track(B->recipe == R && B->pattern < 0 ? Rgb(0xAE7550, .35f) : FLinearColor::Transparent).Value_Lambda([T, Id, R] { const nefes::Building* Q = T->Town.building(Id); return Q && Q->recipe == R && Q->pattern < 0 && R >= 0 ? Q->work : 0.f; })]
				]];
				Row->AddSlot()[T->Town.winter ? Under(One, Name, B->recipe == R && B->pattern < 0) : One];
			};
			for (size_t R = 0; R < D.recipes.size(); ++R)
				if (!T->Town.winter || !D.recipes[R].in.empty()) Add(int32(R), D.recipes[R].out.empty() ? Icon(TEXT("si_zanaat"), 54) : GoodIcon(D.recipes[R].out[0].good, 54), Say(D.recipes[R].name), [&D, R]() -> TSharedRef<SWidget>
				{
					const nefes::Recipe& Q = D.recipes[R];
					const TSharedRef<SVerticalBox> C = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Words(Say(Q.name), look::Title(22))];
					if (!Q.in.empty()) C->AddSlot().AutoHeight().Padding(0, 4)[Amounts(Q.in, 28, true)];
					C->AddSlot().AutoHeight()[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)[Words(Tr(TEXT("in {0}"), Many(FMath::Max(1, FMath::RoundToInt(Q.hours)), TEXT("hour"), TEXT("hours"))), Text(17), Soft)] + SHorizontalBox::Slot().AutoWidth()[Amounts(Q.out, 28)]];
					return C;
				});
			Add(-1, Icon(TEXT("si_huzur"), 44), TEXT("Rest"), TextTip(TEXT("Take a break"), TEXT("Today is a tea day.")));
			V->AddSlot().AutoHeight()[Row];
		}
		const TSharedRef<SHorizontalBox> Slots = SNew(SHorizontalBox);
		auto Ask = [](int32 What) { return FSimpleDelegate::CreateLambda([What] { Asks = Asks == What ? 0 : What; }); };
		if (D.kind == "is")
		{
			const FString Makes = Suiting(B->def, false), Tools = Suiting(B->def, true);
			if (!Makes.IsEmpty()) Slots->AddSlot().AutoWidth().Padding(0, 0, 22, 0)[Hollow(TEXT("Pattern"), Tr(TEXT("Put in a piece you made and they'll keep making more like it. They know their way around these: {0}."), Makes), B->pattern, Ask(1), FSimpleDelegate::CreateLambda([T, Id] { pages::Do(T->Town.setPattern(Id, -1)); }))];
			if (!Tools.IsEmpty() && !T->Town.winter) Slots->AddSlot().AutoWidth().Padding(0, 0, 22, 0)[Hollow(TEXT("Tool"), Tr(TEXT("A good tool makes quick hands. What helps here: {0}."), Tools), B->tool, Ask(2), FSimpleDelegate::CreateLambda([T, Id] { pages::Do(T->Town.setTool(Id, -1)); }))];
		}
		if (((D.kind == "sus" && D.id != "ocak") || D.kind == "anit") && !bHeart) Slots->AddSlot().AutoWidth()[Hollow(D.kind == "anit" ? TEXT("Place of honor") : TEXT("On show"), D.kind == "anit" ? TEXT("The Source is waiting for a piece made by a master.") : T->Town.winter ? TEXT("Put one of your pieces here, where everybody passes.") : TEXT("Put one of your pieces here. Its light, sound and scent will carry down the street."), B->show, Ask(3), FSimpleDelegate())];
		if (Slots->NumSlots()) V->AddSlot().AutoHeight().Padding(0, 14, 0, 0)[Slots];
		if (D.kind == "zanaat") V->AddSlot().AutoHeight().Padding(0, 18, 0, 0)[TextButton(TEXT("To the bench"), FSimpleDelegate::CreateLambda([] { pages::Go(TEXT("zanaat")); }), TEXT("bakir"))];
		if (D.kind == "ambar") V->AddSlot().AutoHeight().Padding(0, 18, 0, 0)[TextButton(TEXT("Look at the shelves"), FSimpleDelegate::CreateLambda([] { pages::Go(TEXT("ambar")); }), TEXT("bakir"))];
	}
	V->AddSlot().AutoHeight().Padding(0, 18, 0, 0)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 14, 0)[TextButton(TEXT("Move"), FSimpleDelegate::CreateLambda([T, Id]
		{
			const nefes::Building* Q = T->Town.building(Id);
			if (!Q) return;
			const int32 Def = Q->def, Turn = Q->turn;
			pages::Go(TEXT("insa:tasi"));
			T->Hand = ENefesHand::Move; T->HandId = Id; T->HandDef = Def; T->HandTurn = Turn;
		}), TEXT("dugme"), true, 19)]
		+ SHorizontalBox::Slot().AutoWidth()[D.id == "ocak" ? SNullWidget::NullWidget : TextButton(Sure > 0 ? TEXT("Really take it down?") : TEXT("Take down"), FSimpleDelegate::CreateStatic(&pages::TakeDown), TEXT("dugme"), true, 19, TEXT("tik"), TextTip(FString(), Say(T->Defs.file("yards")["remove"]["key"].str())))]
	];
	if (B->built >= 1 && D.hearth && T->Town.winter) V->AddSlot().AutoHeight()[pages::Hearth(Id)];
	if (const FString S = B->built < 1 ? FString() : Speaks(Id, B->says); !S.IsEmpty()) V->AddSlot().AutoHeight().Padding(0, 16, 0, 0)[Slip(S)];
	return V;
}

/** "On thin bowls for five days. Last ate yesterday."; nothing as long as all is well. */
static FString Ate(const nefes::Person& P)
{
	const nefes::Json& J = Town()->Defs.file("count")["bowls"];
	const int32 Thin = FMath::RoundToInt32(P.body.thin), Ago = int32(Town()->Town.day) - int32(P.body.ate);
	FString S;
	if (Thin > 0) S = Say(J["thin"].str()).Replace(TEXT("{n}"), *Counted(Thin, TEXT("days")));
	if (P.body.ate < 0) { if (Town()->Town.day >= 1) S += (S.IsEmpty() ? TEXT("") : TEXT(" ")) + Say(J["never"].str()); }
	else if (Thin > 0 || Ago > 0) S += (S.IsEmpty() ? TEXT("") : TEXT(" ")) + (Ago < 2 ? Say(J["ate"].list[size_t(FMath::Max(0, Ago))].str()) : Say(J["ago"].str()).Replace(TEXT("{n}"), *FString::FromInt(Ago)));
	return S;
}
/** Whoever is cold says so before anything else, and why; empty: warm enough. The limit is that of the People page. */
static FString Cold(const nefes::Person& P)
{
	if (P.body.warm >= .35f) return {};
	const nefes::Json& J = Town()->Defs.file("count")["cold"];
	const nefes::Building* Home = Town()->Town.building(P.home);
	const nefes::FireAt* F = Home ? nefes::fireOf(std::as_const(Town()->Town), Home->id) : nullptr;
	return Say(J[P.body.warm < .15f ? "freezes" : "cold"].str()) + TEXT(" ") + Say(J[!Home ? "none" : !F || F->state == nefes::FireAt::Out ? "out" : "long"].str());
}
static TSharedRef<SWidget> PersonCard(int32 Id)
{
	UNefesTown* T = Town();
	const nefes::Person* P = T->Town.person(Id);
	if (!P) return SNullWidget::NullWidget;
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()[Head(Face(*P, 104), Say(P->name), Tr(FolkName(P->folk)) + (P->nature.empty() ? FString() : TEXT(", ") + Tr(Say(P->nature))) + (P->caller && int32(P->folk) < 4 ? TEXT(", ") + Say(T->Defs.file("lessons")["words"]["caller"][nefes::FolkIds[int32(P->folk)]].str()) : FString()))];
	if (!P->thought.empty()) V->AddSlot().AutoHeight().Padding(0, 14, 0, 0)[SNew(SOverlay) + SOverlay::Slot()[SNew(SImage).Image(Soft_(20)).ColorAndOpacity(Folk(P->folk).CopyWithNewOpacity(.10f))] + SOverlay::Slot().Padding(16, 10)[SNew(SBox).MinDesiredHeight(76).VAlign(VAlign_Center)[Lines(TEXT("“") + Say(P->thought) + TEXT("”"), Wide - 32, Slant(20))]]];       // room for three lines, so that the buttons below stay where they are
	const TSharedRef<SHorizontalBox> Drops = SNew(SHorizontalBox);
	static const uint32 BodyDye[4] = { 0xD9803A, 0x4AA3D8, 0xE4572E, 0xC08A44 };
	auto Has = [T, Id](int32 I) { const nefes::Person* Q = T->Town.person(Id); return !Q ? 0.f : I == 0 ? Q->body.fed : I == 1 ? Q->body.watered : I == 2 ? Q->body.warm : Q->body.rested; };
	if (T->Town.winter) for (int32 I = 0; I < 4; ++I)
	{
		// A body, and each part of it can be asked why.
		const std::vector<nefes::Json>& J = T->Defs.file("count")["body"].list[size_t(I)].list;
		Drops->AddSlot().FillWidth(1).HAlign(HAlign_Center)
		[
			SNew(SPress).Grow(.12f).Tip(TextTip(FString(), Say(J[1].str()))).OnPress_Lambda([T, Id, &J] { if (const nefes::Person* Q = T->Town.person(Id)) pages::Why(Say(Q->name), T->Town.why(J[0].str(), Id), FSlateApplication::Get().GetCursorPos()); })
			[
				SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Icon(TEXT("ihtiyac_") + Say(J[2].str()), 34, Rgb(BodyDye[I]), Say(J[1].str()))]
				+ SOverlay::Slot()[SNew(SGauge).Size(54).Thick(5).Color(Rgb(BodyDye[I])).Track(Rgb(0x7A5A3C, .22f)).Value_Lambda([Has, I] { return Has(I); })]
			]
		];
	}
	else for (int32 I = 0; I < 6; ++I)
	{
		static const uint32 Dye[6] = { 0xC08A44, 0xD9803A, 0x4AA3D8, 0xE4572E, 0x7DA85A, 0xA07BC0 };
		Drops->AddSlot().FillWidth(1).HAlign(HAlign_Center)
		[
			SNew(SPress).Sound(nullptr).Grow(.12f).Tip([T, Id, I]() -> TSharedRef<SWidget>
			{
				static const TCHAR* const Why[6] = { TEXT("A place to lay your head."), TEXT("The more kinds, the better."), TEXT("Tea, syrup, spring water."), TEXT("A brazier, a robe, a hot bath."), TEXT("Music, pretty corners, a view."), TEXT("The joy of being good at something.") };
				const nefes::Person* Q = T->Town.person(Id);
				return TextTip(Tr(TEXT("{0}, {1}"), NeedName(I), Q ? FMath::RoundToInt(Q->needs[I] * 100) : 0), Why[I])();
			})
			[
				SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Icon(TEXT("ihtiyac_") + FString(UTF8_TO_TCHAR(nefes::NeedIds[I])), 34, Rgb(Dye[I]), NeedName(I))]
				+ SOverlay::Slot()[SNew(SGauge).Size(54).Thick(5).Color(Rgb(Dye[I])).Track(Rgb(0x7A5A3C, .22f)).Value_Lambda([T, Id, I] { const nefes::Person* Q = T->Town.person(Id); return Q ? Q->needs[I] : 0.f; })]
			]
		];
	}
	V->AddSlot().AutoHeight().Padding(0, 16, 0, 0)[Drops];
	if (T->Town.winter)
		for (const FString& S : { Cold(*P), Ate(*P) }) if (!S.IsEmpty()) V->AddSlot().AutoHeight().Padding(0, 10, 0, 0)[Lines(S, Wide, Bold(18), Mix(Ember, Ink, .25f))];
	auto Place = [&](const TCHAR* Name, int32 Building, const FString& None)
	{
		const nefes::Building* B = T->Town.building(Building);
		V->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(84)[Words(Name, Text(18), Soft)]]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[B ? StaticCastSharedRef<SWidget>(SNew(SPress).Padding(FMargin(6, 2)).OnPress_Lambda([T, Building] { if (const nefes::Building* Q = T->Town.building(Building)) { pages::See(Q->x + .5f, Q->y + .5f); T->PickedPerson = -1; T->PickedBuilding = Building; } })[Words(Say(T->Town.def(*B).name), Bold(18))]) : StaticCastSharedRef<SWidget>(SNew(SBox).Padding(FMargin(6, 2))[Words(None, Slant(18), Soft)])]];
	};
	if (T->Town.winter) V->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(84)[Words(TEXT("right now"), Text(18), Soft)]] + SHorizontalBox::Slot().AutoWidth().Padding(6, 0, 0, 0)[SNew(SBox).MinDesiredHeight(44)[Lines(pages::Does(*P), Wide - 90, Bold(18))]]];      // room for two lines: it changes all day, and the buttons stay where they are
	Place(TEXT("home"), P->home, TEXT("none yet, just the stars")); const nefes::Yard* const Field = T->Town.yard(P->job);
	Place(TEXT("work"), P->job, Field ? Say(Field->name) : (T->Town.winter ? P->stage <= nefes::Stage::Child : P->look == 2) ? TEXT("being a child") : TEXT("still looking around"));
	if (const nefes::Person* F = T->Town.person(P->friendId))
		V->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(84)[Words(TEXT("friend"), Text(18), Soft)]] + SHorizontalBox::Slot().AutoWidth()[PersonButton(F->id, 42)] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0)[Words(Say(F->name), Bold(18))]];
	for (const nefes::Wish& W : T->Town.wishes)
		if (W.person == Id) { const int32 Wish = W.id; V->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[SNew(SPress).Frame(TEXT("fis")).Grow(.02f).Padding(FMargin(14, 8)).OnPress_Lambda([Wish] { pages::Go(FString::Printf(TEXT("istekler:%d"), Wish)); })[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Icon(TEXT("si_istek"), 30)] + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(10, 0, 0, 0)[Lines(Say(W.title), Wide - 80, Bold(18))]]]; }
	const TSharedRef<SHorizontalBox> Ways = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 14, 0)[TextButton(T->Follow == Id ? TEXT("Stay here") : TEXT("Follow"), FSimpleDelegate::CreateLambda([T, Id] { T->Follow = T->Follow == Id ? -1 : Id; }), TEXT("dugme"), true, 19)];
	if (!T->Town.winter) Ways->AddSlot().AutoWidth()[TextButton(TEXT("Give a gift"), FSimpleDelegate::CreateLambda([] { Asks = Asks == 4 ? 0 : 4; }), TEXT("bakir"), true, 19)];      // gifts belong to the bonds
	else if (P->body.warm < .6f) Ways->AddSlot().AutoWidth()[TextButton(Say(T->Defs.file("count")["cold"]["fire"].str()), FSimpleDelegate::CreateLambda([T, Id] { pages::Do(T->Town.toFire(Id)); }), TEXT("bakir"), true, 19)];
	V->AddSlot().AutoHeight().Padding(0, 18, 0, 0)[Ways];
	return V;
}

bool pages::Choosing() { return Asks != 0; }
TSharedRef<SWidget> pages::ChooseItem(TFunction<bool(const nefes::Item&)> Fits, TFunction<void(int32)> Chosen, const FString& Empty)
{
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	int32 N = 0;
	std::vector<const nefes::Item*> All;
	for (const nefes::Item& I : Town()->Town.items) if (I.building < 0 && I.person < 0 && Fits(I)) All.push_back(&I);
	std::stable_sort(All.begin(), All.end(), [](const nefes::Item* A, const nefes::Item* B) { return A->quality > B->quality; });
	for (const nefes::Item* I : All)
	{
		if (++N > 60) break;
		const int32 Id = I->id;
		V->AddSlot().AutoHeight().Padding(0, 2)[SNew(SPress).Padding(FMargin(8, 5)).Grow(.02f).Tip([Id]() -> TSharedRef<SWidget> { return ItemTip(Id); }).OnPress_Lambda([Chosen, Id] { Chosen(Id); })
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ItemIcon(*I, 48)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Lines(Say(I->name), 230, Bold(17))] + SVerticalBox::Slot().AutoHeight()[Words(Say(nefes::gradeOf(I->quality)), Text(16), Soft)]]
		]];
	}
	if (!N) return SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Lines(Empty, 290, Slant(19), Soft)] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 12, 0, 0)[TextButton(TEXT("To the bench"), FSimpleDelegate::CreateLambda([] { pages::Go(TEXT("zanaat")); }), TEXT("bakir"), true, 19)];
	return SNew(SBox).MaxDesiredHeight(520)[Scroll(V)];
}

/** What a store lets in and what there is, or what a patch still has, for the sign of its card. */
static uint32 Kept(const nefes::Yard& Y) { uint32 H = Mark(1, Y.first, Y.keep); if (Y.kind == nefes::YardKind::Dig) for (const nefes::Find& F : nefes::findsOf(Town()->Town, Y)) H = Mark(H, FMath::RoundToInt32(Town()->Town.store[size_t(F.good)]), FMath::RoundToInt32(nefes::digKeeps(Town()->Town, Y, F.good))); if (Y.kind == nefes::YardKind::Wood) H = Mark(H, Town()->Town.felled.size(), int(Town()->Town.day * 24)); for (const nefes::Find& F : nefes::findsOf(Town()->Town, Y)) H = Mark(H, F.good, F.left < .05f, FMath::RoundToInt32(F.left)); if (Y.kind == nefes::YardKind::Store) { for (const uint8_t K : Y.takes) H = Mark(H, int(K)); for (const float N : Town()->Town.store) H = Mark(H, N >= .01f); } return H; }
/** Who works there, for the sign of a card. */
static uint32 Busy(int32 Place) { uint32 H = Free(); for (const nefes::Person& P : Town()->Town.people) if (P.job == Place) H = Mark(H, P.id); return H; }
TSharedRef<SWidget> pages::Cards()
{
	UNefesTown* T = Town();
	auto Choice = [T](int32 B, int32 P) -> TSharedRef<SWidget>
	{
		if (!Asks) return SNullWidget::NullWidget;
		static const TCHAR* const Titles[5] = { TEXT(""), TEXT("What should they copy?"), TEXT("Which tool?"), TEXT("What goes here?"), TEXT("What would they like?") };
		const int32 A = Asks;
		return SNew(SAppear).From(FVector2f(-30, 0))[SNew(SPlate).Frame(TEXT("fis")).Padding(FMargin(22, 16))[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)[Words(Titles[A], look::Title(24))]
			+ SVerticalBox::Slot().AutoHeight()[pages::ChooseItem([T, A, Def = T->Town.building(B) ? T->Town.building(B)->def : -1](const nefes::Item& I)
			{
				const nefes::Blueprint& Q = T->Craft.blueprints[I.blueprint];
				return A == 1 || A == 2 ? Suits(Q, Def, A == 2) : A != 3 || Def < 0 || T->Defs.buildings[Def].kind != "anit" || Q.monument == T->Defs.buildings[Def].id;
			}, [T, A, B, P](int32 I)
			{
				if (pages::Do(A == 1 ? T->Town.setPattern(B, I) : A == 2 ? T->Town.setTool(B, I) : A == 3 ? T->Town.showItem(I, B) : T->Town.give(I, P))) Asks = 0;
			}, A == 2 ? TEXT("No tool on the shelf would help here.") : TEXT("Nothing on the shelf would do. The bench is free, though."))]]];
	};
	return SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Top).Padding_Lambda([T] { return FMargin(24, T->bBreathView ? 276 : 178, 0, 0); }).Visibility_Lambda([] { return pages::Open.IsEmpty() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
	[
		SNew(SLive).Every(.1f).Sign([T]
		{
			static int32 Was = -1;
			const int32 B = T->PickedBuilding, P = T->PickedPerson;
			if (const int32 Is = B >= 0 ? B : P; Is != Was) Was = Is, Asks = 0, Sure = 0;
			uint32 H = Mark(B, P, Asks, Sure > 0, T->Follow, T->Town.items.size());
			if (const nefes::Building* Q = T->Town.building(B)) { H = Mark(H, Stage(*Q), Q->recipe, Q->pattern, Q->tool, Q->show, int(Q->unity), Q->says); if (bool bNone; T->Town.winter && Q->built < 1) H = Mark(H, pages::Still(*Q, bNone)); if (T->Town.winter && Q->done && T->Town.def(*Q).hearth) H = Mark(H, Burns(*Q)); if (nefes::isCistern(T->Town, T->Town.def(*Q))) H = Mark(H, int(T->Town.day * 24)); for (int I : Q->people) H = Mark(H, I); if (T->Town.winter) H = Mark(H, Q->hands, Q->urgency, Busy(B), Speaks(B, Q->says)); }
			else if (const nefes::Yard* Y = T->Town.yard(B)) H = Mark(H, Y->hands, Y->urgency, Y->crop, Y->spare, Y->tiles.size() / 15, Busy(B), Speaks(B, Y->says), Kept(*Y), Grows(*Y));
			if (const nefes::Person* Q = T->Town.person(P)) H = Mark(H, Q->home, Q->job, T->Town.winter ? Cold(*Q) + Ate(*Q) : FString(), Q->body.warm < .6f, T->Town.winter ? pages::Does(*Q) : FString(), Q->friendId, Q->thought, T->Town.wishes.size());
			return H;
		}).Make([T, Choice]() -> TSharedRef<SWidget>
		{
			const nefes::Yard* const Y = T->Town.yard(T->PickedBuilding);
			const int32 B = Y || T->Town.building(T->PickedBuilding) ? T->PickedBuilding : -1, P = T->Town.person(T->PickedPerson) ? T->PickedPerson : -1;
			if (B < 0 && P < 0) return SNullWidget::NullWidget;
			return SNew(SHorizontalBox).Visibility(EVisibility::SelfHitTestInvisible)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[SNew(SPlate).Padding(FMargin(30, 26, 26, 30))[SNew(SBox).WidthOverride(Wide)[P >= 0 ? PersonCard(P) : Y ? YardCard(*Y) : BuildingCard(B)]]]
					+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, -6, -6, 0)[CloseButton()]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(18, 40, 0, 0)[Choice(B, P)];
		})
	];
}

// ---------------------------------------------------------------- one item
TSharedRef<SWidget> pages::Item(const FString& With)
{
	UNefesTown* T = Town();
	const int32 Id = FCString::Atoi(*With);
	const nefes::Item* I = T->Town.item(Id);
	if (!I) return SNullWidget::NullWidget;
	const nefes::Blueprint& B = T->Craft.blueprints[I->blueprint];
	const TSharedRef<SWrapBox> Traits = SNew(SWrapBox).PreferredSize(430).InnerSlotPadding(FVector2D(7, 7));
	for (int X : I->traits) Traits->AddSlot()[SNew(SPress).Sound(nullptr).Tip(TextTip(Say(T->Craft.traits[X].name), Say(T->Craft.traits[X].note)))[Chip(Say(T->Craft.traits[X].name), Gold, 18)]];
	const nefes::Union U = nefes::unionOf(I->breath);
	if (U != nefes::Union::None) Traits->AddSlot()[SNew(SPress).Sound(nullptr).Tip(TextTip(UnionName(U), UnionWhy(U)))[Chip(UnionName(U), Union(U), 18)]];
	const TSharedRef<SVerticalBox> Parts = SNew(SVerticalBox);
	for (size_t K = 0; K < I->parts.size() && K < B.slots.size(); ++K)
		Parts->AddSlot().AutoHeight().Padding(0, 3)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(20).HeightOverride(20)[SNew(SImage).Image(Disc()).ColorAndOpacity(Rgb(I->parts[K].color))]] + SHorizontalBox::Slot().AutoWidth().Padding(10, 0, 0, 0)[Words(Say(B.slots[K].name) + TEXT(": ") + Say(I->parts[K].name), Text(18))]];
	FString Where = TEXT("On the shelf.");
	if (const nefes::Person* P = T->Town.person(I->person)) Where = Tr(TEXT("{0} carries it around, proudly."), Say(P->name));
	else if (const nefes::Building* Q = T->Town.building(I->building)) Where = Tr(TEXT("Lives at the {0} now."), Say(T->Town.def(*Q).name));
	const TSharedRef<SEditableText> Name = SNew(SEditableText).Font(look::Title(36)).ColorAndOpacity(Ink).Text(FText::FromString(Say(I->name))).SelectAllTextWhenFocused(true).HintText(FText::FromString(Tr(TEXT("What is it called?"))))
		.OnTextCommitted_Lambda([T, Id](const FText& S, ETextCommit::Type How)
		{
			const FString N = S.ToString().TrimStartAndEnd().Left(48);
			if (How != ETextCommit::OnCleared && !N.IsEmpty()) { T->Town.rename(Id, TCHAR_TO_UTF8(*N)); if (How == ETextCommit::OnEnter) Sound(TEXT("yaz")); }
			if (How == ETextCommit::OnEnter) FSlateApplication::Get().SetAllUserFocusToGameViewport();
		});
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SPlate).Padding(FMargin(46, 38))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ItemIcon(*I, 230)] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14, 0, 0)[SNew(SFlower).Radius(96).Now(I->props)]]
			+ SHorizontalBox::Slot().AutoWidth().Padding(36, 6, 0, 0)
			[
				SNew(SBox).WidthOverride(450)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Quiet(Name)]
					+ SVerticalBox::Slot().AutoHeight()[Rule(430)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)[Words(Tr(TEXT("{0}, {1}. Quality {2}."), Say(B.name), Say(nefes::gradeOf(I->quality)), FMath::RoundToInt(I->quality)), Text(20), Soft)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 14)[Traits]
					+ SVerticalBox::Slot().AutoHeight()[Parts]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)[Lines(Where, 430, Slant(20), Soft)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)[Words(TEXT("Click the name to change it."), Text(16), Soft)]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0, 16, 0, 0)[ListenButton(Id)]
				]
			]
		]]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, -8, -8, 0)[CloseButton()]
	];
}
