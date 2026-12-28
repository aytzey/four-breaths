#include <algorithm>
#include "Framework/Application/SlateApplication.h"
#include "Core/Because.h"
#include "Core/Calling.h"
#include "Core/Goods.h"
#include "Core/Story.h"
#include "Core/Tongue.h"
#include "Core/Work.h"
#include "Game/NefesTown.h"
#include "Rendering/DrawElements.h"
#include "UI/NefesLedger.h"
#include "Algo/AnyOf.h"
#include "Algo/Count.h"
#include "UI/NefesPages.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

/** The Tally (how long wood and food last, docs/SURVIVAL.md) and the strip that answers "why?". Texts: data/count.json. */
using namespace look;

static const nefes::Json& Told() { return Town()->Defs.file("count"); }
static FString Said(const std::string& S, int32 N) { return Say(S).Replace(TEXT("{n}"), *FString::FromInt(N)); }

/** What the core says as lines of the strip: the parts of a number, each with the story behind it, or (`bStory`) one story. */
static TArray<pages::FLink> Links(const nefes::Town& T, const std::vector<nefes::Part>& Parts, bool bStory)
{
	TArray<pages::FLink> Out;
	for (const nefes::Part& P : Parts)
	{
		pages::FLink L; L.Text = Say(P.text); L.Would = Say(P.would); L.At = FVector2f(P.x, P.y);
		if (!bStory) L.Much = P.much, L.Chain = Links(T, nefes::chainOf(T, P.cause), true);
		else if (const nefes::Cause* C = nefes::causeAt(T, P.cause))
		{
			L.bOurs = C->ours;
			if (const auto& Way = Told()["leads"][C->key].list; Way.size() == 2) L.Page = Say(Way[0].str()), L.Label = Say(Way[1].str());
		}
		Out.Add(MoveTemp(L));
	}
	return Out;
}

// ---------------------------------------------------------------- made up
/** Numbers to look at the page with, in a calm town too: "sayim:ornek" on a tape. */
static nefes::Reckoning Imagine(const nefes::Customs& C)
{
	nefes::Reckoning R;
	R.until = 26; R.sees = R.until + 7;
	const float Eats[3] = { 1, .78f, .60f }, Burns[3] = { 1, .66f, .42f };
	float Food = 23, Fuel = 17;
	for (int32 D = 0; D <= R.until + 6; ++D)
	{
		R.food.push_back(FMath::Max(0.f, Food)); R.fuel.push_back(FMath::Max(0.f, Fuel));
		if (Food > 0) R.foodDays = D + 1;
		if (Fuel > 0) R.fuelNights = D + 1;
		Food -= Eats[C.ration]; Fuel -= Burns[C.hearths] * (.65f + .75f * FMath::Exp(-FMath::Square((D - 12) / 7.f)));
	}
	return R;
}
/** The story of the causes a text names: "cough>smoky>wood_wet", or from one key on along the first each can come from. Written down in a town beside the real one; of whom and where: whoever has the longest name, so that one sees whether it fits. */
static TArray<pages::FLink> Imagine(const FString& Keys)
{
	nefes::Town T = Town()->Town;
	T.causes.clear();
	nefes::Cause C;
	size_t Long = 0;
	for (const nefes::Person& P : T.people) if (P.name.size() > Long) Long = P.name.size(), C.person = P.id;
	Long = 0;
	for (const nefes::Building& B : T.buildings) if (T.def(B).name.size() > Long) Long = T.def(B).name.size(), C.building = B.id, C.x = B.x + 1.5f, C.y = B.y + 1.5f;
	C.good = int(T.defs->good("arpa")); C.much = 12;
	TArray<FString> All;
	Keys.ParseIntoArray(All, TEXT(">"));
	if (All.Num() == 1)
		for (int32 I = 0; I < All.Num() && All.Num() < 15; ++I)
			for (const nefes::Json& J : T.defs->file("causes")["causes"].list) if (Say(J["key"].str()) == All[I] && !J["from"].list.empty()) { All.Add(Say(J["from"].list[0].str())); break; }
	for (int32 I = All.Num() - 1; I >= 0; --I) C.key = TCHAR_TO_UTF8(*All[I]), C.because = nefes::because(T, C);
	return Links(T, nefes::chainOf(T, C.because), true);
}

// ---------------------------------------------------------------- why?
static FString Head;
static TArray<pages::FLink> Asked;
static FVector2f Beside;                                   // of the whole screen, 0 to 1
static int32 First = 4;                                    // so many sentences at once
static int32 Times = 0;                                    // counts the questions, 0: none is open
FVector2f pages::Lit(-1, -1);

void pages::Why(const FString& H, const TArray<FLink>& L, FVector2D At)
{
	if (L.IsEmpty()) return;
	const FGeometry G = FSlateApplication::Get().GetGameViewport() ? FSlateApplication::Get().GetGameViewport()->GetCachedGeometry() : FGeometry();
	Head = H; Asked = L; Beside = FVector2f(G.AbsoluteToLocal(At) / FVector2D(FMath::Max(1.f, G.GetLocalSize().X), FMath::Max(1.f, G.GetLocalSize().Y)));
	static int32 N = 0;
	Times = ++N; First = 4;
	Sound(TEXT("kagit"));
}
bool pages::Asking() { return Times > 0; }
void pages::EndWhy() { Times = 0; Lit = FVector2f(-1, -1); }

void pages::Why(const FString& H, const std::vector<nefes::Part>& Parts, FVector2D At) { Why(H, Links(Town()->Town, Parts, false), At); }
void pages::Story(const FString& H, int32 Cause, FVector2D At) { Why(H, Links(Town()->Town, Town()->Town.chain(Cause), true), At); }
void pages::WhyOf(const FString& Keys)
{
	const FGeometry G = FSlateApplication::Get().GetGameViewport() ? FSlateApplication::Get().GetGameViewport()->GetCachedGeometry() : FGeometry();
	FString Which = Keys, N;
	Keys.Split(TEXT("="), &Which, &N);
	Why(TEXT("Why?"), Imagine(Which), G.LocalToAbsolute(G.GetLocalSize() * FVector2D(.42, .3)));
	if (!N.IsEmpty()) First = FMath::Max(1, FCString::Atoi(*N));
}

