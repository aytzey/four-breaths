#include "Core/Story.h"
#include "Game/NefesTown.h"
#include "UI/NefesPages.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

/** The notebook: what was found, and the shadows and riddles of what was not. Left the list, right the one that is open. */
using namespace look;

enum EPart { Compounds, Traits, Patterns, Works, Goods, Techniques, Callings, Parts };
static const struct { const TCHAR* Id; const TCHAR* Name; const TCHAR* Picture; } Part_[Parts] = {
	{ TEXT("bilesikler"), TEXT("Finds"), TEXT("si_zanaat") }, { TEXT("ozellikler"), TEXT("Traits"), TEXT("si_odul") }, { TEXT("kaliplar"), TEXT("Blueprints"), TEXT("si_levha") },
	{ TEXT("eserler"), TEXT("My pieces"), TEXT("si_hediye") }, { TEXT("mallar"), TEXT("Goods"), TEXT("si_ambar") }, { TEXT("teknikler"), TEXT("Techniques"), TEXT("si_ates") }, { TEXT("cagrilar"), TEXT("Callings"), TEXT("cagri") } };
static int32 At = Compounds, Picked[Parts] = { -1, -1, -1, -1, -1, -1, -1 };
constexpr float Page = 580;                                // what is written on one page is as wide

/** The mix and steps that make a compound, as the bench reads them. */
static FString Recipe(const nefes::Compound& C)
{
	FString All;
	for (const nefes::Amount& A : C.sample.mix) All += FString::Printf(TEXT("%s%s=%d"), All.IsEmpty() ? TEXT("") : TEXT(","), *Say(Town()->Defs.goods[A.good].id), int32(A.n));
	All += TEXT("|");
	for (const nefes::Step& S : C.sample.steps) All += Say(Town()->Craft.techniques[S.technique].id) + FString::FromInt(S.strength) + (S.called ? TEXT("!,") : TEXT(","));
	return All;
}
static TSharedRef<SWidget> Shadow(TSharedRef<SWidget> W, bool bShadow) { return bShadow ? StaticCastSharedRef<SWidget>(SNew(SBox).RenderOpacity(.28f)[W]) : W; }
static TSharedRef<SWidget> Tile(int32 Id, TSharedRef<SWidget> Picture, const FString& Name, bool bKnown, float Under = 20)
{
	constexpr float Width = 108;
	const TSharedRef<STextBlock> T = Lines(Name, Width - 4, Text(15.5f), bKnown ? Ink : Soft);
	T->SetJustification(ETextJustify::Center); T->SetLineHeightPercentage(.88f);
	return SNew(SBox).WidthOverride(Width).HeightOverride(Width + Under)[SNew(SPress).Padding(FMargin(2, 6, 2, 2)).Grow(.05f).Sound(TEXT("sec")).Chosen_Lambda([Id] { return Picked[At] == Id; }).OnPress_Lambda([Id] { Picked[At] = Id; })
		[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Shadow(Picture, !bKnown)] + SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[T]]];
}

