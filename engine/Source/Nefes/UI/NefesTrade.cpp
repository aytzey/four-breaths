#include "Core/Story.h"
#include "Game/NefesTown.h"
#include "Rendering/DrawElements.h"
#include "UI/NefesPages.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

/** What goes from hand to hand: the wishes, the store, the visitor's scales, the letters. */
using namespace look;

static TSharedRef<SWidget> Framed(TSharedRef<SWidget> Sheet) { return SNew(SOverlay) + SOverlay::Slot()[Sheet] + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, -8, -8, 0)[CloseButton()]; }

// ---------------------------------------------------------------- wishes
static int32 Unfolded = -1, Offers = -1, Top = -1;         // the wish that lies open, the one an item is looked for, the one somebody was sent to: it lies above the others
static TSharedRef<SWidget> WishNote(const nefes::Wish& W)
{
	UNefesTown* T = Town();
	constexpr float Width = 440;
	const int32 Id = W.id;
	const nefes::Person* P = T->Town.person(W.person);
	const bool bOpen = Unfolded == Id, bCan = nefes::storyCan(T->Town, W);
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SOverlay) + SOverlay::Slot()[P ? Face(*P, 60) : Icon(W.story ? TEXT("si_odul") : TEXT("si_istek"), 60)] + SOverlay::Slot().Padding(-4)[SNew(SGauge).Size(68).Thick(4).Color(bCan ? Rgb(0x7DB04E) : Gold).Track(FLinearColor::Transparent).Value(bCan || W.story ? 1.f : 0.f)]]
		+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(14, 0, 0, 0)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Lines(Say(W.title), Width - 90, look::Title(24))] + SVerticalBox::Slot().AutoHeight()[Words(P ? Say(P->name) : FString(TEXT("for the whole valley")), Text(17), Soft)]]
	];
	if (bOpen)
	{
		if (!W.text.empty()) V->AddSlot().AutoHeight().Padding(0, 10, 0, 0)[Lines(TEXT("“") + Say(W.text) + TEXT("”"), Width, Slant(20))];
		V->AddSlot().AutoHeight().Padding(0, 12, 0, 8)[Rule(Width)];
		if (!W.need.empty()) V->AddSlot().AutoHeight()[Lines(Say(W.need), Width, Bold(19))];
		if (!W.goods.empty()) V->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[Amounts(W.goods, 36, true)];
		// Whoever lacks something reads where it comes from.
		for (const nefes::Amount& A : W.goods) if (T->Town.store[A.good] < A.n) V->AddSlot().AutoHeight().Padding(0, 4, 0, 0)[Lines(Say(T->Defs.goods[A.good].name) + TEXT(": ") + GoodFrom(A.good), Width, Text(17), Soft)];
		const bool bItem = W.blueprint >= 0 || !W.traits.empty() || W.compound >= 0;
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		if (W.calling >= 0) Row->AddSlot().AutoWidth()[TextButton(TEXT("Go there and call"), FSimpleDelegate::CreateLambda([T, C = W.calling]
		{
			const std::vector<nefes::Spot> At = nefes::storyCalls(T->Town, C);
			pages::Go(TEXT("kapat"));
			if (!At.empty()) pages::See(At[0].x, At[0].y);
			pages::Hold(C);
		}), TEXT("bakir"), true, 20)];
		else if (bItem)
		{
			bool bFits = false;
			for (const nefes::Item& I : T->Town.items) bFits |= I.building < 0 && I.person < 0 && nefes::storyFits(T->Town, W, I);
			if (bFits) Row->AddSlot().AutoWidth()[TextButton(TEXT("Choose a piece"), FSimpleDelegate::CreateLambda([Id] { Offers = Offers == Id ? -1 : Id; }), TEXT("bakir"), true, 20)];
			else Row->AddSlot().AutoWidth()[TextButton(TEXT("To the bench"), FSimpleDelegate::CreateLambda([T, B = W.blueprint] { pages::Go(B >= 0 ? TEXT("zanaat:||") + Say(T->Craft.blueprints[B].id) : FString(TEXT("zanaat"))); }), TEXT("bakir"), true, 20)];
		}
		else if (W.goods.empty()) { if (bCan) Row->AddSlot().AutoWidth()[TextButton(TEXT("All set"), FSimpleDelegate::CreateLambda([T, Id] { pages::Do(T->Town.fulfil(Id)); }), TEXT("bakir"), true, 20)]; else if (W.building >= 0 || !W.kind.empty()) Row->AddSlot().AutoWidth()[TextButton(TEXT("Open the drawer"), FSimpleDelegate::CreateLambda([T, B = W.building] { pages::Go(B >= 0 ? TEXT("insa:") + FString(UTF8_TO_TCHAR(nefes::FolkIds[int(T->Defs.buildings[B].folk)])) : FString(TEXT("insa"))); }), TEXT("dugme"), true, 20)]; }
		else if (const auto Riddle = std::find_if(W.goods.begin(), W.goods.end(), [T](const nefes::Amount& A) { const int32 K = T->Defs.goods[A.good].compound; return K >= 0 && !T->Town.foundCompounds[K]; }); Riddle != W.goods.end())
			Row->AddSlot().AutoWidth()[TextButton(TEXT("See the riddle"), FSimpleDelegate::CreateLambda([K = T->Defs.goods[Riddle->good].compound] { pages::Go(TEXT("defter:bilesikler=") + FString::FromInt(K)); }), TEXT("bakir"), true, 20)];
		else Row->AddSlot().AutoWidth()[TextButton(bCan ? TEXT("Hand it over") : TEXT("Not enough yet"), FSimpleDelegate::CreateLambda([T, Id] { pages::Do(T->Town.fulfil(Id)); }), TEXT("bakir"), bCan, 20)];
		if (P) Row->AddSlot().AutoWidth().Padding(14, 0, 0, 0)[TextButton(TEXT("Go and see them"), FSimpleDelegate::CreateLambda([T, Who = P->id] { if (const nefes::Person* Q = T->Town.person(Who)) { pages::See(Q->x, Q->y); pages::Go(TEXT("kapat")); T->PickedPerson = Who; } }), TEXT("dugme"), true, 20)];
		if (Row->NumSlots()) V->AddSlot().AutoHeight().Padding(0, 16, 0, 2)[Row];
		if (Offers == Id && bItem)
			V->AddSlot().AutoHeight().Padding(0, 12, 0, 0)[pages::ChooseItem([T, Id](const nefes::Item& I) { for (const nefes::Wish& Q : T->Town.wishes) if (Q.id == Id) return nefes::storyFits(T->Town, Q, I); return false; }, [T, Id](int32 I) { if (pages::Do(T->Town.fulfil(Id, I))) Offers = -1; }, FString())];
	}
	return SNew(SPress).Frame(TEXT("fis")).Grow(bOpen ? 0 : .02f).Sound(TEXT("sec")).Padding(FMargin(20, 14)).OnPress_Lambda([Id, bOpen] { Unfolded = bOpen ? -1 : Id; })[SNew(SBox).WidthOverride(Width)[V]];
}
TSharedRef<SWidget> pages::Wishes(const FString& With)
{
	UNefesTown* T = Town();
	Top = With.IsEmpty() ? -1 : FCString::Atoi(*With);
	if (!With.IsEmpty()) Unfolded = Top;
	else if (!T->Town.wishes.empty() && !Algo::AnyOf(T->Town.wishes, [](const nefes::Wish& W) { return W.id == Unfolded; })) Unfolded = T->Town.wishes[0].id;
	return SNew(SBox).HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(0, 110, 26, 20).Visibility(EVisibility::SelfHitTestInvisible)
	[
		Framed(SNew(SPlate).Frame(TEXT("tahta")).Padding(FMargin(26, 20, 20, 26))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(8, 0, 0, 10)[Words(TEXT("Who is hoping for what?"), look::Title(32), Cream)]
			+ SVerticalBox::Slot().AutoHeight().MaxHeight(670)
			[
				Scroll(SNew(SBox).WidthOverride(506).Padding(FMargin(4, 4, 12, 8))
				[
					SNew(SLive).Sign([T] { uint32 H = Mark(Unfolded, Offers, T->Town.items.size()); for (const nefes::Wish& W : T->Town.wishes) { H = Mark(H, W.id, nefes::storyCan(T->Town, W), T->Town.buildings.size()); if (W.id == Unfolded) for (const nefes::Amount& A : W.goods) H = Mark(H, int(T->Town.store[A.good])); } return H; }).Make([T]() -> TSharedRef<SWidget>
					{
						const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
						for (const bool bTop : { true, false }) for (const nefes::Wish& W : T->Town.wishes) if ((W.id == Top) == bTop) V->AddSlot().AutoHeight().Padding(0, 6)[WishNote(W)];
						if (T->Town.wishes.empty()) V->AddSlot().AutoHeight().Padding(10, 6, 10, 14)[Lines(TEXT("Everyone is content. Somebody will think of something by morning."), 440, Slant(21), Cream)];
						return V;
					})
				])
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(14, 8, 10, 0)
			[
				// What the whole valley waits for.
				SNew(SLive).Every(.5f).Sign([T] { return Mark(nefes::storyWaits(T->Town)); }).Make([T]() -> TSharedRef<SWidget>
				{
					const FString S = Say(nefes::storyWaits(T->Town));
					return S.IsEmpty() ? SNullWidget::NullWidget : StaticCastSharedRef<SWidget>(Lines(S, 470, Slant(18), Rgb(0xE9D6B4)));
				})
			]
		])
	];
}

