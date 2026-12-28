#include "Algo/Accumulate.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Audio/NefesSound.h"
#include "Core/Stroke.h"
#include "Game/NefesTown.h"
#include "Rendering/DrawElements.h"
#include "UI/NefesPages.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SEditableText.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

/** The workshop. In the middle a slab of slate: the matter lies on it, its eight qualities grow round it as petals, and the sixteen techniques stand round those in the quarters where their peoples live in the valley. */
using namespace look;

/** What lies on the bench. It stays there when the page is closed. */
struct FTrial
{
	std::vector<nefes::Amount> Mix;
	std::vector<nefes::Step> Steps;                        // all, also those that were taken back
	std::vector<nefes::Substance> Past;                    // [0] the bare mix, then after every step
	std::vector<std::string> Said;
	int32 At = 0;                                          // the bead we stand at
	int32 Blueprint = -1;
	std::vector<nefes::Substance> Parts;                   // by slot, empty ones too
	int32 Version = 0;
	int32 Made = -1;                                       // the item whose small feast is on
	int32 Found = -1;                                      // the new substance whose small feast is on
	int32 Advised = -1;                                    // the technique that goes with a suggestion the player took

	const nefes::Craft& Craft() const { return Town()->Craft; }
	const nefes::Substance& Now() const { static const nefes::Substance None; return Past.empty() ? None : Past[At]; }
	/** Lays the mix anew and does the same steps to it, as far as they go. */
	void Again()
	{
		++Version;
		Past.clear(); Said.assign(1, "");
		if (Mix.empty()) { Steps.clear(); At = 0; return; }
		Past.push_back(Craft().begin(Town()->Defs, Mix));
		for (const nefes::Step& S : Steps)
		{
			nefes::Outcome O = Craft().apply(Past.back(), S);
			if (!O.possible) break;
			Past.push_back(std::move(O.after)); Said.push_back(std::move(O.says));
		}
		Steps.resize(Past.size() - 1);
		At = FMath::Min(At, int32(Steps.size()));
	}
	bool Add(int32 Good)
	{
		Advised = -1;
		for (nefes::Amount& A : Mix) if (A.good == Good) { if (A.n >= 5) return false; ++A.n; Again(); return true; }
		if (Mix.size() >= 4) return false;
		Mix.push_back({ Good, 1 }); Again();
		return true;
	}
	void Less(int32 Good) { for (size_t I = 0; I < Mix.size(); ++I) if (Mix[I].good == Good) { if (--Mix[I].n <= 0) Mix.erase(Mix.begin() + I); break; } Again(); }
	void Clear() { Advised = -1; Mix.clear(); Steps.clear(); At = 0; Again(); }
	void Choose(int32 B) { Blueprint = B; Parts.assign(B >= 0 ? Craft().blueprints[B].slots.size() : 0, {}); ++Version; }
	bool Full() const { return Blueprint >= 0 && !Parts.empty() && Algo::NoneOf(Parts, [](const nefes::Substance& S) { return S.empty(); }); }
	/** Whether what lies on the stone has already become a part. */
	bool Used() const { const nefes::Substance& S = Now(); return !S.empty() && Algo::AnyOf(Parts, [&S](const nefes::Substance& P) { return !P.empty() && P.name == S.name && P.steps.size() == S.steps.size() && P.mix.size() == S.mix.size(); }); }
	/** Everything the parts are made of, together. */
	std::vector<nefes::Amount> Cost() const
	{
		std::vector<nefes::Amount> All;
		for (const nefes::Substance& S : Parts) for (const nefes::Amount& A : S.mix) { auto I = std::find_if(All.begin(), All.end(), [&](const nefes::Amount& X) { return X.good == A.good; }); if (I == All.end()) All.push_back(A); else I->n += A.n; }
		return All;
	}
	bool Enough(const std::vector<nefes::Amount>& All) const { return Algo::AllOf(All, [](const nefes::Amount& A) { return Town()->Town.store[A.good] >= A.n; }); }
};
static FTrial Trial;
void pages::ForgetBench() { Trial = FTrial(); }
bool pages::EndFeast()
{
	if (Trial.Made < 0 && Trial.Found < 0) return false;
	Trial.Made = Trial.Found = -1; ++Trial.Version;
	return true;
}

/** A good from the shelf that suits a part, as it is (Technique -1) or after one technique we know. */
struct FSuits { int32 Good = -1, Technique = -1; float Fit = -1; };
/** By blueprint and part, the best first. Everything is tried out in silence whenever the shelf changes: 7 ms with all goods and techniques there are. */
static const TArray<TArray<TArray<FSuits>>>& Chances()
{
	static TArray<TArray<TArray<FSuits>>> All;
	static uint32 Of = 0;
	const UNefesTown* T = Town();
	const nefes::Craft& C = T->Craft;
	uint32 Key = Mark(1);
	for (const float N : T->Town.store) Key = Mark(Key, N >= 1);
	for (const float B : T->Town.bond) Key = Mark(Key, int(B));
	if (Key == Of) return All;
	Of = Key;
	All.Reset();
	for (const nefes::Blueprint& B : C.blueprints) All.AddDefaulted_GetRef().SetNum(int32(B.slots.size()));
	for (size_t G = 0; G < T->Defs.goods.size(); ++G)
	{
		if (!T->Defs.goods[G].bench || T->Defs.goods[G].family.empty() || T->Town.store[G] < 1) continue;
		std::vector<std::pair<int32, nefes::Substance>> Ways{ { -1, C.begin(T->Defs, { { int(G), 1 } }) } };
		for (size_t K = 0; K < C.techniques.size(); ++K)
			if (C.knows(int(K), T->Town.bond))
				if (nefes::Outcome O = C.apply(Ways[0].second, { int(K), 1 }); O.possible) Ways.push_back({ int32(K), std::move(O.after) });
		for (int32 B = 0; B < All.Num(); ++B)
			for (int32 S = 0; S < All[B].Num(); ++S)
			{
				FSuits Best;
				for (const auto& [K, Matter] : Ways)
					if (const float Fit = C.fits(Matter, C.blueprints[B].slots[S]); Fit > Best.Fit + (Best.Good < 0 ? 0 : 5)) Best = { int32(G), K, Fit };      // who suits as he is needs no work
				if (Best.Good >= 0) All[B][S].Add(Best);
			}
	}
	for (TArray<TArray<FSuits>>& B : All) for (TArray<FSuits>& S : B) S.Sort([](const FSuits& X, const FSuits& Y) { return X.Fit > Y.Fit; });
	return All;
}

static TSharedRef<STextBlock> Bright(const FString& S, const FSlateFontInfo& F, const FLinearColor& C = Cream)
{
	const TSharedRef<STextBlock> T = Words(S, F, C);
	T->SetShadowOffset(FVector2D(0, 1.5)); T->SetShadowColorAndOpacity(Rgb(0x120A05, .8f));
	return T;
}