/** The petals a trait asks for: full when it was found, else only their golden line. */
static TSharedRef<SWidget> TraitFlower(const nefes::Trait& T, float Radius, bool bFound)
{
	if (Algo::NoneOf(T.props, [](const nefes::Span& S) { return S.lo > 0; }))
	{
		// It asks for something else: a mark, many goods, many steps, a breath.
		const int32 Breath = int32(std::max_element(T.breath.begin(), T.breath.end()) - T.breath.begin());
		const nefes::Technique* By = T.has ? Algo::FindByPredicate(Town()->Craft.techniques, [&T](const nefes::Technique& Q) { return Algo::AnyOf(Q.rules, [&T](const nefes::Rule& R) { return (R.mark & T.has) == T.has; }); }) : nullptr;
		return SNew(SBox).Padding(Radius * .3f).RenderOpacity(bFound ? 1.f : .4f)[By ? Icon(TEXT("teknik_") + Say(By->id), Radius * 1.4f) : Icon(T.has ? TEXT("si_zanaat") : T.goods.lo > 1 ? TEXT("si_ambar") : T.breath[Breath] > 0 ? ElementIcon[Breath] : TEXT("si_zanaat"), Radius * 1.4f)];
	}
	nefes::Slot Want;
	nefes::Props Has{};
	for (int32 K = 0; K < 8; ++K) if (T.props[K].lo > 0) Has[K] = Want.want[K] = T.props[K].lo, Want.weight[K] = 1;
	const TSharedRef<SFlower> F = SNew(SFlower).Radius(Radius).Core(Radius * .18f).Names(Radius > 60);
	if (bFound) F->Set(Has); else F->Want(&Want);
	return F;
}
/** Callings: the twelve, what two breaths make when they are called together, the old neighbors, and the jars. What is picked: 0 the callings, 100 unions, 200 neighbors, 300 the jars. */
static TSharedRef<SWidget> CallPage()
{
	UNefesTown* T = Town();
	const nefes::Json& Told = T->Town.story;
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	int32 Known = 0;
	const TSharedRef<SHorizontalBox> Four = SNew(SHorizontalBox);
	for (int32 F = 0; F < 4; ++F)
	{
		const TSharedRef<SVerticalBox> One = SNew(SVerticalBox);
		for (size_t I = 0; I < T->Defs.callings.size(); ++I)
		{
			const nefes::CallingDef& D = T->Defs.callings[I];
			if (int32(D.folk) != F) continue;
			const bool bKnown = T->Town.callings.size() > I && T->Town.callings[I].known;
			Known += bKnown;
			One->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[Tile(int32(I), Icon(TEXT("cagri_") + Say(D.id), 72, Folk(D.folk), Say(D.name)), Say(D.name), bKnown)];
		}
		Four->AddSlot().FillWidth(1).HAlign(HAlign_Center)[One];
	}
	auto Head = [&](const TCHAR* Name) { V->AddSlot().AutoHeight().Padding(6, 12, 0, 4)[Words(Name, Bold(18), Soft)]; };
	V->AddSlot().AutoHeight().Padding(3)[Four];
	Head(TEXT("Called together"));
	const TSharedRef<SHorizontalBox> Two = SNew(SHorizontalBox), Old = SNew(SHorizontalBox);
	auto Small = [](int32 Id, TSharedRef<SWidget> Picture, bool bKnown) { return SNew(SPress).Padding(FMargin(6)).Grow(.05f).Sound(TEXT("sec")).Chosen_Lambda([Id] { return Picked[Callings] == Id; }).OnPress_Lambda([Id] { Picked[Callings] = Id; })[Shadow(Picture, !bKnown)]; };
	for (int32 U = 1; U < 8; ++U) Two->AddSlot().FillWidth(1).HAlign(HAlign_Center)[Small(100 + U, Icon(TEXT("birlik_") + FString(UTF8_TO_TCHAR(nefes::UnionIds[U])), 62, Union(nefes::Union(U)), UnionName(nefes::Union(U))), Told["met"].has(nefes::UnionIds[U]))];
	V->AddSlot().AutoHeight()[Two];
	Head(TEXT("The old neighbors"));
	for (int32 F = 0; F < 4; ++F) Old->AddSlot().FillWidth(1).HAlign(HAlign_Center)[Small(200 + F, Icon(TEXT("yuz_") + FString(UTF8_TO_TCHAR(nefes::FolkIds[F])) + TEXT("_eski"), 84, Folk(nefes::Folk(F)), FolkName(nefes::Folk(F))), Told["old"].has(nefes::FolkIds[F]))];
	V->AddSlot().AutoHeight()[Old];
	Head(TEXT("The old Keeper's jars"));
	V->AddSlot().AutoHeight()[SNew(SPress).Padding(FMargin(8, 4)).Grow(.02f).Sound(TEXT("sec")).Chosen_Lambda([] { return Picked[Callings] == 300; }).OnPress_Lambda([] { Picked[Callings] = 300; })
		[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Icon(TEXT("tomar"), 54)] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)[Words(Tr(TEXT("{0} of {1} found"), int32(Told["jars"].size()), int32(T->Defs.file("scrolls").size())), Text(21))]]];
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1)[Words(Part_[At].Name, look::Title(42))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(0, 0, 14, 8)[Words(FString::Printf(TEXT("%d / %d"), Known, int32(T->Defs.callings.size())), Bold(20), Soft)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)[Rule(Page - 14)]
		+ SVerticalBox::Slot().FillHeight(1)[Scroll(V)];
}
static TSharedRef<SWidget> LeftPage()
{
	if (At == Callings) return CallPage();
	UNefesTown* T = Town();
	const nefes::Craft& C = T->Craft;
	const nefes::Town& W = T->Town;
	const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Page).InnerSlotPadding(FVector2D(6, 6));
	int32 Known = 0, All = 0, Hidden = 0;
	FString Under;
	switch (At)
	{
	case Compounds:
		All = int32(C.compounds.size());
		for (const bool bFound : { true, false })
			for (size_t I = 0; I < C.compounds.size(); ++I)
			{
				if ((W.foundCompounds[I] != 0) != bFound) continue;
				Known += bFound;
				if (!bFound && !nefes::storyHinted(W, int(I))) { ++Hidden; continue; }
				Row->AddSlot()[Tile(int32(I), GoodIcon(C.compounds[I].good, 72), bFound ? Say(C.compounds[I].name) : FString(TEXT("?")), bFound)];
			}
		if (Hidden) Under = Tr(Hidden == 1 ? TEXT("{0} more shadow will appear as your bonds grow.") : TEXT("{0} more shadows will appear as your bonds grow."), Hidden);
		break;
	case Traits:
		All = int32(C.traits.size());
		for (const bool bFound : { true, false }) for (size_t I = 0; I < C.traits.size(); ++I) if ((W.foundTraits[I] != 0) == bFound) { Known += bFound; Row->AddSlot()[Tile(int32(I), TraitFlower(C.traits[I], 34, bFound), bFound ? Say(C.traits[I].name) : FString(TEXT("?")), true)]; }
		break;
	case Patterns:
		All = int32(C.blueprints.size());
		for (const bool bOpen : { true, false }) for (size_t I = 0; I < C.blueprints.size(); ++I) if ((W.openBlueprints[I] != 0) == bOpen) { Known += bOpen; Row->AddSlot()[Tile(int32(I), Icon(TEXT("kalip_") + Say(C.blueprints[I].id), 72, Folk(C.blueprints[I].folk), Say(C.blueprints[I].name)), Say(C.blueprints[I].name), bOpen)]; }
		break;
	case Works:
	{
		std::vector<const nefes::Item*> Mine;
		for (const nefes::Item& I : W.items) Mine.push_back(&I);
		std::stable_sort(Mine.begin(), Mine.end(), [](const nefes::Item* A, const nefes::Item* B) { return A->quality > B->quality; });
		for (const nefes::Item* I : Mine) if (++Known <= 60) Row->AddSlot()[Tile(I->id, ItemIcon(*I, 72), Say(I->name), true, 64)];
		if (Mine.empty()) Under = TEXT("These pages are waiting for your first piece.");
		break;
	}
	case Goods:
		for (size_t I = 0; I < T->Defs.goods.size(); ++I) if (T->Defs.goods[I].compound < 0 && (W.winter || !T->Defs.goods[I].phase)) { ++All; if (W.seenGoods[I] || W.store[I] >= 1) { ++Known; Row->AddSlot()[Tile(int32(I), GoodIcon(int32(I), 72), Say(T->Defs.goods[I].name), true)]; } }
		break;
	default:
		All = int32(C.techniques.size());
		for (size_t I = 0; I < C.techniques.size(); ++I)
		{
			const nefes::Technique& Q = C.techniques[I];
			const bool bOpen = W.openTechniques[I] || C.knows(int(I), W.bond);
			Known += bOpen;
			Row->AddSlot()[Tile(int32(I), Icon(TEXT("teknik_") + Say(Q.id), 72, Q.opens == nefes::Union::None ? Element(Q.element) : Union(Q.opens), Say(Q.name)), Say(Q.name), bOpen)];
		}
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1)[Words(Part_[At].Name, look::Title(42))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(0, 0, 14, 8)[Words(All ? FString::Printf(TEXT("%d / %d"), Known, All) : FString::FromInt(Known), Bold(20), Soft)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)[Rule(Page - 14)]
		+ SVerticalBox::Slot().FillHeight(1)[Scroll(SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(3)[Row] + SVerticalBox::Slot().AutoHeight().Padding(6, 12)[Under.IsEmpty() ? SNullWidget::NullWidget : StaticCastSharedRef<SWidget>(Lines(Under, Page - 40, Slant(19), Soft))])];
}