// ---------------------------------------------------------------- the store
static bool Things = false;                                // the shelf of finished things instead of goods
TSharedRef<SWidget> pages::Store()
{
	UNefesTown* T = Town();
	static constexpr float Width = 900;
	auto Goods = [T]() -> TSharedRef<SWidget>
	{
		const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
		auto Shelf = [&](const FString& Name, TFunction<bool(const nefes::Good&)> In)
		{
			const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Width).InnerSlotPadding(FVector2D(6, 6));
			for (size_t I = 0; I < T->Defs.goods.size(); ++I)
			{
				const nefes::Good& G = T->Defs.goods[I];
				if (!In(G) || (!T->Town.seenGoods[I] && T->Town.store[I] < 1)) continue;
				const float N = T->Town.store[I];
				Row->AddSlot()[SNew(SBox).WidthOverride(92).HeightOverride(98)[SNew(SPress).Sound(nullptr).Padding(FMargin(4)).Grow(.06f).Tip([I]() -> TSharedRef<SWidget> { return GoodTip(int32(I)); })
				[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SBox).RenderOpacity(N < 1 ? .4f : 1.f)[GoodIcon(int32(I), 62)]] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(Count(N), Bold(18), N < 1 ? Soft : Ink)]]]];
			}
			if (!Row->GetChildren()->Num()) return;
			V->AddSlot().AutoHeight().Padding(0, 10, 0, 2)[Words(Name, Bold(18), Soft)];
			V->AddSlot().AutoHeight()[Row];
		};
		for (const int32 F : { 4, 0, 1, 2, 3 }) Shelf(F == 4 ? TEXT("From the valley") : Tr(TEXT("From the {0}"), FolkName(nefes::Folk(F))), [F](const nefes::Good& G) { return int(G.folk) == F; });
		return V;
	};
	auto Items = [T]() -> TSharedRef<SWidget>
	{
		const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Width).InnerSlotPadding(FVector2D(10, 10));
		for (auto I = T->Town.items.rbegin(); I != T->Town.items.rend(); ++I)
		{
			const int32 Id = I->id;
			Row->AddSlot()[SNew(SBox).WidthOverride(168).HeightOverride(186)[SNew(SPress).Frame(TEXT("kart")).Padding(FMargin(10)).Tip([Id]() -> TSharedRef<SWidget> { return ItemTip(Id); }).OnPress_Lambda([Id] { pages::Go(FString::Printf(TEXT("esya:%d"), Id)); })
			[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ItemIcon(*I, 98)] + SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[Lines(Say(I->name), 148, Bold(17))] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(I->person >= 0 ? TEXT("given away") : I->building >= 0 ? TEXT("in use") : TEXT("on the shelf"), Text(15), Soft)]]]];
		}
		if (T->Town.items.empty()) return Lines(TEXT("Nothing here from your own hands yet. The first piece always comes out a little crooked, and later you miss that."), Width - 40, Slant(21), Soft);
		return Row;
	};
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center).Visibility(EVisibility::SelfHitTestInvisible)
	[
		Framed(SNew(SPlate).Padding(FMargin(44, 32, 34, 36))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(TEXT("si_ambar"), 60)]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(14, 0)[Words(TEXT("Storehouse"), look::Title(38))]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0)[SNew(SPress).Frame(TEXT("kart")).Padding(FMargin(20, 9)).Sound(TEXT("sec")).Chosen_Lambda([] { return !Things; }).OnPress_Lambda([] { Things = false; })[Words(TEXT("Goods"), Bold(19))]]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 24, 0)[SNew(SPress).Frame(TEXT("kart")).Padding(FMargin(20, 9)).Sound(TEXT("sec")).Chosen_Lambda([] { return Things; }).OnPress_Lambda([] { Things = true; })[Words(TEXT("Pieces"), Bold(19))]]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBox).WidthOverride(Width + 24).HeightOverride(560)
				[Scroll(SNew(SLive).Every(.5f).Sign([T] { uint32 H = Mark(Things, T->Town.items.size()); if (!Things) for (float N : T->Town.store) H = Mark(H, int(N)); return H; }).Make([Goods, Items] { return Things ? Items() : Goods(); }))]
			]
		])
	];
}