/** A technique can be called instead of taken: pulled off its picture it is drawn over the stone, one simple stroke (data/strokes.json, Core/Stroke.h). */
static struct FDrawn { int32 Of = -1, Strength = 1; TArray<FVector2f> P = {}; float Left = 0; bool bGood = false; } Drawn;      // P: on the screen; Left: seconds it still glows after it was let go
static nefes::Shape ShapeOf(int32 Technique) { return nefes::shapeOf(Town()->Defs.file("strokes")[Town()->Craft.techniques[Technique].id].str()); }
static const TCHAR* ShapeName(nefes::Shape S) { static const TCHAR* const N[5] = { TEXT("a stroke"), TEXT("a line"), TEXT("a circle"), TEXT("a wave"), TEXT("a zigzag") }; return N[int32(S)]; }
/** Only who has learned to call that breath. */
static bool Draws(int32 Technique)
{
	const nefes::Town& T = Town()->Town;
	for (size_t I = 0; I < T.callings.size(); ++I) if (T.callings[I].known && int32(T.defs->callings[I].folk) == Town()->Craft.techniques[Technique].element) return ShapeOf(Technique) != nefes::Shape::None;
	return false;
}
/** One technique: point at it to see what it would do, press for strength one, keep pressing for two and three. */
class STechnique : public SCompoundWidget
{
public:
	DECLARE_DELEGATE_TwoParams(FAsk, int32, int32);        // technique (-1: no more), strength
	DECLARE_DELEGATE_ThreeParams(FWork, int32, int32, bool);        // and whether it was called, by drawing it
	SLATE_BEGIN_ARGS(STechnique) : _Index(0), _Size(72) {}
		SLATE_ARGUMENT(int32, Index)
		SLATE_ARGUMENT(float, Size)
		SLATE_EVENT(FAsk, Point)
		SLATE_EVENT(FWork, Work)
	SLATE_END_ARGS()
	void Construct(const FArguments& A)
	{
		Index = A._Index; Size = A._Size; Point = A._Point; Work = A._Work;
		const nefes::Technique& T = Town()->Craft.techniques[Index];
		bOpen = Town()->Craft.knows(Index, Town()->Town.bond) || Town()->Town.openTechniques[Index];
		Color = T.opens == nefes::Union::None ? Element(T.element) : Union(T.opens);
		SetRenderTransformPivot(FVector2D(.5, .5)); SetCanTick(true);
		const TSharedRef<SOverlay> O = SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).RenderOpacity(bOpen ? 1.f : .25f)[Icon(TEXT("teknik_") + Say(T.id), Size * .72f, Mix(Color, Rgb(0x4A3A30), .35f), Say(T.name))]];
		if (!bOpen) O->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Icon(TEXT("si_kilit"), Size * .4f)];
		ChildSlot[SNew(SBox).WidthOverride(Size).HeightOverride(Size)[O]];
	}
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const override
	{
		const FLinearColor All = Style.GetColorAndOpacityTint();
		const FVector2f S = G.GetLocalSize(), M = S / 2;
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(), Disc(), ESlateDrawEffect::None, Mix(Rgb(0x2B2522), Color, .10f + .16f * Lift.X).CopyWithNewOpacity(.94f) * All);
		const float R = S.X / 2 - 2;
		DrawArc(Out, Layer + 1, G, M, R, 0, 1, Color.CopyWithNewOpacity(bOpen ? .55f + .45f * Lift.X : .2f) * All, 2.5f);
		const int32 Next = SCompoundWidget::OnPaint(Args, G, Cull, Out, Layer + 2, Style, bOn);
		if (Held >= 0)
			for (int32 I = 0; I < 3; ++I)
			{
				// Three arcs of a ring: each closes when its strength is reached.
				const float From = I / 3.f + .012f, To = (I + 1) / 3.f - .012f, K = I ? FMath::Clamp((Held - Steps[I - 1]) / (Steps[I] - Steps[I - 1]), 0.f, 1.f) : 1;
				DrawArc(Out, Next + 1, G, M, R + 7, From, To, Rgb(0x120A05, .55f) * All, 8);
				DrawArc(Out, Next + 2, G, M, R + 7, From, From + (To - From) * K, (K >= 1 ? Gold : Mix(Color, Cream, .4f)) * All, 6);
			}
		// The name under it, on the slate.
		const nefes::Technique& T = Town()->Craft.techniques[Index];
		const FSlateFontInfo F = Lift.X > .5f ? Bold(16) : Text(16);
		const FString Name = Say(T.name);
		const FVector2f W(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Name, F));
		FSlateDrawElement::MakeText(Out, Next + 1, G.ToPaintGeometry(W, FSlateLayoutTransform(FVector2f(M.X - W.X / 2, S.Y + 1))), Name, F, ESlateDrawEffect::None, Mix(Rgb(0xD8CBB4), Cream, Lift.X).CopyWithNewOpacity(bOpen ? 1 : .45f) * All);
		return Next + 2;
	}
	virtual void Tick(const FGeometry&, const double, const float Dt) override
	{
		if (Held >= 0)
		{
			const int32 Was = Strength();
			Held += FMath::Min(Dt, .05f);
			if (Strength() != Was) { Sound(TEXT("tik"), .7f, 1 + .18f * Strength()); Point.ExecuteIfBound(Index, Strength()); }
		}
		const float L = IsHovered() ? 1 : 0;
		if (Lift.Rests(L) && Held < 0) return;
		Lift.To(L, Dt); Invalidate(EInvalidateWidgetReason::Paint);
		SetRenderTransform(FSlateRenderTransform(1 + .08f * Lift.X - (Held >= 0 ? .05f + .015f * FMath::Sin(Held * 26) * Strength() / 3 : 0)));
	}
	virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& E) override
	{
		if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
		if (!bOpen || Trial.Mix.empty()) { Sound(TEXT("yok"), .5f); return FReply::Handled(); }
		Held = 0; bDraws = false;
		return FReply::Handled().CaptureMouse(AsShared());
	}
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& G, const FPointerEvent& E) override { return OnMouseButtonDown(G, E); }
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override
	{
		const FVector2f P(E.GetScreenSpacePosition());
		if (Held >= 0 && !G.IsUnderLocation(E.GetScreenSpacePosition()) && Draws(Index))
		{
			// Pulled off its picture: from here on it is drawn, as hard as it was held.
			Drawn = { Index, Strength() }; Drawn.P.Add(P);
			Held = -1; bDraws = true; ANefesSound::Stroke(Town(), Town()->Craft.techniques[Index].element);
		}
		else if (bDraws && (P - Drawn.P.Last()).SizeSquared() > 16) Drawn.P.Add(P);
		return bDraws || Held >= 0 ? FReply::Handled() : FReply::Unhandled();
	}
	virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override
	{
		if (bDraws)
		{
			bDraws = false; ANefesSound::Stroke(Town(), -1);
			std::vector<nefes::Spot> Way;
			float Long = 0;
			for (int32 I = 0; I < Drawn.P.Num(); ++I) { Way.push_back({ Drawn.P[I].X, Drawn.P[I].Y }); if (I) Long += (Drawn.P[I] - Drawn.P[I - 1]).Size(); }
			const nefes::Shape Want = ShapeOf(Index);
			Drawn.bGood = nefes::passesFor(Want, Way); Drawn.Left = .7f;
			if (Drawn.bGood) Work.ExecuteIfBound(Index, Drawn.Strength, true);
			else if (Long < G.GetAbsoluteSize().X) Drawn.Of = -1;                     // only let go of: as before
			else
			{
				const nefes::Shape Is = nefes::looksLike(Way);
				const FString Name = Say(Town()->Craft.techniques[Index].name);
				pages::Do(TCHAR_TO_UTF8(*(Is == nefes::Shape::None || Is == Want ? Tr(TEXT("Nobody could say what that was meant to be. {0} wants {1}."), Name, ShapeName(Want)) : Tr(TEXT("A lovely {0}. {1} wants {2}, though."), ShapeName(Is) + 2, Name, ShapeName(Want)))));
			}
			return FReply::Handled().ReleaseMouseCapture();
		}
		if (Held < 0) return FReply::Unhandled();
		const int32 S = Strength();
		Held = -1;
		if (G.IsUnderLocation(E.GetScreenSpacePosition())) Work.ExecuteIfBound(Index, S, false);
		return FReply::Handled().ReleaseMouseCapture();
	}
	virtual void OnMouseCaptureLost(const FCaptureLostEvent&) override { Held = -1; if (bDraws) bDraws = false, Drawn.Of = -1, ANefesSound::Stroke(Town(), -1); }
	virtual void OnMouseEnter(const FGeometry& G, const FPointerEvent& E) override { SCompoundWidget::OnMouseEnter(G, E); Point.ExecuteIfBound(Index, 1); }
	virtual void OnMouseLeave(const FPointerEvent& E) override { SCompoundWidget::OnMouseLeave(E); if (!bDraws) Point.ExecuteIfBound(-1, 1); }
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override { return FCursorReply::Cursor(EMouseCursor::Hand); }
private:
	static constexpr float Steps[3] = { .22f, .62f, 1.05f };       // seconds until strength 1 is sure, 2, 3
	int32 Strength() const { return Held < Steps[1] ? 1 : Held < Steps[2] ? 2 : 3; }
	int32 Index = 0;
	float Size = 72, Held = -1;
	bool bOpen = true, bDraws = false;
	FLinearColor Color;
	FAsk Point;
	FWork Work;
	FSpring Lift;
};