/** A thread of ink that runs down along the sentences, with a knot at each. */
class SThread : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SThread) : _First(false), _Last(false) {}
		SLATE_ARGUMENT(bool, First)
		SLATE_ARGUMENT(bool, Last)
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { bFirst = A._First; bLast = A._Last; SetVisibility(EVisibility::HitTestInvisible); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(26, 10); }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const FLinearColor C = (bLast ? Copper : Ink).CopyWithNewOpacity(.8f) * Style.GetColorAndOpacityTint();
		const float H = G.GetLocalSize().Y, Knot = 17;
		TArray<FVector2f> P;
		for (float Y = bFirst ? Knot : 0; Y <= (bLast ? Knot : H); Y += 4) P.Emplace(9 + FMath::Sin(Y * .09f) * 1.6f, Y);
		if (P.Num() > 1) FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), MoveTemp(P), ESlateDrawEffect::None, Ink.CopyWithNewOpacity(.45f) * Style.GetColorAndOpacityTint(), true, 1.8f);
		FSlateDrawElement::MakeBox(Out, Layer + 1, G.ToPaintGeometry(FVector2f(9, 9), FSlateLayoutTransform(FVector2f(4.5f, Knot - 4.5f))), Disc(), ESlateDrawEffect::None, C);
		return Layer + 1;
	}
private:
	bool bFirst = false, bLast = false;
};
/** A stroke of a dry brush, as long as a part is large. */
class SStroke : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SStroke) : _Much(1), _Color(Copper) {}
		SLATE_ARGUMENT(float, Much)
		SLATE_ARGUMENT(FLinearColor, Color)              // blue: it weighs the other way
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { Much = A._Much; Color = A._Color; SetCanTick(true); SetVisibility(EVisibility::HitTestInvisible); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(100, 14); }
	virtual void Tick(const FGeometry&, const double, const float Dt) override { if (Now < 1) { Now = FMath::Min(1.f, Now + Dt * 2.6f); Invalidate(EInvalidateWidgetReason::Paint); } }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const float Long = FMath::Max(6.f, (G.GetLocalSize().X - 6) * Much * FMath::InterpEaseOut(0.f, 1.f, Now, 2.5f));
		for (int32 K = 0; K < 4; ++K)
		{
			TArray<FVector2f> P;
			for (int32 I = 0; I <= 8; ++I) P.Emplace(3 + Long * (I / 8.f) * (1 - .035f * (K * 7 % 4)), 3.4f + K * 2.3f + FMath::Sin(I * 1.3f + K) * .6f);
			FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), MoveTemp(P), ESlateDrawEffect::None, Mix(Color, Ink, .25f).CopyWithNewOpacity(.55f + .08f * K) * Style.GetColorAndOpacityTint(), true, 3);
		}
		return Layer;
	}
private:
	float Much = 1, Now = 0;
	FLinearColor Color;
};

/** A line that belongs to a place of the valley. */
class SPlaced : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPlaced) {}
		SLATE_ARGUMENT(FVector2f, At)
		SLATE_ARGUMENT(TFunction<void()>, Press)
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()
	void Construct(const FArguments& A)
	{
		At = A._At; Press = A._Press;
		ChildSlot[SNew(SOverlay)
			+ SOverlay::Slot().Padding(-6, 0)[SNew(SImage).Image(Soft_(6)).Visibility(EVisibility::HitTestInvisible).ColorAndOpacity_Lambda([this] { return FSlateColor(Copper.CopyWithNewOpacity(IsHovered() ? .14f : 0)); })]
			+ SOverlay::Slot()[A._Content.Widget]];
	}
	virtual void OnMouseEnter(const FGeometry& G, const FPointerEvent& E) override { SCompoundWidget::OnMouseEnter(G, E); pages::Lit = At; }
	virtual void OnMouseLeave(const FPointerEvent& E) override { SCompoundWidget::OnMouseLeave(E); pages::Lit = FVector2f(-1, -1); }
	virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& E) override { if (E.GetEffectingButton() == EKeys::LeftMouseButton) { Sound(TEXT("tik")); const TFunction<void()> P = Press; P(); } return FReply::Handled(); }
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override { return FCursorReply::Cursor(EMouseCursor::Hand); }
private:
	FVector2f At = FVector2f(-1, -1);
	TFunction<void()> Press;
};
class SWhy : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SWhy) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&)
	{
		bChain = !Asked.ContainsByPredicate([](const pages::FLink& L) { return L.Much != 0; });
		ChildSlot[SNew(SPlate).Padding(FMargin(26, 18, 26, 20))[SAssignNew(Inside, SBox)]];
		Lay();
	}