// ---------------------------------------------------------------- barter
/** A beam that leans to the heavier side. */
class SBeam : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SBeam) {}
		SLATE_ATTRIBUTE(float, Lean)                        // -1 to 1, right side down
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { Lean = A._Lean; SetCanTick(true); SetVisibility(EVisibility::HitTestInvisible); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(560, 96); }
	virtual void Tick(const FGeometry&, const double, const float Dt) override { const float L = Lean.Get(0); if (Now.Rests(L)) return; Now.To(L, Dt, 60, 6); Invalidate(EInvalidateWidgetReason::Paint); }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const FVector2f S = G.GetLocalSize(), M(S.X / 2, 40);
		const FLinearColor All = Style.GetColorAndOpacityTint();
		const float A = Now.X * .13f, R = S.X / 2 - 24;
		const FVector2f D(FMath::Cos(A) * R, FMath::Sin(A) * R);
		auto Line = [&](FVector2f P, FVector2f Q, float W, uint32 C) { FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), TArray<FVector2f>{ P, Q }, ESlateDrawEffect::None, Rgb(C) * All, true, W); };
		Line(M, FVector2f(M.X, S.Y), 9, 0x8A5230); Line(M - D, M + D, 9, 0x8A5230); Line(M - D - FVector2f(0, 1.5f), M + D - FVector2f(0, 1.5f), 5, 0xC08E66);
		for (const float X : { -1.f, 1.f }) { const FVector2f E = M + D * X; Line(E, FVector2f(E.X - 26, S.Y), 2, 0x8A5230); Line(E, FVector2f(E.X + 26, S.Y), 2, 0x8A5230); }
		FSlateDrawElement::MakeBox(Out, Layer + 1, G.ToPaintGeometry(FVector2f(44, 44), FSlateLayoutTransform(M - 22)), &Frame("yuvarlak").Brush, ESlateDrawEffect::None, All);
		return Layer + 1;
	}
