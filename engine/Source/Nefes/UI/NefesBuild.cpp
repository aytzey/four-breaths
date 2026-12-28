#include "Core/Cistern.h"
#include "Core/Story.h"
#include "Game/NefesTown.h"
#include "UI/NefesPages.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

/** The drawer of buildings at the lower edge. As soon as the hand holds something it makes room and only a narrow board says what the hand does. */
using namespace look;

static int32 Tab = 4;                                      // the folk whose shelf is open, remembered while playing

static bool There(const nefes::BuildingDef& D) { for (const nefes::Building& B : Town()->Town.buildings) if (&Town()->Town.def(B) == &D) return true; return false; }

static TSharedRef<SWidget> Breaths(const nefes::Breath& B, float Size, const FLinearColor& Color)
{
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 I = 0; I < 4; ++I)
		if (B[I] >= 1)
		{
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[Icon(ElementIcon[I], Size)];
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0, 12, 0)[Words(FString::FromInt(FMath::FloorToInt(B[I])), Bold(Size * .72f), Color)];
		}
	return Row;
}
/** Two breaths meet from 2 on. When the second one lacks only a little, it is said, or a 1.9 stays a riddle. */
static FString Almost(const nefes::Breath& B)
{
	int32 A = 0, Second = -1;
	for (int32 I = 1; I < 4; ++I) if (B[I] > B[A]) A = I;
	for (int32 I = 0; I < 4; ++I) if (I != A && (Second < 0 || B[I] > B[Second])) Second = I;
	return B[A] >= 2 && B[Second] >= 1.25f && B[Second] < 2 ? Tr(TEXT("Almost! A little more {0}, and two breaths would meet here."), FString(ElementName(Second)).ToLower()) : FString();
}
static TSharedRef<SWidget> DefTip(int32 I)
{
	const nefes::Town& T = Town()->Town;
	const nefes::BuildingDef& D = T.defs->buildings[I];
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Words(Say(D.name), look::Title(25))];
	if (!T.openBuildings[I])
	{
		V->AddSlot().AutoHeight()[Lines(OpensAt(D.folk, D.bond) + TEXT(" ") + Tr(TEXT("Now it is {0}."), int32(T.bondWith(D.folk))), 320, Text(18), Soft)];
		if (D.kind == "anit" && T.chapter > 1) V->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[Lines(Say(nefes::storyWaits(T, int(D.folk))), 320, Slant(18), Soft)];
		return V;
	}
	if (!D.note.empty()) V->AddSlot().AutoHeight()[Lines(Say(D.note), 320, Slant(18), Soft)];
	auto Row = [&](const TCHAR* Name, TSharedRef<SWidget> W) { V->AddSlot().AutoHeight().Padding(0, 6, 0, 0)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(74)[Words(Name, Text(17), Soft)]] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[W]]; };
	if (!D.cost.empty()) Row(TEXT("costs"), Amounts(D.cost, 28, true)), Whence(*V, D.cost, 320);
	if (const int32 N = T.winter ? D.beds : D.homes) Row(T.winter ? TEXT("beds") : TEXT("homes"), Words(Tr(TEXT("for {0}"), Many(N, TEXT("person"), TEXT("people"))), Bold(18)));
	if (T.winter && D.kind == "anit") return V;               // the note says what it is for; what the calm town gathers there means nothing here
	if (const int32 N = T.winter ? D.hands : D.jobs) Row(TEXT("jobs"), Words(Tr(TEXT("for {0}"), Many(N, TEXT("person"), TEXT("people"))), Bold(18)));
	if (!T.winter)                                             // needs, breaths and what a house longs for are the calm game's
	{
		if (!D.serves.empty()) for (int32 N = 0; N < 6; ++N) if (D.serves == nefes::NeedIds[N]) Row(TEXT("gives"), Words(NeedName(N), Bold(18)));
		if (D.gives != nefes::Breath{}) Row(TEXT("breath"), Breaths(D.gives, 26, Ink));
		if (D.wants != nefes::Union::None) Row(TEXT("loves"), Chip(UnionName(D.wants), Union(D.wants)));
	}
	if (!D.recipes.empty())
	{
		const TSharedRef<SHorizontalBox> Outs = SNew(SHorizontalBox);
		for (const nefes::Recipe& R : D.recipes) for (const nefes::Amount& A : R.out) Outs->AddSlot().AutoWidth().Padding(0, 0, 5, 0)[GoodIcon(A.good, 30)];
		Row(TEXT("makes"), Outs);
	}
	return V;
}
static TSharedRef<SWidget> Card(int32 I)
{
	UNefesTown* T = Town();
	const nefes::BuildingDef& D = T->Defs.buildings[I];
	const bool bOpen = T->Town.openBuildings[I] != 0, bHere = D.once && There(D);
	const TSharedRef<SOverlay> Picture = SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Center)[SNew(SBox).RenderOpacity(bOpen ? 1.f : .22f)[BuildingIcon(D, 104)]];
	if (!bOpen) Picture->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Icon(TEXT("si_kilit"), 44)];
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Picture];
	const TSharedRef<STextBlock> Name = Lines(Say(D.name), 150, Bold(17));
	Name->SetJustification(ETextJustify::Center);
	V->AddSlot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[Name];
	if (!bOpen) V->AddSlot().AutoHeight().HAlign(HAlign_Center)[Words(Tr(TEXT("bond {0}"), D.bond), Bold(16))];
	else if (bHere) V->AddSlot().AutoHeight().HAlign(HAlign_Center)[Words(TEXT("built"), Slant(16), Soft)];
	else
	{
		const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(150).HAlign(HAlign_Center);
		for (const nefes::Amount& A : D.cost)
			Row->AddSlot()[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[GoodIcon(A.good, 24)] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(1, 0, 5, 0)[Price(A, Bold(15))]];
		V->AddSlot().AutoHeight().HAlign(HAlign_Center)[Row];
	}
	return SNew(SBox).WidthOverride(172).HeightOverride(222).Padding(5)
	[
		SNew(SPress).Frame(TEXT("kart")).Tint(bOpen ? FLinearColor::White : Rgb(0xD8C8AE)).Padding(FMargin(6, 9, 6, 7)).On(bOpen && !bHere).Sound(TEXT("al")).Tip([I]() -> TSharedRef<SWidget> { return DefTip(I); })
			.OnPress_Lambda([T, I] { T->Hand = ENefesHand::Build; T->HandDef = I; T->HandTurn = 0; })[V]
	];
}
static FString Wanted;                                     // the kind the advice speaks of; its group stands first
static TSharedRef<SWidget> Shelf()
{
	const nefes::Defs& D = Town()->Defs;
	static const struct { const char* Kind; const TCHAR* Name; } Kinds[] = { { "zanaat", TEXT("Essentials") }, { "ambar", TEXT("Essentials") }, { "liman", TEXT("Essentials") }, { "ev", TEXT("Homes") }, { "is", TEXT("Workplaces") }, { "hizmet", TEXT("Meeting places") }, { "anit", TEXT("Monument") }, { "sus", TEXT("Decorations") } };
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	const TCHAR* First = nullptr;
	for (const auto& K : Kinds) if (Wanted == K.Kind) First = K.Name;
	for (const bool bFirst : { true, false }) for (int32 K = 0; K < UE_ARRAY_COUNT(Kinds);)
	{
		const TSharedRef<SHorizontalBox> Group = SNew(SHorizontalBox);
		const TCHAR* Name = Kinds[K].Name;
		const bool bHeart = Town()->Town.winter && FCStringAnsi::Strcmp(Kinds[K].Kind, "anit") == 0;
		if ((Name == First) != bFirst) { ++K; continue; }
		for (; K < UE_ARRAY_COUNT(Kinds) && Kinds[K].Name == Name; ++K)
			for (size_t I = 0; I < D.buildings.size(); ++I) if (int(D.buildings[I].folk) == Tab && D.buildings[I].kind == Kinds[K].Kind && (Town()->Town.winter ? D.buildings[I].phase == 1 : D.buildings[I].bond <= 100)) Group->AddSlot().AutoWidth()[Card(int32(I))];
		if (!Group->NumSlots()) continue;
		const FString Beds = Town()->Town.winter && FCString::Strcmp(Name, TEXT("Homes")) == 0 ? pages::Beds(true) : FString();
		Row->AddSlot().AutoWidth().Padding(6, 0, 12, 0)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(8, 0, 0, 1)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Words(bHeart ? TEXT("The heart of the town") : Name, look::Title(19), Rgb(0xE9D6B4))] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)[Words(Beds, Slant(17), Rgb(0xE9D6B4, .8f))]] + SVerticalBox::Slot().AutoHeight()[Group]];
	}
	return Row;
}
static TSharedRef<SWidget> Tool(const TCHAR* Picture, const FString& Name, const FString& Why, TFunction<void()> Then, TAttribute<bool> Chosen = false)
{
	return RoundButton(Picture, 62, FSimpleDelegate::CreateLambda([Then] { Then(); }), TextTip(Name, Why), Chosen);
}
static FString Down() { return Town()->Town.winter ? TEXT("What it was made of stays where it stood.") : TEXT("You get back everything it cost."); }
static TSharedRef<SWidget> Drawer()
{
	UNefesTown* T = Town();
	if (T->Town.winter && Tab != 4 && Tab != int32(T->Town.folk)) Tab = 4;
	const TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox);
	for (const int32 I : { 4, 0, 1, 2, 3 })
	{
		if (T->Town.winter && I != 4 && I != int32(T->Town.folk)) continue;      // one people alone
		const nefes::Folk F = nefes::Folk(I);
		Tabs->AddSlot().AutoWidth().Padding(5, 0)
		[
			SNew(SPress).Frame(Tab == I ? TEXT("kart") : TEXT("dugme")).Grow(.04f).Sound(TEXT("sec")).Padding(FMargin(14, 7, 20, 12)).OnPress_Lambda([I] { Tab = I; })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(I == 4 ? FString(TEXT("si_can")) : TEXT("halk_") + FString(UTF8_TO_TCHAR(nefes::FolkIds[I])), 34, Folk(F), FolkName(F))]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)[Words(FString(FolkName(F)).Replace(TEXT("folk"), TEXT("")), Bold(19), Tab == I ? Ink : Cream)]
			]
		];
	}
	const TSharedRef<SVerticalBox> Tools = SNew(SVerticalBox);
	auto Pair = [&](TSharedRef<SWidget> A, TSharedRef<SWidget> B) { Tools->AddSlot().AutoHeight().Padding(0, 4)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[A] + SHorizontalBox::Slot().AutoWidth().Padding(4, 0)[B]]; };
	auto Lay = [T](int32 Kind) { return [T, Kind] { T->Hand = ENefesHand::Path; T->PathKind = Kind; }; };
	if (T->Town.winter)
	{
		const nefes::Json& P = T->Defs.file("yards")["paths"];
		auto Named = [](const FString& Name, TSharedRef<SWidget> Button) -> TSharedRef<SWidget> { return SNew(SBox).WidthOverride(94)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Button] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(Name, Bold(16), Rgb(0xE9D6B4))]]; };
		auto Block = [](const FString& Name, int32 Across, std::initializer_list<TSharedRef<SWidget>> All) -> TSharedRef<SWidget>
		{
			const TSharedRef<SWrapBox> Box = SNew(SWrapBox).PreferredSize(Across * 94 + 2).InnerSlotPadding(FVector2D(0, 6));
			for (const TSharedRef<SWidget>& W : All) Box->AddSlot()[W];
			return SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(8, 0, 0, 5)[Words(Name, look::Title(19), Rgb(0xE9D6B4))] + SVerticalBox::Slot().AutoHeight()[Box];
		};
		auto Way = [&](int32 Kind, const TCHAR* Picture, const TCHAR* Name, const TCHAR* Line) { return Named(Say(P["short"].list[size_t(Kind - 1)].str()), Tool(Picture, Name, Line, Lay(Kind))); };
		Tools->AddSlot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[Block(Say(P["name"].str()), 2, { Way(2, TEXT("si_yol2"), TEXT("Stone path"), TEXT("Hold and draw.")), Way(1, TEXT("si_yol1"), TEXT("Dirt path"), TEXT("Hold and draw.")), Way(3, TEXT("si_yol3"), TEXT("Boardwalk"), TEXT("Hold and draw. Crosses water, too.")),
				Named(Say(P["down"].str()), Tool(TEXT("si_kaldir"), TEXT("Take down"), Down(), [T] { T->Hand = ENefesHand::Remove; })) })]
		];
	}
	else
	{
	Pair(Tool(TEXT("si_yol2"), TEXT("Stone path"), TEXT("Hold and draw."), Lay(2)), Tool(TEXT("si_yol1"), TEXT("Dirt path"), TEXT("Hold and draw."), Lay(1)));
	Pair(Tool(TEXT("si_yol3"), TEXT("Boardwalk"), TEXT("Hold and draw. Crosses water, too."), Lay(3)), Tool(TEXT("si_kaldir"), TEXT("Take down"), Down(), [T] { T->Hand = ENefesHand::Remove; }));
	Tools->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4)[Tool(TEXT("si_hava"), TEXT("Breaths (Tab)"), TEXT("Which breath blows where?"), [T] { T->bBreathView = !T->bBreathView; }, TAttribute<bool>::CreateLambda([T] { return T->bBreathView; }))];
	}
	return SNew(SBox).WidthOverride(1660)
	[
		SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().Padding(0, 44, 0, 0)
		[
			SNew(SPlate).Frame(TEXT("tahta")).Padding(FMargin(26, 20, 26, 16))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(T->Town.winter ? VAlign_Top : VAlign_Center).Padding(0, T->Town.winter ? 4 : 0, 16, 0)[Tools]
				+ SHorizontalBox::Slot().FillWidth(1)[Scroll(SNew(SBox).Padding(FMargin(4, 4, 20, 8))[Shelf()], true)]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top)[Tabs]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 28, -10, 0)[CloseButton()]
	];
}
/** The land: a card for every kind of place one draws, with what it is for. Drying Yards wait until somebody carries things there (Core/Work.cpp). */
static TSharedRef<SWidget> Strip()
{
	UNefesTown* T = Town();
	const nefes::Json& J = T->Defs.file("yards");
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	using E = nefes::YardKind;
	for (const E K : { E::Field, E::Wood, E::Dig, E::Gather, E::Fish, E::Store, E::Burial })
	{
		const nefes::Json& Y = J["kinds"][pages::YardId(K)];
		const TSharedRef<STextBlock> For = Lines(Say(Y["for"].str()), 176, Text(17), Soft);
		For->SetJustification(ETextJustify::Center);
		const bool bWanted = pages::Lead == TEXT("insa:yard=") + FString(UTF8_TO_TCHAR(pages::YardId(K)));
		Row->AddSlot().AutoWidth()
		[
			SNew(SBox).WidthOverride(212).HeightOverride(212).Padding(6)
			[
				SNew(SPress).Frame(TEXT("kart")).Tint(bWanted ? Rgb(0xFFE2A6) : FLinearColor::White).Padding(FMargin(8, 12, 8, 10)).Sound(TEXT("al")).Tip(TextTip(Say(Y["name"].str()), Say(Y["line"].str())))
				.OnPress_Lambda([T, K] { T->Hand = ENefesHand::Draw; T->HandYard = K; })
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Icon(Say(Y["icon"].str()), 84)]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4, 0, 0)[Words(Say(Y["short"].str()), look::Title(25))]
					+ SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center).Padding(0, 2, 0, 0)[For]
				]
			]
		];
	}
	return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot()
		[
			SNew(SPlate).Frame(TEXT("tahta")).Padding(FMargin(24, 16, 24, 18))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(8, 0, 40, 6)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[Words(Say(J["land"].str()), look::Title(24), Cream)]
					+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center)[Words(T->Town.yards.empty() ? FString() : Say(J["press"].str()), Slant(18), Rgb(0xE9D6B4, .85f))]
				]
				+ SVerticalBox::Slot().AutoHeight()[Row]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, -16, -10, 0)[CloseButton()];
}
/** What the hand holds, and whether it may stand there. */
static TSharedRef<SWidget> Held()
{
	UNefesTown* T = Town();
	FString Picture, Name, Line, Keys = TEXT("Right-click when you're done");
	TSharedRef<SWidget> More = SNullWidget::NullWidget;
	bool bWarns = false;
	if (T->Hand == ENefesHand::Path)
	{
		static const TCHAR* const Names[3] = { TEXT("Dirt path"), TEXT("Stone path"), TEXT("Boardwalk") };
		Picture = FString::Printf(TEXT("si_yol%d"), T->PathKind); Name = Names[T->PathKind - 1]; Line = TEXT("Hold and draw. Hold Ctrl to erase.");
	}
	else if (T->Hand == ENefesHand::Remove) { Picture = TEXT("si_kaldir"); Name = TEXT("Take down"); Line = Tr(TEXT("Whatever you click comes down.")) + TEXT(" ") + Tr(Down()); }
	else if (T->Hand == ENefesHand::Draw)
	{
		const nefes::Json& J = T->Defs.file("yards"); const nefes::Json& Y = J["kinds"][pages::YardId(T->HandYard)];
		Picture = Say(Y["icon"].str()); Name = Say(Y["name"].str()); Line = Say(Y["line"].str()); Keys = Say(J["keys"].str());
	}
	else if (T->HandDef >= 0)
	{
		const nefes::BuildingDef& D = T->Defs.buildings[T->HandDef];
		Picture = TEXT("yapi_") + Say(D.mesh); Name = Say(D.name); Keys = TEXT("R turns it, Shift builds several, right-click cancels");
		if (!T->HandWhy.empty()) Line = Say(T->HandWhy);
		else if (T->Town.winter)                              // no breath points, no home ground
		{
			const bool bOver = T->Under.X >= 0;
			const std::string Longer = bOver ? T->Town.longer(T->HandDef, T->Under.X, T->Under.Y, T->HandTurn) : "", Fills = bOver ? nefes::cisternHint(T->Town, T->HandDef, T->Under.X, T->Under.Y, T->HandTurn) : "";
			bWarns = !Longer.empty();
			Line = Say(bWarns ? Longer : Fills.empty() ? D.note : Fills);
		}
		else if (T->Under.X >= 0)
		{
			const nefes::Town::Guess G = T->Town.guess(T->HandDef, T->Under.X, T->Under.Y, T->HandTurn);
			const FString Near = G.line.empty() || G.line.starts_with("Home ground") ? Almost(G.at) : FString();
			auto Wet = [&] { for (int32 Y = -1; Y <= nefes::Town::depth(D, T->HandTurn); ++Y) for (int32 X = -1; X <= nefes::Town::width(D, T->HandTurn); ++X) if (nefes::Land::inside(T->Under.X + X, T->Under.Y + Y) && T->Town.land.wet(T->Under.X + X, T->Under.Y + Y)) return true; return false; };
			Line = D.kind == "liman" && !Wet() ? TEXT("No boat will find it here. It wants to touch the water.") : !Near.IsEmpty() ? Near : !G.line.empty() ? Say(G.line) : !G.wanted ? Tr(TEXT("Longs for {0}. Here it would run at half strength."), UnionName(D.wants)) : G.homeland ? TEXT("Home ground. It will be happy here.") : TEXT("A good spot.");
			More = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Breaths(G.at, 28, Cream)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[G.unity == nefes::Union::None ? SNullWidget::NullWidget : StaticCastSharedRef<SWidget>(SNew(SOverlay) + SOverlay::Slot()[SNew(SImage).Image(Soft_(12)).ColorAndOpacity(Union(G.unity))] + SOverlay::Slot().Padding(12, 3)[Words(UnionName(G.unity), Bold(18))])];
		}
	}
	const bool bNo = !T->HandWhy.empty() && T->Hand != ENefesHand::Path && T->Hand != ENefesHand::Remove;
	return SNew(SPlate).Frame(TEXT("levha")).Padding(FMargin(22, 12, 26, 14))
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(Picture, 66, T->HandDef >= 0 ? Folk(T->Defs.buildings[T->HandDef].folk) : Copper, Name)]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 26, 0)
		[
			SNew(SBox).MinDesiredWidth(430)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Words(Name, look::Title(26), Cream)] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(18, 0, 0, 0)[More]]
				+ SVerticalBox::Slot().AutoHeight()[Words(Line, Text(19), bNo || bWarns ? Gold : Rgb(0xF0E0C2))]
				+ SVerticalBox::Slot().AutoHeight()[T->Hand == ENefesHand::Draw ? Words(Keys, Bold(18), Gold) : Words(Keys, Text(16), Rgb(0xE9D6B4, .62f))]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[TextButton(T->Hand == ENefesHand::Path || T->Hand == ENefesHand::Remove || T->Hand == ENefesHand::Draw ? TEXT("Done") : TEXT("Cancel"), FSimpleDelegate::CreateLambda([T] { T->Hand = ENefesHand::Look; }), TEXT("dugme"), true, 19)]
	];
}
TSharedRef<SWidget> pages::Build(const FString& With)
{
	UNefesTown* T = Town();
	// Whoever opens the drawer by himself finds it, once for every step of the beginning, where that step is done.
	static FString Led;
	FString Shelf_ = With;
	if (With.IsEmpty() && pages::Lead != Led && pages::Lead.StartsWith(TEXT("insa:"))) Shelf_ = pages::Lead.RightChop(5);
	Led = pages::Lead;
	Wanted.Empty();
	if (FString Folk_; Shelf_.Split(TEXT("="), &Folk_, &Wanted)) Shelf_ = Folk_;
	for (int32 I = 0; I < 5; ++I) if (Shelf_ == UTF8_TO_TCHAR(nefes::FolkIds[I])) Tab = I;
	if (With == TEXT("yol")) { T->Hand = ENefesHand::Path; T->PathKind = 2; }
	// "insa:put=kor_firin": that house straight into the hand; whoever opens the drawer by himself only finds it on top.
	if (Shelf_ == TEXT("put"))
		if (const int32 I = T->Defs.building(TCHAR_TO_UTF8(*Wanted)); I >= 0)
		{
			if (!With.IsEmpty()) T->Hand = ENefesHand::Build, T->HandDef = I, T->HandTurn = 0;
			Tab = int32(T->Defs.buildings[I].folk); Wanted = Say(T->Defs.buildings[I].kind);
		}
	// "insa:yard=field": the brush straight into the hand.
	if (Shelf_ == TEXT("yard") && !With.IsEmpty()) for (int32 I = 0; I < int32(nefes::YardKind::Count); ++I) if (Wanted == UTF8_TO_TCHAR(pages::YardId(nefes::YardKind(I)))) T->Hand = ENefesHand::Draw, T->HandYard = nefes::YardKind(I);
	auto Holds = [T] { return T->Hand != ENefesHand::Look; };
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 18).Visibility(EVisibility::SelfHitTestInvisible)
	[
		SNew(SLive).Every(.05f).Sign([T, Holds]
		{
			if (Holds()) return Mark(1, int(T->Hand), T->HandDef, T->HandTurn, T->PathKind, T->Under.X, T->Under.Y, T->HandWhy, int(T->HandYard));
			uint32 H = Mark(2, Tab, T->Town.buildings.size(), T->Town.yards.empty());
			for (size_t I = 0; I < T->Defs.buildings.size(); ++I)
				if (const nefes::BuildingDef& D = T->Defs.buildings[I]; int(D.folk) == Tab) { H = Mark(H, T->Town.openBuildings[I]); for (const nefes::Amount& A : D.cost) H = Mark(H, T->Town.store[A.good] >= A.n); }
			return H;
		}).Make([Holds, bLand = With == TEXT("land"), bPath = With == TEXT("yol") || With.StartsWith(TEXT("yard=")) || With.StartsWith(TEXT("put="))]() -> TSharedRef<SWidget> { return Holds() ? Held() : bPath ? SNullWidget::NullWidget : bLand ? Strip() : Drawer(); })
	];
}