private:
	static void To(FVector2f At) { if (At.X < 0) return; pages::EndWhy(); if (!pages::Open.IsEmpty()) pages::Go(TEXT("kapat")); pages::See(At.X, At.Y); }
	void Lay()
	{
		Rows.Reset();
		Wide = Shows > 8 ? 660 : 430;                      // a long story in short lines would be higher than the screen
		Inside->SetWidthOverride(Wide);
		const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 8)[Lines(Head, Wide, look::Title(28))];
		if (bChain) Chain(*V, Asked);
		else
		{
			float Most = .01f;
			for (const pages::FLink& L : Asked) Most = FMath::Max(Most, FMath::Abs(L.Much));
			for (int32 I = 0; I < Asked.Num(); ++I)
			{
				const pages::FLink& L = Asked[I];
				V->AddSlot().AutoHeight().Padding(0, 5)[SNew(SPlaced).At(L.At).Press([this, I] { if (Asked[I].Chain.IsEmpty()) return To(Asked[I].At); Open = Open == I ? -1 : I; Shows = 4; Later(); })
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Lines(L.Text, Wide - 10, Text(20))]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 1, 0, 3)[SNew(SStroke).Much(FMath::Abs(L.Much) / Most).Color(L.Much < 0 ? Rgb(0x4E86A0) : Copper)]
				]];
				if (Open == I) { const TSharedRef<SVerticalBox> Under = SNew(SVerticalBox); Chain(*Under, L.Chain); V->AddSlot().AutoHeight().Padding(14, 2, 0, 8)[Under]; }
			}
		}
		Inside->SetContent(V);
	}
	/** Four sentences, four more each time one asks further; at the end what would have helped: at the link the mouse is on, else at the first that was in the Keeper's hands. */
	void Chain(SVerticalBox& V, const TArray<pages::FLink>& All)
	{
		const int32 N = FMath::Min(Shows, All.Num());
		int32 Ours = All.IndexOfByPredicate([](const pages::FLink& L) { return L.bOurs; });
		if (Ours < 0) Ours = 0;
		for (int32 I = 0; I < N; ++I)
		{
			const pages::FLink& L = All[I];
			const TSharedRef<SPlaced> Line = SNew(SPlaced).At(L.At).Press([At = L.At] { To(At); })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[SNew(SThread).First(I == 0).Last(I == All.Num() - 1)]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 4, 0, 5)[Lines(L.Text, Wide - 50, I == 0 ? Bold(20) : Text(20))]
			];
			Rows.Add(Line);
			V.AddSlot().AutoHeight()[SNew(SAppear).Delay(FMath::Max(0, I - Shows + 4) * .09f).From(FVector2f(0, -8))[Line]];
		}
		if (N < All.Num()) V.AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(18, 0, 0, 2)[SNew(SPress).Padding(FMargin(8, 3)).OnPress_Lambda([this] { Shows += 4; Later(); })[Words(Say(Told()["why"]["more"].str()), Slant(20), Copper)]];
		const TSharedRef<STextBlock> Would = Lines(FString(), Wide - 46, Slant(20), Ink);
		Would->SetText(TAttribute<FText>::CreateLambda([this, All, Ours, First = Rows.Num() - N]
		{
			for (int32 I = First; I < Rows.Num(); ++I) if (Rows[I]->IsHovered()) return FText::FromString(Tr(All[I - First].Would).Replace(TEXT("'"), TEXT("’")));
			return FText::FromString(Tr(All[Ours].Would).Replace(TEXT("'"), TEXT("’")));
		}));
		// Room for two lines, so that nothing jumps under the mouse.
		V.AddSlot().AutoHeight().Padding(24, 10, 0, 0)[Words(Say(Told()["why"]["would"].str()), Text(16), Soft)];
		V.AddSlot().AutoHeight().Padding(24, 0, 0, 0)[SNew(SBox).MinDesiredHeight(50)[Would]];
		if (const pages::FLink& L = All[Ours]; !L.Page.IsEmpty() && !(L.Page.StartsWith(pages::Open) && !pages::Open.IsEmpty())) V.AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(22, 6, 0, 2)[TextButton(L.Label, FSimpleDelegate::CreateLambda([Page = L.Page] { pages::EndWhy(); pages::Go(Page); }), TEXT("dugme"), true, 19)];
	}
	/** Not from inside a click: the line that was clicked goes away with the old strip. */
	void Later() { RegisterActiveTimer(0, FWidgetActiveTimerDelegate::CreateLambda([this](double, float) { Lay(); return EActiveTimerReturnType::Stop; })); }
	TSharedPtr<SBox> Inside;
	int32 Open = -1;                                       // the part whose causes are unfolded
	int32 Shows = First;
	float Wide = 430;
	bool bChain = false;
	TArray<TSharedRef<SPlaced>> Rows;                      // the sentences, for what the mouse is on
};
TSharedRef<SWidget> pages::Whys()
{
	return SNew(SLive).Every(0).Sign([] { return uint32(Times); }).Make([]() -> TSharedRef<SWidget>
	{
		if (!Times) return SNullWidget::NullWidget;
		// Beside what was asked about, above or below it so that it stays in sight, and never over the edge of the screen, however long it gets.
		const TSharedRef<SBox> Strip = SNew(SBox)[SNew(SWhy)];
		const TSharedRef<SConstraintCanvas> Room = SNew(SConstraintCanvas);
		Room->AddSlot().AutoSize(true).Alignment(FVector2D::ZeroVector).Offset(TAttribute<FMargin>::CreateLambda([Weak = TWeakPtr<SConstraintCanvas>(Room), Strip]
		{
			const TSharedPtr<SConstraintCanvas> R = Weak.Pin();
			const FVector2f S = R ? FVector2f(R->GetCachedGeometry().GetLocalSize()) : FVector2f(1920, 1080), Size(Strip->GetDesiredSize()), P = Beside * S;
			return FMargin(FMath::Clamp(Beside.X < .62f ? P.X + 30 : P.X - 30 - Size.X, 12.f, FMath::Max(12.f, S.X - Size.X - 12)), FMath::Clamp(Beside.Y > .5f ? P.Y - 30 - Size.Y : P.Y + 30, 12.f, FMath::Max(12.f, S.Y - Size.Y - 12)), 0, 0);
		}))[SNew(SAppear).From(FVector2f(Beside.X < .62f ? -26 : 26, 0))[Strip]];
		return SNew(SOverlay)
			+ SOverlay::Slot()[SNew(SImage).Image(Soft_(6)).ColorAndOpacity(FLinearColor::Transparent).OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { EndWhy(); return FReply::Handled(); })]
			+ SOverlay::Slot()[Room];
	});
}