private:
	TAttribute<float> Lean;
	FSpring Now;
};
static TMap<int32, int32> Gives, Takes;                    // what lies on the two pans, by good
static bool bShook = false;                                // a trade was just made
static bool Wanted(int32 Good) { return Algo::AnyOf(Town()->Town.visitor.wants, [Good](const nefes::Amount& A) { return A.good == Good; }); }
/** The same count as in Town::barter: what the guest came for weighs half as much again. */
static float Worth(const TMap<int32, int32>& P, bool bOurs) { float S = 0; for (const auto& [G, N] : P) S += Town()->Defs.goods[G].value * N * (bOurs && Wanted(G) ? 1.5f : 1); return S; }
TSharedRef<SWidget> pages::Trade()
{
	UNefesTown* T = Town();
	if (!T->Town.visitor.here) return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[Framed(SNew(SPlate).Padding(FMargin(50, 40))[Lines(TEXT("Nobody today. The Landing is empty and the gulls are busy."), 420, Slant(23), Soft)])];
	Gives.Reset(); Takes.Reset();
	const bool bDone = bShook; bShook = false;
	static constexpr float Side = 330;
	auto Pan = [](TMap<int32, int32>& P, const TCHAR* Empty) -> TSharedRef<SWidget>
	{
		TMap<int32, int32>* Q = &P;
		return SNew(SBox).WidthOverride(Side).HeightOverride(140)[SNew(SPlate).Frame(TEXT("oyuk")).Padding(FMargin(14, 10))[SNew(SLive).Every(.03f).Sign([Q] { uint32 H = 1; for (const auto& [G, N] : *Q) H = Mark(H, G, N); return H; }).Make([Q, Empty]() -> TSharedRef<SWidget>
		{
			if (Q->IsEmpty()) return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[Lines(Empty, Side - 50, Slant(18), Soft)];
			const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Side - 28).InnerSlotPadding(FVector2D(4, 4));
			for (const auto& [G, N] : *Q) Row->AddSlot()[SNew(SPress).Sound(TEXT("geri")).Padding(FMargin(2)).OnPress_Lambda([Q, G] { if (--(*Q)[G] <= 0) Q->Remove(G); })[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[GoodIcon(G, 48)] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom).Padding(1, 0, 6, 0)[Words(FString::FromInt(N), Bold(19))]]];
			return Row;
		})]];
	};
	auto Shelf = [T](const std::vector<nefes::Amount>& All, TMap<int32, int32>& To, bool bHis) -> TSharedRef<SWidget>
	{
		const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Side + 20).InnerSlotPadding(FVector2D(6, 6));
		TMap<int32, int32>* Q = &To;
		for (const nefes::Amount& A : All)
			Row->AddSlot()[SNew(SBox).WidthOverride(78).HeightOverride(86)[SNew(SPress).Frame(TEXT("kart")).Sound(TEXT("koy")).Padding(FMargin(6, 5)).Chosen(!bHis && Wanted(A.good)).Tip(TextTip(Say(Town()->Defs.goods[A.good].name), !bHis && Wanted(A.good) ? FString(TEXT("Just what our guest came for. It counts half as much again.")) : FString()))
				.OnPress_Lambda([T, Q, A, bHis] { int32& N = Q->FindOrAdd(A.good); if (float(N) + 1 <= (bHis ? A.n : T->Town.store[A.good])) ++N; else { if (!N) Q->Remove(A.good); Sound(TEXT("yok"), .5f); } })
				[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[GoodIcon(A.good, 48)] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(Count(bHis ? A.n : T->Town.store[A.good]), Bold(16))]]]];
		return Row;
	};
	// What he looks for comes first, then whatever we have plenty of.
	std::vector<nefes::Amount> Ours = T->Town.visitor.wants, Rest;
	for (size_t G = 0; G < T->Town.store.size(); ++G) if (T->Town.store[G] >= 1 && Algo::NoneOf(Ours, [G](const nefes::Amount& A) { return A.good == int(G); })) Rest.push_back({ int(G), T->Town.store[G] });
	std::sort(Rest.begin(), Rest.end(), [](const nefes::Amount& A, const nefes::Amount& B) { return A.n > B.n; });
	for (const nefes::Amount& A : Rest) if (Ours.size() < 12) Ours.push_back(A);
	auto Column = [&](const FString& Name, TSharedRef<SWidget> Pan_, TSharedRef<SWidget> Shelf_) { return SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Pan_] + SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 6)[Words(Name, Bold(18), Soft)] + SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(190).WidthOverride(Side + 40)[Scroll(Shelf_)]]; };
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		Framed(SNew(SPlate).Padding(FMargin(48, 32, 40, 36))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Words(Say(T->Town.visitor.name), look::Title(34))]
			+ SVerticalBox::Slot().AutoHeight()[Lines(Say(T->Town.visitor.text), 740, Slant(20), Soft)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 6, 0, 0)[SNew(SBeam).Lean_Lambda([] { const float A = Worth(Takes, false), B = Worth(Gives, true); return A + B <= 0 ? 0.f : FMath::Clamp((B - A) / FMath::Max(4.f, FMath::Max(A, B)) * 1.6f, -1.f, 1.f); })]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[Column(TEXT("Brought along"), Pan(Takes, bDone ? TEXT("Done, and both sides look pleased. Anything else?") : TEXT("What catches your eye?")), Shelf(T->Town.visitor.brings, Takes, true))]
				+ SHorizontalBox::Slot().AutoWidth().Padding(24, 0, 0, 0)[Column(TEXT("From our shelves"), Pan(Gives, TEXT("What do we give for it?")), Shelf(Ours, Gives, false))]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 16, 0, 0)[TextButton(TEXT("Shake on it"), FSimpleDelegate::CreateLambda([T]
			{
				std::vector<nefes::Amount> A, B;
				for (const auto& [G, N] : Gives) A.push_back({ G, float(N) });
				for (const auto& [G, N] : Takes) B.push_back({ G, float(N) });
				if (pages::Do(T->Town.barter(A, B))) bShook = true, pages::Go(T->Town.visitor.here ? TEXT("takas:yine") : TEXT("kapat"));
			}), TEXT("bakir"), TAttribute<bool>::CreateLambda([] { return !Takes.IsEmpty() && !Gives.IsEmpty(); }), 23)]
		])
	];
}