/** The stroke over the stone, in the light of what is worked, and faintly the one it should be. */
class SDrawn : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SDrawn) {}
		SLATE_ARGUMENT(FVector2f, Middle)
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { Middle = A._Middle; Drawn = {}; SetVisibility(EVisibility::HitTestInvisible); SetCanTick(true); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1, 1); }
	virtual void Tick(const FGeometry&, const double, const float Dt) override
	{
		if (Drawn.Of < 0) { if (bWas) Invalidate(EInvalidateWidgetReason::Paint); bWas = false; return; }
		bWas = true; Invalidate(EInvalidateWidgetReason::Paint);
		if (Drawn.Left > 0 && (Drawn.Left -= Dt) <= 0) Drawn.Of = -1;
	}
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		if (Drawn.Of < 0) return Layer;
		const FLinearColor C = Mix(Element(Town()->Craft.techniques[Drawn.Of].element), Cream, .45f);
		const float Fade = Drawn.Left > 0 ? FMath::Clamp(Drawn.Left / .7f, 0.f, 1.f) : 1;
		auto Line = [&](const TArray<FVector2f>& P, float Alpha, float Thick, int32 L) { if (P.Num() > 1) FSlateDrawElement::MakeLines(Out, L, G.ToPaintGeometry(), P, ESlateDrawEffect::None, C.CopyWithNewOpacity(Alpha), true, Thick); };
		TArray<FVector2f> P;
		if (Drawn.Left <= 0) { for (const nefes::Spot& S : nefes::example(ShapeOf(Drawn.Of))) P.Add(Middle + FVector2f(S.x, S.y) * 150); Line(P, .10f, 26, Layer); Line(P, .30f, 3, Layer); }
		P.Reset();
		for (const FVector2f& Q : Drawn.P) P.Add(FVector2f(G.AbsoluteToLocal(Q)));
		const float Wide = Drawn.bGood ? 1 + (1 - Fade) * 1.6f : 1;
		Line(P, (Drawn.Left > 0 && !Drawn.bGood ? .12f : .30f) * Fade, 22 * Wide, Layer + 1); Line(P, .95f * Fade, 5, Layer + 2);
		return Layer + 2;
	}
private:
	FVector2f Middle;
	bool bWas = false;
};
/** The rays behind a finished thing. */
class SRays : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SRays) : _Size(700) {}
		SLATE_ARGUMENT(float, Size)
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { Size = A._Size; SetVisibility(EVisibility::HitTestInvisible); SetCanTick(true); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Size, Size); }
	virtual void Tick(const FGeometry&, const double, const float Dt) override { T += Dt; Invalidate(EInvalidateWidgetReason::Paint); }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const FLinearColor C = FLinearColor(1, 1, 1, FMath::Min(1.f, T * 1.4f)) * Style.GetColorAndOpacityTint();
		FSlateDrawElement::MakeRotatedBox(Out, Layer, G.ToPaintGeometry(), &Frame("isin").Brush, ESlateDrawEffect::None, T * .12f, TOptional<FVector2f>(), FSlateDrawElement::RelativeToElement, C);
		FSlateDrawElement::MakeRotatedBox(Out, Layer, G.ToPaintGeometry(), &Frame("isin").Brush, ESlateDrawEffect::None, -T * .08f + 1, TOptional<FVector2f>(), FSlateDrawElement::RelativeToElement, C * .7f);
		return Layer;
	}
private:
	float Size = 700, T = 0;
};