// ---------------------------------------------------------------- the Tally
class SCount : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SCount) : _Made(false) {}
		SLATE_ARGUMENT(bool, Made)                         // the made-up numbers
	SLATE_END_ARGS()
	void Construct(const FArguments& A)
	{
		bMade = A._Made;
		if (!bMade) Now = Town()->Town.decided.empty() ? Town()->Town.customs : Town()->Town.decided.back().to;
		Holds = Now;
		const nefes::Reckoning R = Reckon();
		auto Choice = [this](const char* Which, int& Of)
		{
			const nefes::Json& J = Told()[Which];
			TArray<FString> Names;
			for (const nefes::Json& S : J["steps"].list) Names.Add(Say(S["name"].str()));
			const TSharedRef<STextBlock> Text_ = Words(Say(J["steps"].list[size_t(Of)]["text"].str()), Slant(19), Soft);
			return SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Words(Say(J["name"].str()), Bold(22))]
				+ SVerticalBox::Slot().AutoHeight()[SNew(SNotches).Names(Names).At(Of).Moved([this, &J, &Of, Text_](int32 I) { Of = I; Text_->SetText(FText::FromString(Say(J["steps"].list[size_t(I)]["text"].str()))); Again(); })]
				+ SVerticalBox::Slot().AutoHeight()[Text_];
		};
		ChildSlot
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SAssignNew(Sum, STextBlock).Font(look::Title(34)).ColorAndOpacity(Ink)]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)[SAssignNew(Piles, SPiles).Piles(Of(R)).Until(R.until).Thread(Say(Told()["thread"].str())).High(440)
				.Press([this](int32 I, FVector2D At)
				{
					const char* const Id = I == 2 ? "water" : I ? "food" : "fuel";
					const FString H = Say(Told()["why"][Id].str());
					if (!bMade) { const nefes::Reckoning R = Reckon(); return pages::Why(H, I == 2 ? R.whyWater : I ? R.whyFood : R.whyFuel, At); }
					TArray<pages::FLink> All;
					for (const nefes::Json& J : Told()["made_up"][Id].list) { pages::FLink L; L.Text = Say(J["text"].str()); L.Much = J["much"].num(); if (J.has("cause")) L.Chain = Imagine(Say(J["cause"].str())); if (!L.Chain.IsEmpty()) L.At = L.Chain[0].At; All.Add(MoveTemp(L)); }
					pages::Why(H, All, At);
				})]
			+ SVerticalBox::Slot().AutoHeight().Padding(6, 16, 6, 0)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1).Padding(0, 0, 40, 0)[Choice("hearths", Now.hearths)]
				+ SHorizontalBox::Slot().FillWidth(1)[Choice("ration", Now.ration)]
			]
			// Trying out costs nothing; only this makes an order of it. Until something is tried out, what helps most now stands in its place: the same as at the lower edge of the valley.
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14, 0, 0)
			[
				SNew(SBox).HeightOverride(48).VAlign(VAlign_Center)
				[
					SNew(SLive).Every(.1f).Sign([this] { return Mark(Now == Holds, bMade ? std::string() : nefes::storyAdvice(Town()->Town).text); }).Make([this]() -> TSharedRef<SWidget>
					{
						if (!(Now == Holds)) return TextButton(Say(Told()["decide"].str()), FSimpleDelegate::CreateLambda([this] { if (bMade || pages::Do(Town()->Town.decide(Now))) Holds = Now, Sound(TEXT("muhur")); }));
						const nefes::Advice A = bMade ? nefes::Advice() : nefes::storyAdvice(Town()->Town);
						if (A.open.empty() || A.open == "sayim") return Words(Say(A.text), Slant(22));
						return SNew(SPress).Padding(FMargin(12, 5)).OnPress_Lambda([To = Say(A.open)] { pages::Go(To); })
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Words(Say(A.text), Slant(22))]
							+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14, 0, 0, 4)[Words(TEXT("›"), look::Title(28), Copper)]
						];
					})
				]
			]
		];
		Again();
	}
