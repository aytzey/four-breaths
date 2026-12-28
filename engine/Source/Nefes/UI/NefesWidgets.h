#pragma once
#include "Algo/AllOf.h"
#include "Algo/AnyOf.h"
#include "Algo/NoneOf.h"
#include "UI/NefesStyle.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class STextBlock;
using FMake = TFunction<TSharedRef<SWidget>()>;

/** The pieces every page is made of. */
class UMaterialInstanceDynamic;
namespace look
{
/** Soft movement toward a goal: quick, with a little life in it. */
struct FSpring
{
	float X = 0, V = 0;
	float To(float Goal, float Dt, float Stiff = 420, float Damp = 30) { Dt = FMath::Min(Dt, .033f); V += ((Goal - X) * Stiff - V * Damp) * Dt; return X += V * Dt; }
	bool Rests(float Goal) const { return FMath::Abs(Goal - X) < .002f && FMath::Abs(V) < .02f; }
};

void DrawFrame(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, const FPanel& F, const FLinearColor& Tint = FLinearColor::White);
void DrawArc(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, FVector2f Middle, float Radius, float From, float To, const FLinearColor& Color, float Thick);     // in turns, 0 at the top, to the right
const FSlateBrush* Disc();                                // white, to be tinted
const FSlateBrush* Soft_(float Radius);                   // a rounded box, white; 6, 12 or 20

TSharedRef<STextBlock> Words(const FString& S, const FSlateFontInfo& Font, const FLinearColor& Color = Ink);
TSharedRef<STextBlock> Lines(const FString& S, float Width, const FSlateFontInfo& Font, const FLinearColor& Color = Ink);      // breaks at Width
/** A picture, or a round token with the first letter as long as there is none. */
TSharedRef<SWidget> Icon(const FString& Picture, float Size, const FLinearColor& Color = Copper, const FString& Name = FString());
TSharedRef<SWidget> GoodIcon(int32 Good, float Size);
TSharedRef<SWidget> ItemIcon(const nefes::Item& I, float Size);
const FSlateBrush* FacePicture(const nefes::Person& P);
TSharedRef<SWidget> Face(const nefes::Person& P, float Size);
/** "Listen", for a piece that has a voice; nothing for one that has none. */
TSharedRef<SWidget> ListenButton(int32 Item);
TSharedRef<SWidget> BuildingIcon(const nefes::BuildingDef& D, float Size);
/** Goods with their numbers in a row; `bHave`: those the store cannot give are paler and say how many are there. */
/** The goods of "Into the storehouse: 10 logs, 4 pearls." (Core/Story.cpp), taken off the end of a text; empty when there are none. */
std::vector<nefes::Amount> TakeGoods(FString& Text);
/** What of a good is needed; where there is less, the sign says whether it can be had: red with "!" not at all, "?" the Keeper has to see to something first, plain when people fetch it. In the calm game all that is missing is red. bThere: how much there is stands before it. */
TSharedRef<STextBlock> Price(const nefes::Amount& A, const FSlateFontInfo& Font, const FLinearColor& Color = Ink, bool bThere = false);
/** One line for each good there isn't enough of: where it comes from (Core/Yards.h: sourceOf). Nothing in the calm game; false when there was nothing to say. */
bool Whence(SVerticalBox& V, const std::vector<nefes::Amount>& Cost, float Wide);
TSharedRef<SWidget> Amounts(const std::vector<nefes::Amount>& All, float Size = 26, bool bHave = false, const FLinearColor& Color = Ink);
TSharedRef<SWidget> Chip(const FString& S, const FLinearColor& Color, float Size = 16);      // a small coloured label
TSharedRef<SWidget> Rule(float Width);                    // a thin line across paper

/** What a good is, for the slip beside the pointer. */
TSharedRef<SWidget> GoodTip(int32 Good);
/** Where one gets it, in a sentence. */
FString GoodFrom(int32 Good);
TSharedRef<SWidget> ItemTip(int32 Item);
FMake TextTip(const FString& Head, const FString& Body);
}