// ---------------------------------------------------------------- letters
/** The letter of the lesson that is waiting now, or that of the Night while the kettle is on. */
static bool Waits(const nefes::Letter& L)
{
	const UNefesTown* T = Town();
	const nefes::Lesson Now = nefes::storyLesson(T->Town);
	return (Now.stage == 1 && L.title == T->Defs.file("lessons")["lessons"][T->Defs.callings[Now.calling].id]["title"].str()) || (Now.stage == 4 && &L == &T->Town.letters.back());
}
TSharedRef<SWidget> pages::Letter(const FString& With)
{
	UNefesTown* T = Town();
	const int32 N = int32(T->Town.letters.size());
	if (!N) return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[Framed(SNew(SPlate).Padding(FMargin(50, 40))[Lines(TEXT("There's a leaf in the mailbox, and a ladybug."), 420, Slant(23), Soft)])];
	const int32 I = With.IsEmpty() ? N - 1 : FMath::Clamp(FCString::Atoi(*With), 0, N - 1);
	const nefes::Letter& L = T->Town.letters[I];
	FString Body = Say(L.text);
	const std::vector<nefes::Amount> Goods = TakeGoods(Body);
	Sound(TEXT("muhur"));
	auto Turn = [I, N](int32 By, const TCHAR* Name) -> TSharedRef<SWidget>
	{
		const int32 To = I + By;
		if (To < 0 || To >= N) return SNew(SBox).WidthOverride(130);
		return SNew(SPress).Padding(FMargin(14, 7)).Sound(nullptr).OnPress_Lambda([To] { pages::Go(FString::Printf(TEXT("mektup:%d"), To)); })[Words(Name, Bold(18), Soft)];
	};
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SAppear).From(FVector2f(0, -10)).Small(.12f)
		[
			Framed(SNew(SPlate).Padding(FMargin(64, 50, 64, 34))
			[
				SNew(SBox).WidthOverride(560).MinDesiredHeight(330)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Words(Tr(TEXT("Day {0}"), L.day + 1), Text(17), Soft)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 12)[Lines(Say(L.title), 560, look::Title(36))]
					+ SVerticalBox::Slot().AutoHeight()[SNew(SAppear).Delay(.25f).From(FVector2f(0, 10))[Lines(Body, 560, Text(22))]]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, Goods.empty() ? 0 : 18, 0, 0)[Goods.empty() ? SNullWidget::NullWidget : Amounts(Goods, 34)]
					+ SVerticalBox::Slot().FillHeight(1).VAlign(VAlign_Bottom).Padding(0, 26, 0, 0)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()[Turn(-1, TEXT("‹ Earlier"))]
						+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Center)
						[
							// Whoever writes that he waits at the hearth can be visited from here.
							Waits(L) ? TextButton(Say(T->Defs.file("lessons")["now"]["go"].str()), FSimpleDelegate::CreateLambda([] { pages::Go(TEXT("kapat")); pages::Come(); }), TEXT("bakir"), true, 20, TEXT("kagit"))
							: TextButton(TEXT("Fold it up"), FSimpleDelegate::CreateLambda([] { pages::Go(TEXT("kapat")); }), TEXT("dugme"), true, 20, TEXT("kagit"))
						]
						+ SHorizontalBox::Slot().AutoWidth()[Turn(1, TEXT("Later ›"))]
					]
				]
			])
		]
	];
}