private:
	static TArray<SPiles::FPile> Of(const nefes::Reckoning& R)
	{
		TArray<SPiles::FPile> Out;
		auto Add = [&](const char* Id, const FLinearColor& C, const std::vector<float>& Left, float Lasts)
		{
			const nefes::Json& J = Told()["piles"][Id];
			Out.Add({ Say(J["name"].str()), Say(J["unit"].str()), C, Left, Picture(TEXT("mal_") + Say(J["good"].str())), Lasts, R.sees });
		};
		Add("fuel", Rgb(0x8A5A34), R.fuel, R.fuelNights); Add("food", Rgb(0xC08A2E), R.food, R.foodDays);
		if (!R.water.empty() && R.waterDays < R.until) Add("water", Rgb(0x4E86A0), R.water, R.waterDays);
		return Out;
	}
	/** As things are ordered it is the count of the last hour, the one the bar shows; only what is tried out is counted here. */
	nefes::Reckoning Reckon() const { const nefes::Town& T = Town()->Town; return bMade ? Imagine(Now) : Now == T.customs ? T.reckoning : T.count(Now); }
	/** One sentence says how it stands. */
	void Again()
	{
		const nefes::Reckoning R = Reckon();
		Piles->Set(Of(R), R.until);
		const bool bNone = R.fuel.empty() && R.food.empty();
		Piles->SetVisibility(bNone ? EVisibility::Hidden : EVisibility::Visible);
		if (bNone) { Sum->SetText(FText::FromString(Say(Told()["nobody"].str()))); return; }
		const int32 Wood = R.until - FMath::FloorToInt32(R.fuelNights), Food = R.until - FMath::FloorToInt32(R.foodDays), Water = R.water.empty() ? 0 : R.until - FMath::FloorToInt32(R.waterDays);
		const nefes::Json& S = Told()["short"];
		Sum->SetText(FText::FromString(Wood > 0 && Food > 0 ? Say(S["both"].str()) : Wood > 0 ? Said(S[Wood == 1 ? "fuel1" : "fuel"].str(), Wood) : Food > 0 ? Said(S[Food == 1 ? "food1" : "food"].str(), Food) : Water > 0 ? Said(S[Water == 1 ? "water1" : "water"].str(), Water) : Say(Told()["enough"].str())));
		Sum->SetColorAndOpacity(Wood > 0 || Food > 0 || Water > 0 ? Rgb(0x9A2E26) : Mix(Leaf, Ink, .35f));
	}
	nefes::Customs Now, Holds;                             // what the page tries out, and what is ordered
	bool bMade = false;
	TSharedPtr<SPiles> Piles;
	TSharedPtr<STextBlock> Sum;
};
FString pages::Beds(bool bShort)
{
	const nefes::Town& T = Town()->Town;
	const nefes::Json& J = Told()["beds"];
	int32 Without = 0, Smallest = MAX_int32, Free = 0, Roomiest = 0;
	for (const nefes::Household& H : T.households) if (const nefes::Building* B = T.building(H.home); !H.members.empty() && (!B || !B->done)) ++Without, Smallest = FMath::Min(Smallest, int32(H.members.size()));
	for (const nefes::Building& B : T.buildings)
	{
		if (!B.done || T.def(B).kind != "ev") continue;
		const int32 Room = FMath::Max(0, T.def(B).beds - int32(Algo::CountIf(T.people, [&](const nefes::Person& P) { return P.home == B.id; })));
		Free += Room; Roomiest = FMath::Max(Roomiest, Room);
	}
	if (!Without) return Free ? Said(J[Free == 1 ? "free1" : "free"].str(), Free) : FString();
	const FString Homeless = Said(J[Without == 1 ? "one" : "many"].str(), Without);
	if (bShort) return Homeless;
	// A family is never split: it moves in where one house has beds for all of them.
	return Homeless + TEXT(" ") + (!Free ? Say(J["full"].str()) : Said(J[Free == 1 ? "free1" : Roomiest < Smallest ? "apart" : "free"].str(), Free));
}
/** What is wrong with somebody: 0 ill, 1 cold, 2 hungry, 3 thirsty (count.json: ails). */
static bool Laid(const nefes::Person& P) { return P.body.strength < .3f; }      // nobody sends them anywhere (Core/Work.cpp: appoint)
static bool Ails(const nefes::Person& P, int32 What)
{
	const nefes::Body& B = P.body;
	if (What) return (What == 1 ? B.warm : What == 2 ? B.fed : B.watered) < .35f;
	return Laid(P) || Algo::AnyOf(TArray<nefes::Ill, TInlineAllocator<4>>{ nefes::Ill::Lung, nefes::Ill::Belly, nefes::Ill::Fever, nefes::Ill::Wound }, [&B](nefes::Ill I) { return B.ill[size_t(I)] > .4f; });
}
/** Loads of a good that still have to be brought to a building site. What is a crumb short holds nothing up (Core/Work.cpp: Crumb). */
static int32 Lacking(const nefes::Building& B, const nefes::Amount& A) { return FMath::CeilToInt32(A.n - nefes::lies(Town()->Town, B.id, A.good) - .05f); }
/** What those do whom nobody sent anywhere, by count.json: people, own. */
static int32 Own(nefes::Do What)
{
	switch (What)
	{
	case nefes::Do::Carry: return 0;
	case nefes::Do::Build: case nefes::Do::Repair: return 1;
	case nefes::Do::Fell: case nefes::Do::Split: return 2;
	case nefes::Do::Gather: case nefes::Do::Fish: return 3;
	case nefes::Do::Light: case nefes::Do::Watch: case nefes::Do::Feed: case nefes::Do::Quench: return 4;
	case nefes::Do::Draw: return 5;
	case nefes::Do::Nurse: return 6;
	case nefes::Do::None: case nefes::Do::Eat: case nefes::Do::Drink: case nefes::Do::Sleep: case nefes::Do::WarmUp: case nefes::Do::Talk: case nefes::Do::Play: return 8;
	default: return 7;
	}
}
static void Visit(int32 Id) { if (const nefes::Person* P = Town()->Town.person(Id)) { const FVector2f At(P->x, P->y); pages::Go(TEXT("kapat")); Town()->PickedPerson = Id; pages::See(At.X, At.Y); } }
/** How much calling is left in somebody, in words. */
static FString Left(const nefes::Person& P)
{
	const std::vector<nefes::Json>& J = Told()["people"]["left"].list;
	return Say(J[size_t(FMath::Clamp(int32(nefes::callingLeft(Town()->Town, P) * float(J.size())), 0, int32(J.size()) - 1))].str());
}
TSharedRef<SWidget> pages::Portrait(const nefes::Person& P)
{
	static constexpr EHorizontalAlignment Side[4] = { HAlign_Right, HAlign_Right, HAlign_Left, HAlign_Left };
	static constexpr EVerticalAlignment High[4] = { VAlign_Top, VAlign_Bottom, VAlign_Bottom, VAlign_Top };
	const nefes::Json& J = Told()["people"]["ails"];
	const TSharedRef<SOverlay> O = SNew(SOverlay) + SOverlay::Slot()[Face(P, 50)];
	// Whoever can call wears a ring of their element, as long as what is left in them for today.
	const bool bCalls = Town()->Town.winter && nefes::calls(P);
	if (bCalls) O->AddSlot().Padding(-4)[SNew(SGauge).Size(58).Thick(4).Color(Element(int32(nefes::breathOf(P)) % 4)).Track(Rgb(0x2A1C12, .55f)).Value_Lambda([Id = P.id] { const nefes::Person* Q = Town()->Town.person(Id); return Q ? nefes::callingLeft(Town()->Town, *Q) : 0.f; })];
	FString Why;
	for (int32 K = 0; K < 4; ++K)
	{
		if (!Ails(P, K)) continue;
		O->AddSlot().HAlign(Side[K]).VAlign(High[K]).Padding(-4)[SNew(SOverlay) + SOverlay::Slot()[SNew(SBox).WidthOverride(29).HeightOverride(29)[SNew(SImage).Image(Disc()).ColorAndOpacity(Rgb(0xFBF1DC))]] + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Icon(Say(J.list[size_t(K)]["icon"].str()), 24)]];
		Why += (Why.IsEmpty() ? TEXT("") : TEXT(", ")) + Say(J.list[size_t(K)]["tip"].str());
	}
	if (!Why.IsEmpty()) Why = Big(Why) + TEXT(".");
	return SNew(SPress).Grow(.1f).Sound(TEXT("sec")).Tip(TextTip(Say(P.name), !Why.IsEmpty() ? Why : bCalls ? Left(P) : Say(P.thought))).OnPress_Lambda([Id = P.id] { Visit(Id); })[O];
}
TSharedRef<SWidget> pages::Crew(int32 Place, int32 Shall, int32 Urgency, float Wide)
{
	UNefesTown* T = Town();
	const nefes::Json& J = Told();
	const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Wide - 40).InnerSlotPadding(FVector2D(5, 5));
	int32 Here = 0;
	for (const nefes::Person& P : T->Town.people) if (P.job == Place && !Laid(P)) Row->AddSlot()[Portrait(P)], ++Here;
	for (int32 I = Here; I < FMath::Max(Room(Place), Shall); ++I)
		Row->AddSlot()[SNew(SPress).Grow(.1f).Sound(TEXT("sec")).Tip(TextTip(FString(), Said(J["hands"]["shall"].str(), I + 1))).OnPress_Lambda([T, Place, I, Urgency] { pages::Do(T->Town.ask(Place, I + 1, Urgency)); })[SNew(SBox).RenderOpacity(I < Shall ? 1.f : .3f)[Icon(TEXT("si_kisi"), 50)]]];
	const TSharedRef<SWidget> Less = !Shall ? SNullWidget::NullWidget : StaticCastSharedRef<SWidget>(SNew(SPress).Grow(.12f).Sound(TEXT("sec")).Tip(TextTip(FString(), Say(J["people"]["less"].str()))).OnPress_Lambda([T, Place, Shall, Urgency] { pages::Do(T->Town.ask(Place, Shall - 1, Urgency)); })
		[SNew(SBox).WidthOverride(32).HeightOverride(50).VAlign(VAlign_Center)[SNew(SOverlay) + SOverlay::Slot()[SNew(SBox).WidthOverride(32).HeightOverride(32)[SNew(SImage).Image(Disc()).ColorAndOpacity(Rgb(0xC99A5A, .35f))]] + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Words(TEXT("\u2013"), Bold(21), Copper)]]]);
	return SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(40).HAlign(HAlign_Left)[Less]] + SHorizontalBox::Slot().AutoWidth()[Row];
}
FString pages::Still(const nefes::Building& B, bool& bNone)
{
	const UNefesTown* T = Town();
	const nefes::Json& J = Told()["people"]["sites"];
	FString Lacks;
	bNone = false;
	for (const nefes::Amount& A : T->Town.def(B).cost)
		if (const int32 N = Lacking(B, A); N > 0)
			Lacks += (Lacks.IsEmpty() ? TEXT("") : TEXT(", ")) + FString::FromInt(N) + TEXT(" ") + Say(nefes::lowered(nefes::tr(T->Defs.goods[size_t(A.good)].name))), bNone |= T->Town.store[size_t(A.good)] < .5f;
	const int32 Build = nefes::doing(T->Town, nefes::Do::Build, B.id);
	const FString By = Build ? Said(J[Build == 1 ? "one" : "many"].str(), Build) : FString();
	// "Put it before all else" only where that helps: it isn't yet, and somebody is free.
	const bool bFirst = B.urgency < 2 && std::any_of(T->Town.people.begin(), T->Town.people.end(), [](const nefes::Person& P) { return P.job < 0 && P.stage != nefes::Stage::New && P.stage != nefes::Stage::Child && P.body.strength >= .3f; });
	return !Lacks.IsEmpty() ? Say(J["lacks"].str()).Replace(TEXT("{all}"), *Lacks) + TEXT(" ") + By : Build ? By : Say(J[bFirst ? "first" : "idle"].str());
}
/** What is being built: how far it is, what it still waits for, and how soon it shall stand. In the order it was laid, or a click on a word would move what is under the mouse. */
static TSharedPtr<SWidget> Sites(float Wide)
{
	const UNefesTown* T = Town();
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	for (const nefes::Building& B : T->Town.buildings)
	{
		if (B.built >= 1 || !T->Town.winter) continue;
		const nefes::BuildingDef& D = T->Town.def(B);
		bool bNone;
		const FString How = pages::Still(B, bNone);
		V->AddSlot().AutoHeight().Padding(0, 4, 0, 6)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SPress).Grow(.08f).Sound(TEXT("sec")).OnPress_Lambda([Id = B.id] { pages::Go(FString::Printf(TEXT("yard:%d"), Id)); })
			[
				SNew(SOverlay) + SOverlay::Slot()[SNew(SGauge).Size(52).Thick(5).Value_Lambda([Id = B.id] { const nefes::Building* Q = Town()->Town.building(Id); return Q ? Q->built : 1.f; })]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[BuildingIcon(D, 36)]
			]]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[SNew(SPress).Sound(TEXT("sec")).OnPress_Lambda([Id = B.id] { pages::Go(FString::Printf(TEXT("yard:%d"), Id)); })[Words(Say(D.name), Bold(18))]]
					+ SHorizontalBox::Slot().AutoWidth().Padding(12, 1, 0, 0)[Lines(How, Wide - 215, Slant(17), bNone ? Rgb(0x9A2E26) : Soft)]]
				+ SVerticalBox::Slot().AutoHeight()[pages::Soon(B.id, B.hands, B.urgency)]
			]
		];
	}
	return V->NumSlots() ? TSharedPtr<SWidget>(V) : nullptr;
}
/** How the town is spread: every place with those who work there, and everybody else by what they do. */
static TSharedRef<SWidget> Spread()
{
	UNefesTown* T = Town();
	const nefes::Json& J = Told()["people"];
	constexpr float Wide = 590, Name = 218;
	auto Line = [&](SVerticalBox& V, TSharedRef<SWidget> Picture, const FString& Says, const FLinearColor& Color, TSharedRef<SWidget> Who, FSimpleDelegate Then)
	{
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(42).HeightOverride(42).HAlign(HAlign_Center).VAlign(VAlign_Center)[Picture]] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(9, 0, 0, 0)[Lines(Says, Name - 60, Bold(18), Color)];
		V.AddSlot().AutoHeight().Padding(0, 4)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(Name).MinDesiredHeight(50).VAlign(VAlign_Center)[Then.IsBound() ? StaticCastSharedRef<SWidget>(SNew(SPress).Grow(.02f).Sound(TEXT("sec")).OnPress(Then)[Row]) : Row]]
			+ SHorizontalBox::Slot().AutoWidth()[Who]
		];
	};
	const TSharedRef<SVerticalBox> Work = SNew(SVerticalBox), Rest = SNew(SVerticalBox);
	int32 Coming = 0;
	auto Place = [&](int32 Id, TSharedRef<SWidget> Picture, const FString& Says, int32 Asked, int32 Urgency)
	{
		Coming += FMath::Max(0, Asked - int32(std::count_if(T->Town.people.begin(), T->Town.people.end(), [Id](const nefes::Person& P) { return P.job == Id && !Laid(P); })));
		Line(*Work, Picture, Says, Ink, pages::Crew(Id, Asked, Urgency, Wide - Name), FSimpleDelegate::CreateLambda([Id] { pages::Go(FString::Printf(TEXT("yard:%d"), Id)); }));
	};
	for (const nefes::Yard& Y : T->Town.yards)
		if (pages::Room(Y.id)) Place(Y.id, Icon(Say(T->Defs.file("yards")["kinds"][pages::YardId(Y.kind)]["icon"].str()), 40), Big(Say(Y.name)), Y.hands, Y.urgency);
	for (const nefes::Building& B : T->Town.buildings)
		if (const nefes::BuildingDef& D = T->Town.def(B); B.done && D.hands && D.kind != "anit") Place(B.id, BuildingIcon(D, 44), Say(D.name), B.hands, B.urgency);
	if (!Work->NumSlots()) Work->AddSlot().AutoHeight().Padding(0, 8, 0, 12)[Lines(Say(J["none"].str()), Wide, Slant(19), Soft)];
	else Work->InsertSlot(0).AutoHeight().Padding(0, 0, 0, 4)[Words(Say(J["send"].str()), Slant(17), Soft)];
	// Everybody is in one line only: those who are too ill first, whatever they would do.
	enum { Weak, Free, Small, Groups };
	auto Of = [T](const nefes::Person& P)
	{
		if (Laid(P)) return int32(Weak);
		if (P.stage == nefes::Stage::New || P.stage == nefes::Stage::Child) return int32(Small);
		return T->Town.building(P.job) || T->Town.yard(P.job) ? -1 : int32(Free);
	};
	static const struct { const char* Key; const TCHAR* Picture; } Which[Groups] = { { "laid", TEXT("kalip_merhem") }, { "free", TEXT("si_kisi") }, { "small", TEXT("kalip_topac") } };
	int32 Idle = 0, Doing[9] = {};
	for (const nefes::Person& P : T->Town.people) if (Of(P) == Free) ++Idle, ++Doing[Own(P.task.what)];
	FString Now;
	for (int32 I = 0; I < 9; ++I) if (Doing[I]) Now += (Now.IsEmpty() ? TEXT("") : TEXT(", ")) + Said(J["own"].list[size_t(I)][Doing[I] == 1 ? "one" : "many"].str(), Doing[I]);
	for (int32 K = 0; K < Groups; ++K)
	{
		const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Wide - Name - 40).InnerSlotPadding(FVector2D(5, 5));
		int32 N = 0;
		for (const nefes::Person& P : T->Town.people) if (Of(P) == K) Row->AddSlot()[pages::Portrait(P)], ++N;
		if (N || K == Free) Line(*Rest, Icon(Which[K].Picture, 40), Say(J["groups"][Which[K].Key].str()), K == Weak ? Rgb(0x9A2E26) : Ink, SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(40)[Words(FString::FromInt(N), Bold(20), Soft)]] + SHorizontalBox::Slot().AutoWidth()[Row], FSimpleDelegate());
		if (K == Free && Idle && T->Town.winter) Rest->AddSlot().AutoHeight().Padding(51, 0, 0, 6)[Lines(Say(J["now"].str()).Replace(TEXT("{all}"), *Now), Wide - 51, Slant(18), Ink)];
		if (K == Free && Coming) Rest->AddSlot().AutoHeight().Padding(Name, 0, 0, 4)[Lines(Coming > Idle ? Said(J["short"].str(), Coming).Replace(TEXT("{m}"), *FString::FromInt(Idle)) : Said(J[Coming == 1 ? "soon1" : "soon"].str(), Coming), Wide - Name, Slant(17), Coming > Idle ? Rgb(0x9A2E26) : Soft)];
	}
	auto Titled = [&](const char* Key, TSharedRef<SWidget> W) { return SNew(SBox).WidthOverride(Wide)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Words(Say(J[Key].str()), look::Title(22), Soft)] + SVerticalBox::Slot().AutoHeight()[W]]; };
	const TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);
	if (const TSharedPtr<SWidget> S = Sites(Wide)) Left->AddSlot().AutoHeight().Padding(0, 0, 0, 10)[Titled("built", S.ToSharedRef())];
	Left->AddSlot().AutoHeight()[Titled("work", Work)];
	return SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Left] + SHorizontalBox::Slot().AutoWidth().Padding(40, 0, 0, 0)[Titled("rest", Rest)];
}
/** What somebody does at this moment: their calling, else their task. */
FString pages::Does(const nefes::Person& P)
{
	const nefes::Town& T = Town()->Town;
	const nefes::Json& J = Told()["people"];
	if (const nefes::Called* C = nefes::callingNow(T, P); C && C->calling >= 0) return Say(J["calling"].str()).Replace(TEXT("{calling}"), *Say(T.defs->callings[size_t(C->calling)].name));
	if (P.task.what == nefes::Do::None && Laid(P)) return Say(J["groups"]["laid"].str());
	const nefes::Building* B = T.building(P.task.place);
	return Say(J["does"].list[size_t(P.task.what)].str()).Replace(TEXT("{place}"), B ? *Say(T.def(*B).name) : TEXT(""));
}
/** Whoever can call, and what they do now; nothing when nobody can. They stand in their place below as well. */
static TSharedRef<SWidget> Callers()
{
	const nefes::Town& T = Town()->Town;
	const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(1220).InnerSlotPadding(FVector2D(30, 10));
	for (const nefes::Person& P : T.people)
		if (nefes::calls(P)) Row->AddSlot()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4)[pages::Portrait(P)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Words(Say(P.name), Bold(18))] + SVerticalBox::Slot().AutoHeight()[Lines(pages::Does(P), 210, Slant(16), Soft)]]
		];
	if (!T.winter || !Row->GetChildren()->Num()) return SNullWidget::NullWidget;
	return SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)[Words(Say(Told()["people"]["callers"].str()), look::Title(22), Soft)] + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)[Row];
}
/** One look: what is wrong and with how many, then who is where, then everybody with one line each. */
static TSharedRef<SWidget> People()
{
	const nefes::Json& J = Told()["people"];
	const float Wides[7] = { 260, 130, 230, 100, 140, 140, 140 };
	TArray<SLedger::FHead> Heads;
	for (int32 I = 0; I < 7; ++I) Heads.Add({ Tr(Say(J["heads"].list[size_t(I)].str())), Wides[I], I > 3 ? SLedger::Bar : SLedger::Word });
	auto Has = [](const nefes::Person& P, int32 What) { if (Town()->Town.winter) return What == 0 ? P.body.fed : What == 1 ? P.body.warm : P.body.strength; return What == 0 ? P.needs[size_t(nefes::Need::Sofra)] : What == 1 ? P.needs[size_t(nefes::Need::Sicaklik)] : P.joy / 100; };      // the calm town has no bodies, only the page to look at
	const TSharedRef<SHorizontalBox> Trouble = SNew(SHorizontalBox);
	for (int32 K = 0; K < 4; ++K)
		if (const int32 N = int32(std::count_if(Town()->Town.people.begin(), Town()->Town.people.end(), [K](const nefes::Person& P) { return Ails(P, K); })))
			Trouble->AddSlot().AutoWidth().Padding(16, 0)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(Say(J["ails"].list[size_t(K)]["icon"].str()), 38)] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)[Words(Said(J["ails"].list[size_t(K)][N == 1 ? "one" : "many"].str(), N), look::Title(30), Rgb(0x9A2E26))]];
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 14)[Trouble->NumSlots() ? StaticCastSharedRef<SWidget>(Trouble) : Words(Say(J["well"].str()), look::Title(32), Mix(Leaf, Ink, .35f))]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SLive).Every(.2f).Sign([]
			{
				const nefes::Town& T = Town()->Town;
				uint32 H = 1;
				for (const nefes::Person& P : T.people) if (nefes::calls(P)) H = Mark(H, P.id, int(P.task.what), P.task.place, Laid(P), nefes::callingNow(T, P) != nullptr);
				return H;
			}).Make([] { return Callers(); })
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).MaxDesiredHeight(430)
			[
				Scroll(SNew(SLive).Every(.2f).Sign([]
				{
					const nefes::Town& T = Town()->Town;
					uint32 H = 1;
					for (const nefes::Yard& Y : T.yards) H = Mark(H, Y.id, Y.hands, Y.urgency);
					for (const nefes::Building& B : T.buildings) { H = Mark(H, B.id, B.done, B.hands, B.urgency); if (B.built < 1) { H = Mark(H, nefes::doing(T, nefes::Do::Build, B.id)); for (const nefes::Amount& A : T.def(B).cost) H = Mark(H, Lacking(B, A)); } }
					for (const nefes::Person& P : T.people) H = Mark(H, P.id, P.job, int(P.task.what), Laid(P));
					return H;
				}).Make([] { return Spread(); }))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 4)[Words(Town()->Town.winter ? pages::Beds() : FString(), Slant(18), Soft)]
		+ SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center)
		[
			SNew(SLedger).Heads(Heads).Rows([] { return int32(Town()->Town.people.size()); })
			.Press([](int32 I, int32 C, FVector2D Mouse)
			{
				const nefes::Person& P = Town()->Town.people[size_t(I)];
				static const char* const What[3] = { "fed", "warm", "strength" };
				if (const std::vector<nefes::Part> Parts = C > 3 ? Town()->Town.why(What[C - 4], P.id) : std::vector<nefes::Part>(); !Parts.empty()) return pages::Why(Say(P.name), Parts, Mouse);
				Visit(P.id);
			})
			.Cell([Has](int32 I, int32 C) -> SLedger::FCell
			{
				const UNefesTown* T = Town();
				const nefes::Person& P = T->Town.people[size_t(I)];
				if (C == 0) return { Say(P.name), 0, FacePicture(P) };
				if (C == 1) { const int32 Age = T->Town.winter ? int32(P.stage) : P.look == 2 ? 1 : P.look == 3 ? 4 : P.id % 4 ? 3 : 2; return { Say(Told()["people"]["ages"].list[size_t(Age)].str()), float(Age) }; }
				if (C == 2 && (P.stage == nefes::Stage::New || P.stage == nefes::Stage::Child)) return { FString(), 0, nullptr };
				if (C == 2) { const nefes::Building* B = T->Town.building(P.job); const nefes::Yard* Y = T->Town.yard(P.job); return { B ? Say(T->Town.def(*B).name) : Y ? Say(Y->name) : Say(Told()["people"]["free"].str()), 0, nullptr, B || Y ? Ink : Soft }; }
				if (C == 3) return { nefes::calls(P) ? Say(Told()["people"]["breaths"].list[size_t(nefes::breathOf(P)) % 4].str()) : FString(), nefes::calls(P) ? 0.f : 1.f };
				const float K = FMath::Clamp(Has(P, C - 4), 0.f, 1.f);
				return { FString(), K, nullptr, K < .35f ? Rgb(0xA8332A) : Mix(Ink, Leaf, .25f) };
			})
		];
}
TSharedRef<SWidget> pages::TheCount(const FString& With)
{
	const bool bPeople = With.EndsWith(TEXT("kisiler")), bMade = With.StartsWith(TEXT("ornek"));
	const FString Name = Say((bPeople ? Told()["people"]["name"] : Told()["name"]).str());
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
	[
		SNew(SPlate).Padding(FMargin(58, 34, 58, 34))
		[
			SNew(SBox).WidthOverride(bPeople ? 1240 : 1080).HeightOverride(860)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(Name, Slant(24), Soft)]
					+ SVerticalBox::Slot().FillHeight(1)[bPeople ? People() : StaticCastSharedRef<SWidget>(SNew(SCount).Made(bMade))]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0, 8, 0, 0)[SNew(SPress).Padding(FMargin(12, 5)).OnPress_Lambda([bPeople, bMade] { pages::Go(bMade ? (bPeople ? TEXT("sayim:ornek") : TEXT("sayim:ornek/kisiler")) : bPeople ? TEXT("sayim") : TEXT("sayim:kisiler")); })[Words(bPeople ? TEXT("‹ ") + Say(Told()["name"].str()) : Say(Told()["people"]["name"].str()) + TEXT(" ›"), Bold(20), Copper)]]
				]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top)[CloseButton()]
			]
		]
	];
}