/** Paper, wood or copper with something on it. Clicks end here. */
class SPlate : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPlate) : _Frame(TEXT("kagit")), _Tint(FLinearColor::White), _Padding(FMargin(28)), _Solid(true) {}
		SLATE_ARGUMENT(FName, Frame)
		SLATE_ARGUMENT(FLinearColor, Tint)
		SLATE_ARGUMENT(FMargin, Padding)
		SLATE_ARGUMENT(bool, Solid)
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()
	void Construct(const FArguments& A);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const override;
	virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual FReply OnMouseButtonDoubleClick(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual FReply OnMouseWheel(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
private:
	const look::FPanel* Frame = nullptr;
	FLinearColor Tint;
};

/** Everything that can be pressed. Never takes the keyboard, so that Space and the letters stay with the world. */
class SPress : public SCompoundWidget
{
public:
	DECLARE_DELEGATE_OneParam(FOver, bool);
	DECLARE_DELEGATE_RetVal_OneParam(TSharedPtr<SWidget>, FDragOff, const FPointerEvent&);      // pulled away while pressed: who carries it on?
	SLATE_BEGIN_ARGS(SPress) : _Frame(NAME_None), _Tint(FLinearColor::White), _Padding(FMargin(0)), _Grow(.04f), _On(true), _Chosen(false), _Sound(TEXT("tik")) {}
		SLATE_ARGUMENT(FName, Frame)
		SLATE_ARGUMENT(FLinearColor, Tint)
		SLATE_ARGUMENT(FMargin, Padding)
		SLATE_ARGUMENT(float, Grow)
		SLATE_ATTRIBUTE(bool, On)
		SLATE_ATTRIBUTE(bool, Chosen)
		SLATE_ARGUMENT(const TCHAR*, Sound)
		SLATE_ARGUMENT(FMake, Tip)
		SLATE_EVENT(FSimpleDelegate, OnPress)
		SLATE_EVENT(FSimpleDelegate, OnRight)
		SLATE_EVENT(FOver, OnOver)
		SLATE_EVENT(FDragOff, OnDragOff)
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()
	void Construct(const FArguments& A);
	virtual ~SPress();
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const override;
	virtual void Tick(const FGeometry& G, const double Now, const float Dt) override;
	virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent& E) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& G, const FPointerEvent& E) override { return OnMouseButtonDown(G, E); }
	virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override;
	virtual void OnMouseEnter(const FGeometry& G, const FPointerEvent& E) override;
	virtual void OnMouseLeave(const FPointerEvent& E) override;
	virtual void OnMouseCaptureLost(const FCaptureLostEvent&) override { bDown = false; }
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override { return FCursorReply::Cursor(On.Get() ? EMouseCursor::Hand : EMouseCursor::Default); }
protected:
	TAttribute<bool> On, Chosen;
	bool bDown = false, bWasOn = true, bWasChosen = false;
private:
	const look::FPanel* Frame = nullptr;
	FLinearColor Tint;
	float Grow = 0;
	const TCHAR* Noise = nullptr;
	FMake Tip;
	FSimpleDelegate Press, Right;
	FOver Over;
	FDragOff DragOff;
	FVector2f DownAt;
	look::FSpring Lift, Sink;
};

/** Builds its content anew when the number that `Sign` gives has changed; asked some times a second. */
class SLive : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SLive) : _Every(.12f) {}
		SLATE_ARGUMENT(TFunction<uint32()>, Sign)
		SLATE_ARGUMENT(FMake, Make)
		SLATE_ARGUMENT(float, Every)
	SLATE_END_ARGS()
	void Construct(const FArguments& A);
	virtual void Tick(const FGeometry& G, const double Now, const float Dt) override;
private:
	TFunction<uint32()> Sign;
	FMake Make;
	uint32 Last = 0;
	float Every = 0, Wait = 0;
};