class SBench : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBench) {}
	SLATE_END_ARGS()
	static constexpr float W = 1660, H = 944, Left = 316, Right = 374, Edge = 36;
	static constexpr float X = (Edge + Left + W - Edge - Right) / 2, Y = 450, Slab = 690, Ring = 262;         // the middle of the slab, its width, where the techniques stand

	void Construct(const FArguments&)
	{
		SetCanTick(true);
		Bench = Frame("tezgah").Brush;
		Bench.SetUVRegion(FBox2f(FVector2f(0, .07f), FVector2f(1, .07f + (H / W) * 1.5f)));
		const TSharedRef<SOverlay> O = SNew(SOverlay);
		auto Put = [&](float Px, float Py, TSharedRef<SWidget> What, EHorizontalAlignment At = HAlign_Left) { O->AddSlot().HAlign(At).VAlign(VAlign_Top).Padding(Px, Py, 0, 0)[What]; };
		O->AddSlot().Padding(12)[SNew(SImage).Image(&Bench).OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })];
		Put(X - Slab / 2, Y - Slab / 2, SNew(SBox).WidthOverride(Slab).HeightOverride(Slab)[SNew(SImage).Image(&Frame("tas").Brush).Visibility(EVisibility::HitTestInvisible)]);
		// The quarters of the four, as they lie in the valley.
		for (int32 I = 0; I < 4; ++I) Put(X - 60 + FMath::Sin(Quarter(I)) * 372, Y - 16 - FMath::Cos(Quarter(I)) * 372, SNew(SBox).WidthOverride(120).HAlign(HAlign_Center)[Bright(ElementName(I), look::Title(23), Mix(Element(I), Cream, .62f))]);
		const TSharedRef<SFlower> F = SNew(SFlower).Radius(152).Core(96).Color(Cream).Font(16);
		Flower = F;
		O->AddSlot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(X - 300, Y - 300, 0, 0)[SNew(SBox).WidthOverride(600).HeightOverride(600)[F]];
		Put(X - 118, Y - 124, SNew(SBox).WidthOverride(236).HeightOverride(236)[SAssignNew(Matter, SMatter).Of(Trial.Now())]);
		int32 N[4] = {}, Side[2] = {};
		const nefes::Craft& C = Town()->Craft;
		for (size_t I = 0; I < C.techniques.size(); ++I)
		{
			const nefes::Technique& T = C.techniques[I];
			const bool bUnion = T.opens != nefes::Union::None;
			const float Size = bUnion ? 60 : 66;
			const TSharedRef<SWidget> B = SNew(STechnique).Index(int32(I)).Size(Size).Point(this, &SBench::Point).Work(this, &SBench::Work);
			// The six that two peoples know together stand beside the slab: right those with fire, left those without.
			if (bUnion) { const int32 Fire = T.opens == nefes::Union::Buhar || T.opens == nefes::Union::Kortasi || T.opens == nefes::Union::Kivilcim; Put(X + (Fire ? 1 : -1) * 400 - Size / 2, Y + (Side[Fire]++ - 1) * 104 - Size / 2 - 8, B); continue; }
			const float A = Quarter(T.element) + FMath::DegreesToRadians((N[T.element]++ - 1.5f) * 22.5f);
			Put(X + FMath::Sin(A) * Ring - Size / 2, Y - FMath::Cos(A) * Ring - Size / 2 - 7, B);
		}
		Put(Edge + Left, 28, SNew(SBox).WidthOverride(W - Edge * 2 - Left - Right).HAlign(HAlign_Center)[SNew(SLive).Every(.03f).Sign([] { return Mark(Trial.Version, Trial.At); }).Make([this] { return Called(); })]);
		Put(Edge + Left, 798, SNew(SBox).WidthOverride(W - Edge * 2 - Left - Right).HeightOverride(58).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SLive).Every(.03f).Sign([this] { return Mark(Trial.Version, Trial.At, Pointed, Power); }).Make([this] { return Told(); })]);
		Put(Edge + Left + 18, 852, SNew(SLive).Every(.03f).Sign([] { return Mark(Trial.Version); }).Make([this] { return Mixed(); }));
		Put(Edge + Left + 322, 856, SNew(SLive).Every(.03f).Sign([] { return Mark(Trial.Version, Trial.At); }).Make([this] { return Beads(); }));
		Put(Edge, Edge, SNew(SBox).WidthOverride(Left).HeightOverride(H - Edge * 2)[Shelf()]);
		O->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, Edge, Edge, 0)[SNew(SBox).WidthOverride(Right).HeightOverride(H - Edge * 2)[SNew(SPlate).Padding(FMargin(26, 22, 22, 22))[SNew(SLive).Every(.05f).Sign([this] { return Mark(Trial.Version, Trial.At, bPicking, Trial.Made, Stock(), Algo::Accumulate(Town()->Town.openBlueprints, 0)); }).Make([this] { return bPicking || Trial.Blueprint < 0 ? Patterns() : Piece(); })]]];
		O->AddSlot()[SNew(SDrawn).Middle(FVector2f(X, Y))];
		O->AddSlot()[SNew(SImage).Image(&Frame("cerceve").Brush).Visibility(EVisibility::HitTestInvisible)];
		O->AddSlot()[SNew(SLive).Every(.03f).Sign([this] { return Mark(Trial.Made, Trial.Found); }).Make([this]() -> TSharedRef<SWidget> { return Trial.Made >= 0 ? Feast() : Trial.Found >= 0 ? Eureka() : SNullWidget::NullWidget; })];
		O->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, -10, -10, 0)[CloseButton()];
		ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SBox).WidthOverride(W).HeightOverride(H)[SAssignNew(Table, SBox)[O]]];
		Turned();
	}

	/** "kum=3,su=1|erit2,ufle1|fener": what lies on it, what was done, the pattern. Recipes of the book and wishes come this way. */
	void Lay(const FString& With)
	{
		TArray<FString> Part;
		With.ParseIntoArray(Part, TEXT("|"), false);
		UNefesTown* T = Town();
		if (Part.Num() && !Part[0].IsEmpty())
		{
			Trial.Clear();
			TArray<FString> Goods;
			Part[0].ParseIntoArray(Goods, TEXT(","));
			for (const FString& G : Goods) { FString Id = G, Many = TEXT("1"); G.Split(TEXT("="), &Id, &Many); if (const int32 I = T->Defs.good(TCHAR_TO_UTF8(*Id)); I >= 0 && Trial.Mix.size() < 4) Trial.Mix.push_back({ I, float(FMath::Clamp(FCString::Atoi(*Many), 1, 5)) }); }
			TArray<FString> Steps;
			if (Part.Num() > 1) Part[1].ParseIntoArray(Steps, TEXT(","));
			for (FString S : Steps) { const bool bCalled = S.RemoveFromEnd(TEXT("!")); if (const int32 I = T->Craft.technique(TCHAR_TO_UTF8(*S.LeftChop(1))); I >= 0) Trial.Steps.push_back({ I, FMath::Clamp(FCString::Atoi(*S.Right(1)), 1, 3), bCalled }); }
			Trial.At = int32(Trial.Steps.size());
			Trial.Again();
		}
		if (Part.Num() > 2) if (const int32 B = T->Craft.blueprint(TCHAR_TO_UTF8(*Part[2])); B >= 0) { if (B != Trial.Blueprint) Trial.Choose(B); bPicking = false; }
		// For pictures: "|koy" lays the matter into every slot that takes it, "|bitir" finishes.
		for (int32 I = 3; I < Part.Num(); ++I)
		{
			if (Part[I] == TEXT("koy")) for (size_t S = 0; S < Trial.Parts.size(); ++S) Into(S);
			if (Part[I] == TEXT("bitir")) Finish();
		}
		Turned();
	}

	virtual void Tick(const FGeometry&, const double, const float) override { if (Seen != Trial.Version * 1000 + Trial.At) Turned(); }
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override { if (Carried < 0) return FReply::Unhandled(); CarriedAt = FVector2f(G.AbsoluteToLocal(E.GetScreenSpacePosition())); Invalidate(EInvalidateWidgetReason::Paint); return FReply::Handled(); }
	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent& E) override
	{
		if (Carried < 0) return FReply::Unhandled();
		const FVector2f P(Table->GetTickSpaceGeometry().AbsoluteToLocal(E.GetScreenSpacePosition()));
		if (FVector2f::Distance(P, FVector2f(X, Y)) < Slab / 2 || P.Y > 840) Lay_(Carried);
		Carried = -1; Invalidate(EInvalidateWidgetReason::Paint);
		return FReply::Handled().ReleaseMouseCapture();
	}
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const override
	{
		const int32 L = SCompoundWidget::OnPaint(Args, G, Cull, Out, Layer, Style, bOn);
		if (Carried < 0) return L;
		const nefes::Good& Good = Town()->Defs.goods[Carried];
		const FSlateBrush* B = Picture(TEXT("mal_") + Say(Good.id));
		FSlateDrawElement::MakeBox(Out, L + 1, G.ToPaintGeometry(FVector2f(72, 72), FSlateLayoutTransform(CarriedAt - 36)), B ? B : Disc(), ESlateDrawEffect::None, B ? FLinearColor::White : Rgb(Good.color));
		return L + 1;
	}