static TSharedRef<SWidget> RightPage()
{
	UNefesTown* T = Town();
	const nefes::Craft& C = T->Craft;
	const nefes::Town& W = T->Town;
	const int32 I = Picked[At];
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	auto Add = [&](TSharedRef<SWidget> X, float Top = 0, EHorizontalAlignment A = HAlign_Center) { V->AddSlot().AutoHeight().HAlign(A).Padding(0, Top, 0, 0)[X]; };
	auto Centre = [](const FString& S, const FSlateFontInfo& F, const FLinearColor& Color = Ink) { const TSharedRef<STextBlock> B = Lines(S, Page - 40, F, Color); B->SetJustification(ETextJustify::Center); return B; };
	if (I < 0)
	{
		Add(SNew(SBox).HeightOverride(230)[SNullWidget::NullWidget]);
		Add(Icon(Part_[At].Picture, 96));
		static const TCHAR* const Say_[Parts] = { TEXT("Click a shadow. Each of them whispers something, and none of them speaks plainly."), TEXT("When matter has enough of one thing, it earns a name for it."), TEXT("A blueprint is only a shape. The rest is in your hands."), TEXT("What you've made, best first."), TEXT("What the valley gives and what the water brings."), TEXT("Four folks, sixteen skills and six shared secrets."), TEXT("Breaths come along if you ask them nicely. Each one likes to be asked differently.") };
		Add(Centre(Say_[At], Slant(24), Soft), 18);
		return V;
	}
	auto Steps = [&](const nefes::Compound& Q)
	{
		// What to take and what to do with it; the strength as dots under the picture.
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (const nefes::Amount& A : Q.sample.mix)
			Row->AddSlot().AutoWidth().Padding(3, 0)[SNew(SPress).Sound(nullptr).Tip([G = A.good]() -> TSharedRef<SWidget> { return GoodTip(G); })[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[GoodIcon(A.good, 58)] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(Count(A.n), Bold(17))]]];
		for (const nefes::Step& M : Q.sample.steps)
		{
			const nefes::Technique& K = C.techniques[M.technique];
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0, 2, 18)[Words(TEXT("›"), look::Title(30), Soft)];
			Row->AddSlot().AutoWidth()[SNew(SPress).Sound(nullptr).Tip(TextTip(Say(K.name), Tr(M.called ? TEXT("strength {0}, called by hand") : TEXT("strength {0}"), M.strength)))[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Icon(TEXT("teknik_") + Say(K.id), 58, Element(K.element), Say(K.name))] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(FString::ChrN(M.strength, TEXT('•')), Bold(17), Copper)]]];
		}
		return Row;
	};
	switch (At)
	{
	case Compounds:
	{
		const nefes::Compound& Q = C.compounds[I];
		const bool bFound = W.foundCompounds[I] != 0;
		Add(Shadow(GoodIcon(Q.good, 180), !bFound));
		Add(Centre(bFound ? Say(Q.name) : TEXT("No name yet"), look::Title(40)), 8);
		if (!bFound)
		{
			Add(Centre(TEXT("“") + Say(Q.hint) + TEXT("”"), Slant(26)), 26);
			Add(Centre(Q.folk == nefes::Folk::Ortak ? FString() : Q.other == nefes::Folk::Ortak ? Tr(TEXT("The {0} know. They aren't telling."), FolkName(Q.folk)) : Tr(TEXT("The {0} know one half, the {1} the other."), FolkName(Q.folk), FolkName(Q.other)), Text(19), Soft), 22);
			Add(TextButton(TEXT("To the bench"), FSimpleDelegate::CreateLambda([] { pages::Go(TEXT("zanaat")); }), TEXT("bakir")), 34);
			break;
		}
		Add(Centre(Say(Q.note), Slant(21), Soft), 4);
		Add(Steps(Q), 18);
		Add(SNew(SFlower).Radius(92).Now(Q.sample.props), 14);
		Add(TextButton(TEXT("Try it at the bench"), FSimpleDelegate::CreateLambda([&Q] { pages::Go(TEXT("zanaat:") + Recipe(Q)); }), TEXT("bakir")), 12);
		break;
	}
	case Traits:
	{
		const nefes::Trait& Q = C.traits[I];
		const bool bFound = W.foundTraits[I] != 0;
		const bool bPetals = Algo::AnyOf(Q.props, [](const nefes::Span& S) { return S.lo > 0; });
		Add(Centre(bFound ? Say(Q.name) : TEXT("Not seen yet"), look::Title(40)), 30);
		Add(Centre(bFound ? Say(Q.note) : bPetals ? TEXT("Matter that reaches the golden line earns this name.") : Q.has ? TEXT("It looks for a mark that only the work itself can leave.") : Q.goods.lo > 1 ? TEXT("It counts how many different goods went in.") : Q.steps.lo > 0 ? TEXT("It counts how many times the matter was worked.") : TEXT("It asks where the matter comes from and whose breath it carries."), Slant(22), Soft), 6);
		Add(TraitFlower(Q, 130, bFound), 24);
		if (bFound) for (int32 K = 0; K < 4; ++K) if (Q.love[K] >= .4f) Add(Centre(Tr(TEXT("The {0} love this."), FolkName(nefes::Folk(K))), Text(19), Folk(nefes::Folk(K))), 8);
		break;
	}
	case Patterns:
	{
		const nefes::Blueprint& Q = C.blueprints[I];
		const bool bOpen = W.openBlueprints[I] != 0;
		Add(Shadow(Icon(TEXT("kalip_") + Say(Q.id), 170, Folk(Q.folk), Say(Q.name)), !bOpen));
		Add(Centre(Say(Q.name), look::Title(40)), 8);
		if (!bOpen) { Add(Centre(OpensAt(Q.folk, Q.bond), Slant(22), Soft), 10); break; }
		Add(Centre(Say(Q.note), Slant(21), Soft), 4);
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (const nefes::Slot& S : Q.slots)
		{
			const TSharedRef<SFlower> F = SNew(SFlower).Radius(54).Core(8).Names(false);
			F->Want(&S);
			Row->AddSlot().AutoWidth().Padding(12, 0)[SNew(SPress).Sound(nullptr).Tip([S]() -> TSharedRef<SWidget> { const TSharedRef<SFlower> G = SNew(SFlower).Radius(90); G->Want(&S); return SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Words(Say(S.name), look::Title(23))] + SVerticalBox::Slot().AutoHeight()[G]; })[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[F] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(Say(S.name), Bold(18))]]];
		}
		Add(Row, 22);
		if (!Q.makers.empty()) { const TSharedRef<SHorizontalBox> Who = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(TEXT("made by"), Text(18), Soft)]; for (int D : Q.makers) Who->AddSlot().AutoWidth().Padding(8, 0, 0, 0)[SNew(SPress).Sound(nullptr).Tip(TextTip(Say(T->Defs.buildings[D].name), FString()))[BuildingIcon(T->Defs.buildings[D], 60)]]; Add(Who, 20); }
		Add(TextButton(TEXT("Use this blueprint"), FSimpleDelegate::CreateLambda([&Q] { pages::Go(TEXT("zanaat:||") + Say(Q.id)); }), TEXT("bakir")), 24);
		break;
	}
	case Works:
	{
		const nefes::Item* Q = T->Town.item(I);
		if (!Q) break;
		Add(ItemIcon(*Q, 190));
		Add(Centre(Say(Q->name), look::Title(38)), 8);
		Add(Centre(Tr(TEXT("{0}, {1}"), Say(nefes::gradeOf(Q->quality)), FMath::RoundToInt(Q->quality)), Bold(20), Soft), 2);
		Add(SNew(SFlower).Radius(92).Now(Q->props), 14);
		Add(TextButton(TEXT("Take a closer look"), FSimpleDelegate::CreateLambda([I] { pages::Go(FString::Printf(TEXT("esya:%d"), I)); }), TEXT("bakir")), 14);
		break;
	}
	case Goods:
	{
		const nefes::Good& Q = T->Defs.goods[I];
		Add(GoodIcon(I, 140));
		Add(Centre(Say(Q.name), look::Title(40)), 6);
		if (!Q.note.empty()) Add(Centre(Say(Q.note), Slant(21), Soft), 2);
		if (Q.bench && !Q.family.empty())
		{
			const nefes::Substance S = C.begin(T->Defs, { { I, 1 } });
			Add(SNew(SFlower).Radius(100).Now(S.props), 16);
		}
		auto Who = [&](const TCHAR* Name, TFunction<bool(const nefes::Recipe&)> Uses)
		{
			const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(120)[Words(Name, Text(18), Soft)]];
			int32 N = 0;
			for (const nefes::BuildingDef& D : T->Defs.buildings) if (N < 6 && Algo::AnyOf(D.recipes, Uses)) { ++N; Row->AddSlot().AutoWidth().Padding(4, 0)[SNew(SPress).Sound(nullptr).Tip(TextTip(Say(D.name), FString()))[BuildingIcon(D, 58)]]; }
			if (N) Add(Row, 12, HAlign_Left);
		};
		Who(TEXT("made by"), [I](const nefes::Recipe& R) { return Algo::AnyOf(R.out, [I](const nefes::Amount& A) { return A.good == I; }); });
		Who(TEXT("used by"), [I](const nefes::Recipe& R) { return Algo::AnyOf(R.in, [I](const nefes::Amount& A) { return A.good == I; }); });
		break;
	}
	case Callings:
	{
		const nefes::Json& Told = T->Defs.file("lessons");
		if (I >= 300)
		{
			Add(Icon(TEXT("tomar"), 170), 20);
			Add(Centre(TEXT("The old Keeper's jars"), look::Title(40)), 10);
			Add(Centre(TEXT("The Windfolk had taken all the paper for kites, so the old Keeper kept the good notes in jars. Twelve of them lie about the valley, each where only a calling can reach."), Slant(22), Soft), 14);
			// What was read so far, the last ones first.
			std::vector<std::pair<double, const nefes::Json*>> Read;
			for (const nefes::Json& J : T->Defs.file("scrolls").list) if (W.story["jars"].has(J["id"].str())) Read.push_back({ -W.story["jars"][J["id"].str()].num(), &J });
			std::sort(Read.begin(), Read.end());
			for (size_t K = 0; K < Read.size() && K < 3; ++K)
			{
				Add(Centre(TEXT("“") + Say(Told["note"]["texts"][Read.size() - 1 - K].str()) + TEXT("”"), Text(19)), 20);
				Add(SNew(SPress).Padding(FMargin(8, 2)).Tip(TextTip(TEXT("On the back"), Say((*Read[K].second)["text"].str()))).OnPress_Lambda([Find = C.compound((*Read[K].second)["find"].str())] { if (Find >= 0) At = Compounds, Picked[At] = Find; })[Words(TEXT("on the back: something to make"), Slant(18), Soft)], 2);
			}
			break;
		}
		if (I >= 200)
		{
			const std::string Id = nefes::FolkIds[I - 200];
			const nefes::Json& Q = Told["old"][Id];
			const bool bMet = W.story["old"].has(Id);
			Add(Shadow(Icon(TEXT("yuz_") + Say(Id) + TEXT("_eski"), 220, Folk(nefes::Folk(I - 200)), Say(Q["name"].str())), !bMet), 20);
			Add(Centre(bMet ? Say(Q["name"].str()) : TEXT("Somebody is there"), look::Title(40)), 10);
			Add(Centre(Say(Q[bMet ? "text" : "shadow"].str()), bMet ? Text(22) : Slant(26), bMet ? Ink : Soft), 20);
			break;
		}
		if (I >= 100)
		{
			const nefes::Union U = nefes::Union(I - 100);
			const std::string Id = nefes::UnionIds[I - 100];
			const bool bMet = W.story["met"].has(Id);
			Add(Shadow(Icon(TEXT("birlik_") + Say(Id), 170, Union(U), UnionName(U)), !bMet), 20);
			Add(Centre(bMet ? UnionName(U) : TEXT("Not met yet"), look::Title(40)), 10);
			Add(Centre(bMet ? Say(Told["meets"][Id]["text"].str()) : TEXT("“") + Say(Told["meets"][Id]["riddle"].str()) + TEXT("”"), bMet ? Text(22) : Slant(26)), 20);
			if (!bMet) Add(Centre(TEXT("Call one, and the other in the same place soon after."), Text(19), Soft), 22);
			break;
		}
		const nefes::CallingDef& Q = T->Defs.callings[I];
		const bool bKnown = W.callings.size() > size_t(I) && W.callings[I].known;
		Add(Shadow(Icon(TEXT("cagri_") + Say(Q.id), 170, Folk(Q.folk), Say(Q.name)), !bKnown), 20);
		Add(Centre(Say(Q.name), look::Title(44)), 10);
		for (const nefes::Person& P : W.people) if (P.folk == Q.folk && !P.elder.empty()) { Add(Centre(Tr(bKnown ? TEXT("learned from {0}") : TEXT("something to learn from {0}"), Say(P.name)), Bold(20), Soft), 2); break; }
		Add(Centre(bKnown ? Say(Q.note) : W.winter ? OpensAt(Q.folk, 0) : Tr(TEXT("Its teacher writes to you at bond {0}. Now it's {1}."), int32(Q.bond), int32(W.bondWith(Q.folk))), Slant(24)), 20);
		if (!bKnown) break;
		Add(Centre(Say(Q.how), Text(21), Soft), 14);
		if (!Q.cost.empty()) Add(Amounts(Q.cost, 34, true), 14);
		Add(TextButton(TEXT("Call"), FSimpleDelegate::CreateLambda([Id = Say(Q.id)] { pages::Go(TEXT("cagri:") + Id); }), TEXT("bakir")), 28);
		break;
	}
	default:
	{
		const nefes::Technique& Q = C.techniques[I];
		const bool bOpen = W.openTechniques[I] || C.knows(I, W.bond), bUnion = Q.opens != nefes::Union::None;
		Add(Shadow(Icon(TEXT("teknik_") + Say(Q.id), 170, bUnion ? Union(Q.opens) : Element(Q.element), Say(Q.name)), !bOpen), 20);
		Add(Centre(Say(Q.name), look::Title(44)), 10);
		Add(Centre(bUnion ? Tr(TEXT("a secret of {0}"), UnionName(Q.opens)) : Tr(TEXT("a skill of the {0}"), FolkName(nefes::Folk(Q.element))), Bold(20), Soft), 2);
		Add(Centre(bOpen ? Say(Q.note) : OpensAt(Q), Slant(24)), 20);
		// What of the found compounds needs it.
		const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Page - 60).InnerSlotPadding(FVector2D(8, 8));
		int32 N = 0;
		for (size_t K = 0; K < C.compounds.size(); ++K) if (W.foundCompounds[K] && Algo::AnyOf(C.compounds[K].moves, [I](const auto& M) { return M.technique == I; })) { ++N; Row->AddSlot()[SNew(SPress).Tip(TextTip(Say(C.compounds[K].name), FString())).OnPress_Lambda([K] { At = Compounds; Picked[At] = int32(K); })[GoodIcon(C.compounds[K].good, 58)]]; }
		if (N) { Add(Words(TEXT("What you've found with it"), Text(18), Soft), 30); Add(Row, 8); }
	}
	}
	return V;
}