/** A copper knob on a line of ink with a few notches. */
class SNotches : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SNotches) : _At(0) {}
		SLATE_ARGUMENT(TArray<FString>, Names)
		SLATE_ARGUMENT(int32, At)
		SLATE_ARGUMENT(TFunction<void(int32)>, Moved)
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { Names = A._Names; At = A._At; Knob.X = At; Moved = A._Moved; SetCanTick(true); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(400, 72); }
	virtual void Tick(const FGeometry&, const double, const float Dt) override { if (!Knob.Rests(At)) { Knob.To(At, Dt, 320, 26); Invalidate(EInvalidateWidgetReason::Paint); } }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override { To(G, E); return FReply::Handled().CaptureMouse(AsShared()); }
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override { if (!HasMouseCapture()) return FReply::Unhandled(); To(G, E); return FReply::Handled(); }
	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override { return FReply::Handled().ReleaseMouseCapture(); }
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override { return FCursorReply::Cursor(EMouseCursor::Hand); }
private:
	static constexpr float Side = 56;
	void To(const FGeometry& G, const FPointerEvent& E);
	TArray<FString> Names;
	int32 At = 0;
	look::FSpring Knob;
	TFunction<void(int32)> Moved;
};
/** Slides and fades in. */
class SAppear : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAppear) : _From(FVector2f(0, 24)), _Delay(0), _Small(1) {}
		SLATE_ARGUMENT(FVector2f, From)
		SLATE_ARGUMENT(float, Delay)
		SLATE_ARGUMENT(float, Small)                      // how big it is when it starts; it unfolds downward from its middle
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()
	void Construct(const FArguments& A);
	virtual void Tick(const FGeometry& G, const double Now, const float Dt) override;
	/** Fades away; Gone() says when. */
	void Leave() { bLeaving = true; SetCanTick(true); SetVisibility(EVisibility::HitTestInvisible); }
	bool Gone() const { return bLeaving && Fade <= 0; }
private:
	FVector2f From;
	float Delay = 0, Small = 1, Fade = 0;
	look::FSpring In;
	bool bLeaving = false;
};

/** A ring that fills. */
class SGauge : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SGauge) : _Size(48), _Thick(5), _Color(look::Copper), _Track(look::Rgb(0x2A1C12, .45f)) {}
		SLATE_ATTRIBUTE(float, Value)                     // 0 to 1
		SLATE_ARGUMENT(float, Size)
		SLATE_ARGUMENT(float, Thick)
		SLATE_ARGUMENT(FLinearColor, Color)
		SLATE_ARGUMENT(FLinearColor, Track)
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { Value = A._Value; Size = A._Size; Thick = A._Thick; Color = A._Color; Track = A._Track; SetVisibility(EVisibility::HitTestInvisible); SetCanTick(true); Shown = Value.Get(0); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Size, Size); }
	virtual void Tick(const FGeometry&, const double, const float Dt) override { const float V = Value.Get(0); if (FMath::Abs(V - Shown) < 1e-4f) return; Shown += (V - Shown) * (1 - FMath::Exp(-Dt * 6)); Invalidate(EInvalidateWidgetReason::Paint); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const override;
private:
	TAttribute<float> Value;
	float Size = 48, Thick = 5, Shown = 0;
	FLinearColor Color, Track;
};

/** A matter as a small solid that the material Madde works out from its form, colour, shine and heat. When it becomes another, the form flows over. */
class SMatter : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMatter) {}
		SLATE_ARGUMENT(nefes::Substance, Of)
	SLATE_END_ARGS()
	void Construct(const FArguments& A);
	void Show(const nefes::Substance& S);
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(64, 64); }
	virtual void Tick(const FGeometry& G, const double Time, const float Dt) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const override;
private:
	struct FMatter { FLinearColor Color = FLinearColor::White; float Gloss = 0, Heat = 0, Hard = 0, Wet = 0, Crack = 0; } Now, Goal;
	void Paint_();
	TStrongObjectPtr<UMaterialInstanceDynamic> Own;
	FSlateBrush Brush;
	int32 From = 0, To = 0;
	float Turn = 1, In = 0, Kick = 0;
	bool bThere = false;
};