private:
	static float Quarter(int32 E) { static const float Mid[4] = { 135, 225, 315, 45 }; return FMath::DegreesToRadians(Mid[E]); }
	static uint32 Stock() { uint32 K = 1; for (const nefes::Amount& A : Trial.Cost()) K = Mark(K, int(Town()->Town.store[A.good])); return K; }

	// ---- doing
	void Turned() { Seen = Trial.Version * 1000 + Trial.At; const nefes::Substance& S = Trial.Now(); Matter->Show(S); Flower->Set(S.props); Preview(); }
	void Preview()
	{
		if (Pointed >= 0 && !Trial.Mix.empty())
			if (const nefes::Outcome O = Trial.Craft().apply(Trial.Now(), { Pointed, Power }); O.possible) { Flower->Soon(&O.after.props); return; }
		Flower->Soon(nullptr);
	}
	void Point(int32 T, int32 Strength) { Pointed = T; Power = Strength; Preview(); }
	void Work(int32 T, int32 Strength, bool bCalled)
	{
		nefes::Outcome O = Trial.Craft().apply(Trial.Now(), { T, Strength, bCalled });
		if (!O.possible) { Sound(TEXT("yok")); return; }
		nefes::Town& Town_ = Town()->Town;
		const int32 C = O.after.compound;
		const bool bNew = C >= 0 && C != Trial.Now().compound && !Town_.foundCompounds[C];
		Trial.Steps.resize(Trial.At); Trial.Past.resize(Trial.At + 1); Trial.Said.resize(Trial.At + 1);
		Trial.Steps.push_back({ T, Strength, bCalled }); Trial.Past.push_back(O.after); Trial.Said.push_back(O.says);
		Trial.At = int32(Trial.Steps.size()); ++Trial.Version;
		Sound(*(TEXT("teknik_") + Say(Trial.Craft().techniques[T].id)), .7f + .15f * Strength);
		Town_.study(O.after);
		if (bNew) Trial.Found = C;
		Turned();
	}
	void Lay_(int32 Good) { if (Trial.Add(Good)) { Sound(TEXT("koy")); Turned(); } else Sound(TEXT("yok"), .6f); }
	bool Into(size_t Slot)
	{
		const nefes::Substance& S = Trial.Now();
		if (S.empty() || Trial.Craft().fits(S, Trial.Craft().blueprints[Trial.Blueprint].slots[Slot]) < 0) return false;
		Trial.Parts[Slot] = S; ++Trial.Version;
		return true;
	}
	void Finish()
	{
		int32 Made = -1;
		if (!Trial.Full() || !pages::Do(Town()->Town.finish(Trial.Blueprint, Trial.Parts, Made))) return;
		Trial.Made = Made;
		Trial.Choose(Trial.Blueprint);
	}

	// ---- what is written over and under the slab
	TSharedRef<SWidget> Called()
	{
		const nefes::Substance& S = Trial.Now();
		if (S.empty()) return SNew(SBox).Padding(FMargin(0, 8, 0, 0))[Bright(TEXT("The bench is empty"), look::Title(34), Rgb(0xF7ECD4, .75f))];
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		auto Add = [&](const FString& T, const FLinearColor& C, const FString& Why) { Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0)[SNew(SPress).Sound(nullptr).Tip(Why.IsEmpty() ? FMake() : TextTip(T, Why))[SNew(SOverlay) + SOverlay::Slot()[SNew(SImage).Image(Soft_(12)).ColorAndOpacity(Mix(Rgb(0x1E1612), C, .28f).CopyWithNewOpacity(.86f))] + SOverlay::Slot().Padding(11, 2, 11, 4)[Words(T, Bold(16), Mix(C, Cream, .5f))]]]; };
		Add(FormName(S.form), Rgb(0xE9D6B4), FString());
		if (S.heat >= 6) Add(TEXT("glowing"), Rgb(0xFF8A3C), TEXT("Some things only work while it's hot. No rush, time stands still at the bench."));
		else if (S.heat >= 3) Add(TEXT("warm"), Rgb(0xE8A060), FString());
		if (S.wet >= 4) Add(TEXT("wet"), Rgb(0x7FC4E6), FString());
		if (S.marks & nefes::Cracked) Add(TEXT("cracked"), Rgb(0xB8A890), TEXT("A crack is an invitation."));
		for (int T : S.traits) Add(Say(Trial.Craft().traits[T].name), Gold, Say(Trial.Craft().traits[T].note));
		const TSharedRef<SHorizontalBox> Name = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Bright(Say(S.name), look::Title(36), S.compound >= 0 ? Rgb(0xFFD88A) : Cream)];
		if (S.compound >= 0) Name->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(16, 4, 0, 0)[SNew(SPress).Frame(TEXT("fis")).Padding(FMargin(12, 4, 12, 6)).Sound(nullptr).Tip(TextTip(TEXT("Store it"), TEXT("What's on the bench goes into the Storehouse. You can pick it up again later and keep working on it."))).OnPress_Lambda([] { if (pages::Do(Town()->Town.keep(Trial.Now()))) Trial.Clear(); })[Words(TEXT("Store it"), Bold(16))]];
		return SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Name] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Row];
	}
	TSharedRef<SWidget> Told()
	{
		const nefes::Craft& C = Trial.Craft();
		auto Line = [](const FString& S, const FSlateFontInfo& F, const FLinearColor& Color) { const TSharedRef<STextBlock> T = Bright(S, F, Color); T->SetJustification(ETextJustify::Center); return T; };
		const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
		auto Add = [&](TSharedRef<SWidget> L) { V->AddSlot().AutoHeight().HAlign(HAlign_Center)[L]; };
		if (Pointed >= 0)
		{
			const nefes::Technique& T = C.techniques[Pointed];
			if (!C.knows(Pointed, Town()->Town.bond) && !Town()->Town.openTechniques[Pointed])
			{
				Add(Line(Say(T.name), Bold(20), Cream));
				Add(Line(OpensAt(T), Text(18), Rgb(0xE9D6B4)));
				return V;
			}
			if (Trial.Mix.empty()) { Add(Line(Say(T.note), Slant(20), Cream)); return V; }
			const nefes::Outcome O = C.apply(Trial.Now(), { Pointed, Power });
			static const TCHAR* const How[4] = { TEXT(""), TEXT("Gently"), TEXT("Firmly"), TEXT("With all your might") };
			if (!O.possible) Add(Line(Say(O.why), Text(20), Gold));
			else { Add(Line(Say(T.note), Slant(20), Cream)); Add(Line(Tr(Draws(Pointed) ? TEXT("{0}. Hold longer to go harder. Or call it: pull away and draw {1}.") : TEXT("{0}. Hold longer to go harder."), How[Power], ShapeName(ShapeOf(Pointed))), Text(16), Rgb(0xE9D6B4, .8f))); }
			return V;
		}
		if (Trial.Mix.empty())
		{
			Add(Line(Trial.Full() ? TEXT("Every part is there. Finish it whenever you like.") : Trial.Blueprint >= 0 ? TEXT("The little pictures on the right would suit that part. Click one, or try your own luck.") : TEXT("Click something on the shelf to put it on the stone. Trying costs nothing."), Slant(21), Cream));
			return V;
		}
		if (Trial.Used())
		{
			const std::vector<nefes::Slot>& Slots = C.blueprints[Trial.Blueprint].slots;
			size_t Next = 0;
			while (Next < Slots.size() && !Trial.Parts[Next].empty()) ++Next;
			Add(Line(Next < Slots.size() ? Tr(TEXT("That's in place. Next comes the part called “{0}”."), Say(Slots[Next].name)) : FString(TEXT("Every part is there. Finish it whenever you like.")), Slant(21), Cream));
			return V;
		}
		if (!Trial.Said[Trial.At].empty()) Add(Line(Say(Trial.Said[Trial.At]), Slant(21), Cream));
		const std::vector<nefes::Near> Close = C.near(Trial.Now());
		if (!Close.empty() && Trial.Now().compound < 0) Add(Line(Town()->Town.foundCompounds[Close[0].compound] || Close[0].close > .75f ? Say(Close[0].line) : Tr(TEXT("It's starting to look like something: {0}"), Say(Close[0].advice)), Text(18), Rgb(0xFFD88A)));
		else
		{
			const nefes::Slot* Best = nullptr;
			float Most = 12;
			for (size_t I = 0; I < Trial.Parts.size(); ++I)
				if (const nefes::Slot& S = C.blueprints[Trial.Blueprint].slots[I]; Trial.Parts[I].empty()) if (const float Fit = C.fits(Trial.Now(), S); Fit > Most) Most = Fit, Best = &S;
			if (Trial.At == 0 && Trial.Advised >= 0) Add(Line(Tr(TEXT("Now try “{0}” on it."), Say(C.techniques[Trial.Advised].name)), Text(18), Rgb(0xE9D6B4)));
			else if (Best) Add(Line(Tr(TEXT("This would do for “{0}”. Click that part to put it in, or work it some more."), Say(Best->name)), Text(18), Rgb(0xE9D6B4)));
			else if (Trial.At == 0) Add(Line(TEXT("Now click one of the techniques around the stone."), Text(18), Rgb(0xE9D6B4)));
		}
		return V;
	}
	TSharedRef<SWidget> Mixed()
	{
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (size_t I = 0; I < 4; ++I)
		{
			const bool bThere = I < Trial.Mix.size();
			const int32 G = bThere ? Trial.Mix[I].good : -1;
			Row->AddSlot().AutoWidth().Padding(3, 0)
			[
				SNew(SBox).WidthOverride(62).HeightOverride(62)
				[
					SNew(SPress).Frame(TEXT("yuva")).Sound(bThere ? TEXT("al") : nullptr).Tip(bThere ? TextTip(Say(Town()->Defs.goods[G].name), TEXT("Click to take one away. Right-click takes them all.")) : TextTip(FString(), TEXT("You can mix up to four different goods.")))
						.OnPress_Lambda([this, G] { if (G >= 0) { Trial.Less(G); Turned(); } }).OnRight_Lambda([this, G] { if (G >= 0) { for (nefes::Amount& A : Trial.Mix) if (A.good == G) A.n = 1; Trial.Less(G); Turned(); } })
					[
						SNew(SOverlay)
						+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[bThere ? GoodIcon(G, 46) : SNullWidget::NullWidget]
						+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)[bThere ? StaticCastSharedRef<SWidget>(Bright(FString::FromInt(int32(Trial.Mix[I].n)), Bold(19))) : SNullWidget::NullWidget]
					]
				]
			];
		}
		return Row;
	}
	/** The steps as beads on a string: press one to go back to it; those behind it stay until something else is done. */
	TSharedRef<SWidget> Beads()
	{
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		if (Trial.Mix.empty()) return Row;
		const nefes::Craft& C = Trial.Craft();
		constexpr int32 Shown = 8;
		const int32 N = int32(Trial.Steps.size()), From = FMath::Max(0, FMath::Min(Trial.At - 5, N - Shown));
		auto Bead = [&](int32 At, TSharedRef<SWidget> Inside, const FLinearColor& Color, FMake Tip)
		{
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(2, 0)
			[
				SNew(SBox).WidthOverride(46).HeightOverride(46).RenderOpacity(At > Trial.At ? .45f : 1.f)
				[SNew(SPress).Grow(.12f).Sound(TEXT("geri")).Tip(Tip).OnPress_Lambda([this, At] { Trial.At = At; Turned(); })
				[SNew(SOverlay) + SOverlay::Slot()[SNew(SImage).Image(Disc()).ColorAndOpacity(At == Trial.At ? Gold : Mix(Color, Rgb(0x1E1612), .45f))] + SOverlay::Slot().Padding(3)[SNew(SImage).Image(Disc()).ColorAndOpacity(Mix(Rgb(0x2B2522), Color, .35f))] + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Inside]]]
			];
		};
		if (From == 0) Bead(0, Icon(TEXT("si_ambar"), 30), Copper, TextTip(TEXT("Back to the start"), TEXT("The mix before you did anything to it.")));
		else Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0)[Bright(TEXT("…"), Bold(24))];
		for (int32 I = From; I < FMath::Min(N, From + Shown); ++I)
		{
			const nefes::Technique& T = C.techniques[Trial.Steps[I].technique];
			const FString Said = Say(Trial.Said[I + 1]);
			Bead(I + 1, Icon(TEXT("teknik_") + Say(T.id), 32, Element(T.element), Say(T.name)), Trial.Steps[I].called ? Cream : Element(T.element), TextTip(Tr(Trial.Steps[I].called ? TEXT("{0}, strength {1}, called by hand") : TEXT("{0}, strength {1}"), Say(T.name), Trial.Steps[I].strength), Said));
		}
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)[SNew(SPress).Padding(FMargin(8, 6)).Sound(TEXT("geri")).OnPress_Lambda([this] { Trial.Clear(); Turned(); })[Bright(TEXT("Clear"), Text(17), Rgb(0xE9D6B4))]];
		return Row;
	}

	// ---- the shelf at the left
	TSharedRef<SWidget> Shelf()
	{
		const TSharedRef<SWrapBox> Kinds = SNew(SWrapBox).PreferredSize(Left - 46).InnerSlotPadding(FVector2D(5, 5));
		for (int32 I = -1; I < 12; ++I)
			Kinds->AddSlot()[SNew(SPress).Grow(.06f).Sound(TEXT("sec")).OnPress_Lambda([this, I] { Family = I; })
				[SNew(SOverlay) + SOverlay::Slot()[SNew(SImage).Image(Soft_(12)).ColorAndOpacity_Lambda([this, I] { return Family == I ? FSlateColor(Copper) : FSlateColor(Rgb(0x7A5A3C, .14f)); })] + SOverlay::Slot().Padding(10, 3, 10, 5)[SNew(STextBlock).Font(Bold(15)).Text(FText::FromString(Tr(I < 0 ? TEXT("all") : FamilyName(I)))).ColorAndOpacity_Lambda([this, I] { return Family == I ? FSlateColor(Cream) : FSlateColor(Ink); })]]];
		return SNew(SPlate).Padding(FMargin(22, 20, 12, 18))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Words(TEXT("Shelf"), look::Title(32))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 10, 10)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[SNew(SImage).Image(Soft_(12)).ColorAndOpacity(Rgb(0x7A5A3C, .16f)).OnMouseButtonDown_Lambda([this](const FGeometry&, const FPointerEvent&) { return FReply::Handled().SetUserFocus(Field.ToSharedRef()); })]
				+ SOverlay::Slot().Padding(10, 6)
				[
					SNew(SHorizontalBox).Visibility(EVisibility::SelfHitTestInvisible)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).Visibility(EVisibility::HitTestInvisible)[Icon(TEXT("si_ara"), 26)]]
					+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(8, 0, 0, 0)[Quiet(SAssignNew(Field, SEditableText).Font(Text(18)).ColorAndOpacity(Ink).HintText(FText::FromString(Tr(TEXT("Looking for something?")))).OnTextChanged_Lambda([this](const FText& T) { Search = T.ToString(); }).OnTextCommitted_Lambda([](const FText&, ETextCommit::Type) { FSlateApplication::Get().SetAllUserFocusToGameViewport(); }))]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)[Kinds]
			+ SVerticalBox::Slot().FillHeight(1)[Scroll(SNew(SLive).Every(.1f).Sign([this] { uint32 K = Mark(Family, Search); for (const float N : Town()->Town.store) K = Mark(K, int(N)); return K; }).Make([this] { return Goods(); }))]
		];
	}
	TSharedRef<SWidget> Goods()
	{
		UNefesTown* T = Town();
		const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Left - 44).InnerSlotPadding(FVector2D(4, 4));
		int32 N = 0;
		for (const bool bThere : { true, false })               // what we have first, then what we once had
			for (size_t I = 0; I < T->Defs.goods.size(); ++I)
			{
				const nefes::Good& G = T->Defs.goods[I];
				if (!G.bench || G.family.empty() || (T->Town.store[I] >= 1) != bThere || (!bThere && !T->Town.seenGoods[I])) continue;
				if (Family >= 0 && G.family != nefes::FamilyIds[Family]) continue;
				if (!Search.IsEmpty() && !Say(G.name).Contains(Search)) continue;
				++N;
				const int32 Id = int32(I);
				Row->AddSlot()[SNew(SBox).WidthOverride(84).HeightOverride(100).RenderOpacity(bThere ? 1.f : .5f)
				[
					SNew(SPress).Sound(TEXT("al")).Padding(FMargin(2, 5, 2, 0)).Grow(.07f).Tip([Id]() -> TSharedRef<SWidget> { return GoodTip(Id); }).OnPress_Lambda([this, Id] { Lay_(Id); })
						.OnDragOff_Lambda([this, Id](const FPointerEvent& E) -> TSharedPtr<SWidget> { Carried = Id; CarriedAt = FVector2f(GetTickSpaceGeometry().AbsoluteToLocal(E.GetScreenSpacePosition())); Sound(TEXT("al")); return SharedThis(this); })
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SOverlay) + SOverlay::Slot()[GoodIcon(Id, 58)] + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0, 0, -8, -3)[Rimmed(Count(T->Town.store[Id]), 16)]]
						+ SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[Short(Say(G.name))]
					]
				]];
			}
		if (!N) return SNew(SBox).Padding(FMargin(4, 14))[Lines(TEXT("Nothing here. Maybe tomorrow's boat brings some."), Left - 70, Slant(18), Soft)];
		return Row;
	}
	static TSharedRef<SWidget> Short(const FString& S) { const TSharedRef<STextBlock> T = Lines(S, 84, Text(14.5f)); T->SetJustification(ETextJustify::Center); T->SetLineHeightPercentage(.86f); return T; }

	// ---- the pattern at the right
	TSharedRef<SWidget> Patterns()
	{
		const nefes::Craft& C = Trial.Craft();
		const nefes::Town& T = Town()->Town;
		const TSharedRef<SWrapBox> Row = SNew(SWrapBox).PreferredSize(Right - 50).InnerSlotPadding(FVector2D(6, 6));
		// First what the shelf is enough for, then what still wants something, then the shadows.
		for (int32 Rank = 0; Rank < 3; ++Rank)
			for (size_t I = 0; I < C.blueprints.size(); ++I)
			{
				const bool bOpen = T.openBlueprints[I] != 0;
				const nefes::Blueprint& B = C.blueprints[I];
				const int32 Id = int32(I), Lacks = bOpen ? Chances()[Id].IndexOfByPredicate([](const TArray<FSuits>& S) { return S.IsEmpty(); }) : -1;
				if (Rank != (!bOpen ? 2 : Lacks >= 0 ? 1 : 0)) continue;
				const FString Tip = !bOpen ? OpensAt(B.folk, B.bond) : Lacks < 0 ? Say(B.note) : Say(B.note) + TEXT(" ") + Tr(TEXT("Nothing on the shelf suits its part “{0}” yet."), Say(B.slots[Lacks].name));
				Row->AddSlot()[SNew(SBox).WidthOverride(102).HeightOverride(112)[SNew(SPress).On(bOpen).Padding(FMargin(2, 4)).Tip(TextTip(Say(B.name), Tip)).OnPress_Lambda([this, Id] { Trial.Choose(Id); bPicking = false; })
				[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SBox).RenderOpacity(Rank == 0 ? 1.f : Rank == 1 ? .62f : .3f)[Icon(TEXT("kalip_") + Say(B.id), 68, Folk(B.folk), Say(B.name))]] + SVerticalBox::Slot().FillHeight(1).HAlign(HAlign_Center).VAlign(VAlign_Center)[Short(Say(B.name))]]]];
			}
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[Words(TEXT("What shall we make?"), look::Title(32))]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 10)[Lines(TEXT("Pick a blueprint, or just play around. That counts as work, too."), Right - 60, Slant(18), Soft)]
			+ SVerticalBox::Slot().FillHeight(1)[Scroll(Row)];
	}
	TSharedRef<SWidget> Piece()
	{
		const nefes::Craft& C = Trial.Craft();
		const nefes::Blueprint& B = C.blueprints[Trial.Blueprint];
		constexpr float Width = Right - 50;
		const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
		V->AddSlot().AutoHeight()
		[
			SNew(SPress).Padding(FMargin(4)).Grow(.015f).Sound(TEXT("kagit")).Tip(TextTip(FString(), TEXT("Pick another blueprint."))).OnPress_Lambda([this] { bPicking = true; })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth()[Icon(TEXT("kalip_") + Say(B.id), 78, Folk(B.folk), Say(B.name))]
				+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(12, 0, 0, 0)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Lines(Say(B.name), Width - 100, look::Title(28))] + SVerticalBox::Slot().AutoHeight()[Lines(Say(B.note), Width - 100, Slant(16), Soft)]]
			]
		];
		V->AddSlot().AutoHeight().Padding(0, 6, 0, 6)[Rule(Width)];
		const nefes::Substance& Now = Trial.Now();
		const bool bIdle = Now.empty() || Trial.Used();
		bool bTold = false;
		for (size_t I = 0; I < B.slots.size(); ++I)
		{
			const nefes::Slot& S = B.slots[I];
			const nefes::Substance& In = Trial.Parts[I];
			float Fit = Now.empty() ? -2 : C.fits(Now, S);
			const float Is = In.empty() ? -1 : C.fits(In, S);
			if (Fit < 0 && bIdle) Fit = -2;
			TArray<FString> Shapes, Stuffs;
			if (Fit == -1) for (int32 K = 0; K < 12; ++K) if (S.families >> K & 1) Stuffs.Add(Tr(FamilyName(K)));
			for (nefes::Form F : S.forms) Shapes.Add(Tr(FormName(F)));
			const FString Forms = Listed(Shapes, TEXT("or"));
			FString Say_ = !In.empty() ? Say(In.name) : Fit == -2 ? (Forms.IsEmpty() ? FString(TEXT("takes anything")) : Tr(TEXT("takes {0}"), Forms)) : Fit < 0 ? Tr(Stuffs.IsEmpty() ? TEXT("takes {0}") : TEXT("takes {0}, made of {1}"), Forms, Listed(Stuffs, TEXT("or"))) : Fit < 12 ? FString(TEXT("what's on the bench hardly fits")) : Tr(TEXT("what's on the bench fits {0}"), FMath::RoundToInt(Fit));
			const FString Miss = Say(!In.empty() ? C.wish(In, S) : Fit >= 0 ? C.wish(Now, S) : std::string());       // what does not go in at all is answered by the pictures below
			V->AddSlot().AutoHeight().Padding(0, 3)
			[
				SNew(SPress).Padding(FMargin(6, 7)).Grow(.015f).Sound(nullptr).OnOver_Lambda([this, S](bool bOver) { Flower->Want(bOver ? &S : nullptr); })
					.OnPress_Lambda([this, I] { Sound(Into(I) ? TEXT("koy") : TEXT("yok")); }).OnRight_Lambda([I] { Trial.Parts[I] = {}; ++Trial.Version; })
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()[SNew(SBox).WidthOverride(62).HeightOverride(62).Padding(5)[SNew(SPlate).Frame(TEXT("yuva")).Solid(false).Padding(FMargin(2))[In.empty() ? SNullWidget::NullWidget : StaticCastSharedRef<SWidget>(SNew(SMatter).Of(In))]]]
						+ SOverlay::Slot()[SNew(SGauge).Size(62).Thick(6).Color(Is >= 0 ? Grade(Is) : Rgb(0xAE7550, .7f)).Track(Rgb(0x7A5A3C, .2f)).Value(FMath::Max(Is >= 0 ? Is : Fit, 0.f) / 100)]
						+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[In.empty() ? StaticCastSharedRef<SWidget>(Words(Fit >= 0 ? TEXT("+") : TEXT(""), look::Title(28), Soft)) : StaticCastSharedRef<SWidget>(Bright(FString::FromInt(FMath::RoundToInt(Is)), Bold(18)))]
					]
					+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center).Padding(12, 0, 0, 0)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[Words(Say(S.name), Bold(19))]
						+ SVerticalBox::Slot().AutoHeight()[Lines(Say_, Width - 90, Text(16), In.empty() ? Soft : Mix(Ink, Leaf, .5f))]
						+ SVerticalBox::Slot().AutoHeight()[Miss.IsEmpty() ? SNullWidget::NullWidget : StaticCastSharedRef<SWidget>(Lines(Miss, Width - 90, Slant(15.5f), Rgb(0xA0642C)))]
					]
				]
			];
			// Matter without a name only goes so far; the notebook may know where to look on. One part at a time.
			if (const int32 Riddle = !bTold && In.compound < 0 ? Town()->Town.riddleFor(S) : -1; Riddle >= 0)
			{
				bTold = true;
				V->AddSlot().AutoHeight().Padding(80, 0, 0, 4)[SNew(SPress).Padding(FMargin(2, 1)).Tip(TextTip(TEXT("A riddle for this part"), Say(C.compounds[Riddle].hint))).OnPress_Lambda([Riddle] { pages::Go(TEXT("defter:bilesikler=") + FString::FromInt(Riddle)); })[Words(TEXT("The notebook has a riddle"), Slant(15.5f), Mix(Ink, Leaf, .5f))]];
			}
			if (Fit >= 0 || !In.empty()) continue;
			// What on the shelf would suit it, and what to do with it first.
			const TArray<FSuits>& Suits = Chances()[Trial.Blueprint][int32(I)];
			const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
			for (int32 K = 0; K < FMath::Min(Suits.Num(), 5); ++K)
			{
				const FSuits Suit = Suits[K];
				const nefes::Technique* Q = Suit.Technique < 0 ? nullptr : &C.techniques[Suit.Technique];
				Row->AddSlot().AutoWidth()
				[
					SNew(SPress).Padding(FMargin(3, 2)).Grow(.1f).Sound(nullptr).Tip(TextTip(Say(Town()->Defs.goods[Suit.Good].name), Q ? Tr(TEXT("Try the technique “{0}” on it."), Say(Q->name)) : FString(TEXT("Good as it is."))))
						.OnPress_Lambda([this, Suit] { if (!Trial.Mix.empty()) Trial.Clear(); Lay_(Suit.Good); Trial.Advised = Suit.Technique; })
					[
						SNew(SOverlay)
						+ SOverlay::Slot().Padding(0, 0, Q ? 9 : 0, 0)[GoodIcon(Suit.Good, 38)]
						+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)[Q ? Icon(TEXT("teknik_") + Say(Q->id), 21, Element(Q->element), Say(Q->name)) : SNullWidget::NullWidget]
					]
				];
			}
			V->AddSlot().AutoHeight().Padding(80, 0, 0, 6)[Suits.IsEmpty() ? StaticCastSharedRef<SWidget>(Lines(TEXT("Nothing on the shelf suits it yet."), Width - 90, Slant(15.5f), Rgb(0xA0642C))) : Row];
		}
		V->AddSlot().FillHeight(1)[SNullWidget::NullWidget];
		if (Algo::AnyOf(Trial.Parts, [](const nefes::Substance& S) { return !S.empty(); }))
		{
			const std::vector<nefes::Amount> Cost = Trial.Cost();
			const bool bFull = Trial.Full(), bEnough = Trial.Enough(Cost);
			V->AddSlot().AutoHeight().Padding(0, 4, 0, 6)[Rule(Width)];
			if (bFull)
			{
				const nefes::Item Item = C.assemble(Trial.Blueprint, Trial.Parts);
				V->AddSlot().AutoHeight()[Lines(Say(Item.name), Width, look::Title(26))];
				V->AddSlot().AutoHeight()[Words(Tr(TEXT("{0}, {1}"), Say(nefes::gradeOf(Item.quality)), FMath::RoundToInt(Item.quality)), Bold(18), Mix(Grade(Item.quality), Ink, .3f))];
				const TSharedRef<SWrapBox> Traits = SNew(SWrapBox).PreferredSize(Width).InnerSlotPadding(FVector2D(5, 5));
				for (int X_ : Item.traits) Traits->AddSlot()[Chip(Say(C.traits[X_].name), Gold, 15)];
				if (Item.unity != nefes::Union::None) Traits->AddSlot()[Chip(UnionName(Item.unity), Union(Item.unity), 15)];
				V->AddSlot().AutoHeight().Padding(0, 5)[Traits];
			}
			const TSharedRef<SWrapBox> Pay = SNew(SWrapBox).PreferredSize(Width).InnerSlotPadding(FVector2D(0, 4));
			for (const nefes::Amount& A : Cost) Pay->AddSlot()[Amounts({ A }, 26, true)];
			V->AddSlot().AutoHeight().Padding(0, 5, 0, 10)[Pay];
			V->AddSlot().AutoHeight().HAlign(HAlign_Center)[TextButton(!bFull ? TEXT("A part is missing") : bEnough ? TEXT("Finish") : TEXT("Not enough goods"), FSimpleDelegate::CreateLambda([this] { Finish(); }), TEXT("bakir"), bFull && bEnough, 25)];
		}
		return V;
	}
	static FLinearColor Grade(float Q) { return Q < 40 ? Rgb(0xA08468) : Q < 65 ? Rgb(0xAE7550) : Q < 88 ? Rgb(0x6E9A4A) : Rgb(0xD0A050); }

	// ---- the small feasts
	TSharedRef<SWidget> Night(TSharedRef<SWidget> What, TFunction<void()> Then)
	{
		return SNew(SOverlay)
			+ SOverlay::Slot()[SNew(SImage).Image(Soft_(20)).ColorAndOpacity(Rgb(0x1A0E07, .74f)).OnMouseButtonDown_Lambda([Then](const FGeometry&, const FPointerEvent&) { Then(); return FReply::Handled(); })]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0, 0, 0, 170)[SNew(SRays).Size(820)]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[What];
	}
	TSharedRef<SWidget> Eureka()
	{
		const nefes::Compound& C = Trial.Craft().compounds[Trial.Found];
		auto Then = [] { Trial.Found = -1; Sound(TEXT("kagit")); };
		const TSharedRef<STextBlock> Note = Lines(Say(C.note), 560, Slant(23), Rgb(0xF3DFBC));
		Note->SetJustification(ETextJustify::Center);
		return Night(SNew(SAppear).From(FVector2f(0, 40))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SBox).WidthOverride(230).HeightOverride(230)[SNew(SMatter).Of(Trial.Now())]]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 20, 0, 0)[Bright(TEXT("You found something new"), Text(22), Rgb(0xFFD88A))]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Bright(Say(C.name), look::Title(76))]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4, 0, 26)[Note]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[TextButton(TEXT("Write it down"), FSimpleDelegate::CreateLambda([Then] { Then(); }), TEXT("bakir"), true, 24, nullptr)]
		], Then);
	}
	TSharedRef<SWidget> Feast()
	{
		UNefesTown* T = Town();
		const int32 Id = Trial.Made;
		const nefes::Item* I = T->Town.item(Id);
		if (!I) return SNullWidget::NullWidget;
		auto Then = [] { Trial.Made = -1; ++Trial.Version; };
		const TSharedRef<SHorizontalBox> Traits = SNew(SHorizontalBox);
		float Late = .7f;
		for (int X_ : I->traits) Traits->AddSlot().AutoWidth().Padding(6, 0)[SNew(SAppear).Delay(Late += .14f).From(FVector2f(0, 16))[SNew(SPlate).Frame(TEXT("fis")).Solid(false).Padding(FMargin(16, 5, 16, 7))[Words(Say(Trial.Craft().traits[X_].name), Bold(19))]]];
		const TSharedRef<SEditableText> Name = SNew(SEditableText).Font(look::Title(58)).ColorAndOpacity(Cream).Justification(ETextJustify::Center).Text(FText::FromString(Say(I->name))).SelectAllTextWhenFocused(true)
			.OnTextCommitted_Lambda([T, Id](const FText& S, ETextCommit::Type How) { const FString N = S.ToString().TrimStartAndEnd().Left(48); if (How != ETextCommit::OnCleared && !N.IsEmpty()) T->Town.rename(Id, TCHAR_TO_UTF8(*N)); if (How == ETextCommit::OnEnter) { Sound(TEXT("yaz")); FSlateApplication::Get().SetAllUserFocusToGameViewport(); } });
		return Night(SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SAppear).From(FVector2f(0, 90))
				[SNew(SOverlay) + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[ItemIcon(*I, 240)] + SOverlay::Slot()[SNew(SGauge).Size(300).Thick(9).Color(Grade(I->quality)).Track(Rgb(0xF7ECD4, .12f)).Value_Lambda([Q = I->quality / 100, T0 = FSlateApplication::Get().GetCurrentTime()] { return FSlateApplication::Get().GetCurrentTime() - T0 < .45 ? 0.f : Q; })]]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 14, 0, 0)[SNew(SAppear).Delay(.35f)[Bright(Tr(TEXT("{0}, {1}"), Say(nefes::gradeOf(I->quality)), FMath::RoundToInt(I->quality)), look::Title(30), Mix(Grade(I->quality), Cream, .5f))]]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SAppear).Delay(.5f)[SNew(SBox).MinDesiredWidth(700)[Quiet(Name)]]]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SAppear).Delay(.6f)[Words(TEXT("Don't like the name? Click it and change it."), Text(17), Rgb(0xE9D6B4, .75f))]]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 18, 0, 26)[Traits]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SAppear).Delay(.9f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(10, 0)[TextButton(TEXT("Put it on the shelf"), FSimpleDelegate::CreateLambda([Then] { Then(); }), TEXT("bakir"), true, 23, TEXT("koy"))]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0)[ListenButton(Id)]
				+ SHorizontalBox::Slot().AutoWidth().Padding(10, 0)[TextButton(TEXT("Back to the valley"), FSimpleDelegate::CreateLambda([Then] { Then(); pages::Go(TEXT("kapat")); }), TEXT("dugme"), true, 23)]
			]], Then);
	}

	TSharedPtr<SFlower> Flower;
	TSharedPtr<SMatter> Matter;
	TSharedPtr<SBox> Table;
	TSharedPtr<SEditableText> Field;
	FSlateBrush Bench;
	FString Search;
	FVector2f CarriedAt;
	int32 Family = -1, Pointed = -1, Power = 1, Carried = -1, Seen = -1;
	bool bPicking = Trial.Blueprint < 0;
};

TSharedRef<SWidget> pages::Bench(const FString& With)
{
	Trial.Made = Trial.Found = -1;
	const TSharedRef<SBench> B = SNew(SBench);
	if (!With.IsEmpty()) B->Lay(With);
	return B;
}