TSharedRef<SWidget> pages::Book(const FString& With)
{
	FString Name = With, Which;
	With.Split(TEXT("="), &Name, &Which);
	for (int32 I = 0; I < Parts; ++I) if (Name == Part_[I].Id) { At = I; if (!Which.IsEmpty()) Picked[I] = FCString::Atoi(*Which); }
	if (At == Works && !Town()->Town.item(Picked[Works])) Picked[Works] = -1;
	const TSharedRef<SVerticalBox> Tabs = SNew(SVerticalBox);
	for (int32 I = 0; I < Parts; ++I) Tabs->AddSlot().AutoHeight().Padding(0, 7)[RoundButton(Part_[I].Picture, 72, FSimpleDelegate::CreateLambda([I] { At = I; Sound(TEXT("kagit"), .7f); }), TextTip(Part_[I].Name, FString()), TAttribute<bool>::CreateLambda([I] { return At == I; }))];
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center).Visibility(EVisibility::SelfHitTestInvisible)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)[Tabs]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(1430).HeightOverride(920)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[SNew(SImage).Image(&Frame("defter").Brush).OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })]
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(92, 48, 0, 0)[SNew(SBox).WidthOverride(Page + 14).HeightOverride(770)[SNew(SLive).Sign([] { return Mark(At, Town()->Town.items.size()); }).Every(.03f).Make([] { return SNew(SAppear).From(FVector2f(-16, 0))[LeftPage()]; })]]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 56, 96, 0)[SNew(SBox).WidthOverride(Page).HeightOverride(790)[SNew(SLive).Sign([] { return Mark(At, Picked[At]); }).Every(.03f).Make([] { return SNew(SAppear).From(FVector2f(16, 0))[RightPage()]; })]]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, -8, -8, 0)[CloseButton()]
			]
		]
	];
}