/** The eight qualities as petals. `Soon` lays the line of what would come over them, `Want` in gold what is wished for. */
class SFlower : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFlower) : _Radius(90), _Core(14), _Names(true), _Color(look::Ink), _Font(15) , _Now{} {}
		SLATE_ARGUMENT(float, Radius)
		SLATE_ARGUMENT(float, Core)                       // where the petals begin
		SLATE_ARGUMENT(bool, Names)
		SLATE_ARGUMENT(FLinearColor, Color)               // of the names
		SLATE_ARGUMENT(float, Font)
		SLATE_ARGUMENT(nefes::Props, Now)
	SLATE_END_ARGS()
	void Construct(const FArguments& A);
	virtual FVector2D ComputeDesiredSize(float) const override { const float S = (Radius + (bNames ? Font * 3.6f : 2)) * 2; return FVector2D(S, bNames ? (Radius + Font * 1.7f) * 2 : S); }
	virtual void Tick(const FGeometry&, const double, const float Dt) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const override;
	void Set(const nefes::Props& P) { Now = P; Invalidate(EInvalidateWidgetReason::Paint); }
	void Soon(const nefes::Props* P) { bSoon = P != nullptr; if (P) Next = *P; Invalidate(EInvalidateWidgetReason::Paint); }
	void Want(const nefes::Slot* S) { bWant = S != nullptr; if (S) Slot = *S; Invalidate(EInvalidateWidgetReason::Paint); }
private:
	nefes::Props Now{}, Next{};
	nefes::Slot Slot;
	bool bSoon = false, bWant = false, bNames = true;
	float Radius = 90, Core = 14, Font = 15, SoonIn = 0, WantIn = 0;
	FLinearColor Color;
	look::FSpring Petal[8], Ghost[8];
};

/** The slip beside the pointer: one for everything, over everything. */
class STips : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(STips) {}
	SLATE_END_ARGS()
	void Construct(const FArguments& A);
	virtual void Tick(const FGeometry& G, const double Now, const float Dt) override;
	virtual void OnArrangeChildren(const FGeometry& G, FArrangedChildren& Out) const override;
	static void Show(const TSharedRef<SWidget>& From, const FMake& Make);
	static void Hide(const SWidget* From);
private:
	TWeakPtr<SWidget> From;
	const SWidget* Key = nullptr;
	FMake Make;
	float Wait = 0, Warm = 0;
	FVector2D Mouse = FVector2D::ZeroVector;               // where it was in the last frame
	bool bUp = false, bRests = false;                      // bRests: the thing came to the mouse, not the mouse to the thing; it says nothing until the mouse moves
};

/** A wooden, copper or paper button with words. */
TSharedRef<SWidget> TextButton(const FString& Label, FSimpleDelegate Press, FName Frame = TEXT("dugme"), TAttribute<bool> On = true, float Size = 22, const TCHAR* Sound = TEXT("tik"), FMake Tip = nullptr);
/** A round button with a picture, as on the dock. */
TSharedRef<SWidget> RoundButton(const FString& Picture, float Size, FSimpleDelegate Press, FMake Tip = nullptr, TAttribute<bool> Chosen = false);
/** The small round one that closes a page. */
TSharedRef<SWidget> CloseButton();
/** The top of a card: a picture, a name, and what it is (NefesCards.cpp). */
TSharedRef<SWidget> CardHead(TSharedRef<SWidget> Picture, const FString& Name, const FString& Under);
/** Round a line one can write in: what is typed there reaches no shortcut, Escape gives the keys back to the game. */
TSharedRef<SWidget> Quiet(const TSharedRef<SWidget>& Field);
/** Dark letters with a rim of paper, readable on top of a picture. */
TSharedRef<STextBlock> Rimmed(const FString& S, float Size);
/** Scrolls, with a thin copper bar. */
TSharedRef<SWidget> Scroll(const TSharedRef<SWidget>& Content, bool bSideways = false);
