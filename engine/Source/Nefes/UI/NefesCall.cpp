#include "Core/Story.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/NefesTown.h"
#include "GameFramework/PlayerController.h"
#include "Layout/ArrangedChildren.h"
#include "Rendering/DrawElements.h"
#include "UI/NefesPages.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

/** Calling (docs/CALLING.md): the ring of twelve around the cursor, what the hand shows on the ground while it calls, and the board that says what it holds. */
using namespace look;

static bool bRing = false;                                 // the ring is open
static float Held = -1;                                    // seconds V is down since it opened the ring; below 0: it was let go
static int32 Over = -1;                                    // the calling the mouse points at

static bool Knows(int32 I) { const nefes::Town& T = Town()->Town; return T.callings.size() > size_t(I) && T.callings[I].known; }
/** How far it has rested, 0 to 1. */
static float Rested(int32 I)
{
	const nefes::Town& T = Town()->Town;
	const double Left = (T.callings[I].ready - T.day) * 360;
	return Left <= 0 ? 1 : FMath::Clamp(1 - float(Left) / FMath::Max(T.defs->callings[I].rest, 1.f), 0.f, .99f);
}
/** Twelve at the same distance, three of a breath side by side where it lies in the valley: a tray of pictures, not a wheel of four colors (docs/CALLING.md). In radians, 0 at the top. */
static float Place_(int32 I)
{
	static const float Mid[4] = { 135, 225, 315, 45 };
	const std::vector<nefes::CallingDef>& All = Town()->Defs.callings;
	int32 Nth = 0;
	for (int32 K = 0; K < I; ++K) Nth += All[K].folk == All[I].folk;
	return FMath::DegreesToRadians(Mid[FMath::Min(int32(All[I].folk), 3)] + (Nth - 1) * 30);
}
static FString Picture_(int32 I) { return TEXT("cagri_") + Say(Town()->Defs.callings[I].id); }

bool pages::Hold(int32 I)
{
	UNefesTown* T = Town();
	if (!T->Defs.callings.size() || I < 0 || I >= int32(T->Defs.callings.size())) return false;
	if (const std::string Why = T->Town.mayCall(I, {}); !Why.empty()) { if (bRing) Sound(TEXT("yok"), .6f); else Do(Why); return false; }       // the ring says it in its middle
	if (!pages::Open.IsEmpty()) pages::Go(TEXT("kapat"));
	T->PickedBuilding = T->PickedPerson = -1;
	T->Hand = ENefesHand::Call; T->HandCalling = I; T->Drawn.clear();
	bRing = false; Sound(TEXT("al"));
	return true;
}
bool pages::Ringing() { return bRing; }
void pages::Come()
{
	UNefesTown* T = Town();
	if (!Open.IsEmpty()) Go(TEXT("kapat"));
	See(T->Town.land.hearthX + 2.5f, T->Town.land.hearthY + 2.5f);
	nefes::storyCome(T->Town);
}
void pages::Ring(bool bOpen, bool bKey)
{
	if (bRing == bOpen) return;
	bRing = bOpen; Over = -1; Held = bOpen && bKey ? 0 : -1;
	if (bOpen) { Town()->Hand = ENefesHand::Look; Town()->Drawn.clear(); }
	Sound(bOpen ? TEXT("sec") : TEXT("kapat"), .8f);
}
/** V is let go: whoever held it and points at something means that; a short tap leaves the ring open. */
void pages::RingLet()
{
	if (Held > .25f && Over >= 0 && !Hold(Over)) { Held = -1; return; }
	if (Held > .6f && bRing) Ring(false);
	Held = -1;
}
/** The next calling of this folk that can be called now, after the one in the hand. */
void pages::RingPick(int32 Folk)
{
	const std::vector<nefes::CallingDef>& All = Town()->Defs.callings;
	const int32 N = int32(All.size()), From = Town()->Hand == ENefesHand::Call ? Town()->HandCalling : -1;
	for (int32 K = 1; K <= N; ++K) if (const int32 I = (From + K + N) % N; int32(All[I].folk) == Folk && Knows(I) && Rested(I) >= 1) { Hold(I); return; }
	Sound(TEXT("yok"), .6f);
}

/** The twelve around the cursor. Known ones in colour, resting ones fill up like a cup, the others are shadows. */
class SRing : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRing) {}
	SLATE_END_ARGS()
	static constexpr float R = 186, Size = 84, Core = 128;

	void Construct(const FArguments&)
	{
		SetCanTick(true);
		SetVisibility(TAttribute<EVisibility>::CreateLambda([] { return bRing ? EVisibility::Visible : EVisibility::HitTestInvisible; }));
		ChildSlot
		[
			SNew(SBox).WidthOverride(Core * 1.62f).Visibility(EVisibility::HitTestInvisible)
			[SNew(SLive).Every(.03f).Sign([] { return Mark(bRing, Over, Over >= 0 && Knows(Over) ? int(Rested(Over) * 200) : 0); }).Make([this] { return Middle_(); })]
		];
	}
	virtual void Tick(const FGeometry& G, const double, const float Dt) override
	{
		if (bRing && !bWas)
		{
			// Around the cursor, but whole on the screen.
			const FVector2f C(G.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos())), S = G.GetLocalSize();
			const float Edge = R + Size * .5f + 40;
			At = FVector2f(FMath::Clamp(C.X, Edge, FMath::Max(Edge, S.X - Edge)), FMath::Clamp(C.Y, Edge, FMath::Max(Edge, S.Y - Edge)));
		}
		bWas = bRing;
		if (Held >= 0 && bRing) Held += Dt;
		if (!bRing && In.Rests(0)) return;
		In.To(bRing ? 1 : 0, Dt, 380, 30);
		if (bRing)
		{
			const FVector2f D = FVector2f(G.AbsoluteToLocal(FSlateApplication::Get().GetCursorPos())) - At;
			int32 New = -1;
			if (const float Far = D.Size(); Far > 74 && Far < R + Size)
			{
				float Best = FMath::DegreesToRadians(17.f);
				for (int32 I = 0; I < int32(Town()->Defs.callings.size()); ++I) if (const float Off = FMath::Abs(FMath::FindDeltaAngleRadians(FMath::Atan2(D.X, -D.Y), Place_(I))); Off < Best) Best = Off, New = I;
			}
			if (New != Over) { Over = New; if (New >= 0) Sound(TEXT("tik"), .5f, Knows(New) ? 1.1f : .8f); }
		}
		for (int32 I = 0; I < 12; ++I) Lift[I].To(bRing && I == Over ? 1 : 0, Dt);
		Invalidate(EInvalidateWidgetReason::Layout);
	}
	virtual void OnArrangeChildren(const FGeometry& G, FArrangedChildren& Out) const override
	{
		if (In.X < .3f) return;
		const TSharedRef<SWidget> C = ChildSlot.GetWidget();
		const FVector2f S = C->GetDesiredSize();
		Out.AddWidget(G.MakeChild(C, S, FSlateLayoutTransform(At - S / 2)));
	}
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const override
	{
		if (In.X < .02f) return Layer;
		const UNefesTown* T = Town();
		const float K = FMath::Clamp(In.X, 0.f, 1.f);
		auto Round = [&](int32 L, FVector2f M, float Radius, const FLinearColor& C) { FSlateDrawElement::MakeBox(Out, L, G.ToPaintGeometry(FVector2f(Radius * 2, Radius * 2), FSlateLayoutTransform(M - Radius)), Disc(), ESlateDrawEffect::None, C); };
		Round(Layer, At, (R + Size * .72f) * (.8f + .2f * In.X), Rgb(0x1C1009, .52f * K));
		Round(Layer + 1, At, Core * (.8f + .2f * In.X), Rgb(0x2E1D12, .93f * K));
		DrawArc(Out, Layer + 2, G, At, Core * (.8f + .2f * In.X), 0, 1, Copper.CopyWithNewOpacity(K), 3);
		for (int32 I = 0; I < int32(T->Defs.callings.size()); ++I)
		{
			const nefes::CallingDef& D = T->Defs.callings[I];
			const float A = Place_(I), S = Size * (.55f + .45f * In.X) * (1 + .16f * Lift[FMath::Min(I, 11)].X), Full = Knows(I) ? Rested(I) : 0;
			const FVector2f M = At + FVector2f(FMath::Sin(A), -FMath::Cos(A)) * R * (.6f + .4f * In.X);
			const FLinearColor Own = Folk(D.folk);
			Round(Layer + 2, M, S / 2 + 3, Rgb(0x150C06, .6f * K));
			Round(Layer + 3, M, S / 2, Rgb(0x3A2719, K));
			auto Face_ = [&](int32 L, float Alpha, bool bColour)
			{
				if (bColour) Round(L, M, S / 2, Rgb(0x4A3220, Alpha * K));
				if (const FSlateBrush* B = Picture(Picture_(I))) FSlateDrawElement::MakeBox(Out, L + 1, G.ToPaintGeometry(FVector2f(S, S) * .94f, FSlateLayoutTransform(M - S * .47f)), B, ESlateDrawEffect::None, (bColour ? FLinearColor::White : Knows(I) ? Rgb(0x8A7A68) : Rgb(0x0E0805)).CopyWithNewOpacity(Alpha * K));
				else
				{
					const FSlateFontInfo F = Title(S * .5f);
					const FString L1 = Say(D.name).Left(1);
					const FVector2f W(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(L1, F));
					FSlateDrawElement::MakeText(Out, L + 1, G.ToPaintGeometry(W, FSlateLayoutTransform(M - W / 2)), L1, F, ESlateDrawEffect::None, (bColour ? Cream : Rgb(0xD8CBB4, .55f)).CopyWithNewOpacity(Alpha * K * (bColour ? 1 : .5f)));
				}
			};
			if (Full < 1) Face_(Layer + 4, Knows(I) ? .8f : .75f, false);
			if (Full >= 1) Face_(Layer + 6, 1, true);
			else if (Full > 0)
			{
				// It fills from below, like a cup.
				const float Level = M.Y + S / 2 - S * Full;
				Out.PushClip(FSlateClippingZone(G.ToPaintGeometry(FVector2f(S + 4, M.Y + S / 2 + 2 - Level), FSlateLayoutTransform(FVector2f(M.X - S / 2 - 2, Level)))));
				Face_(Layer + 6, 1, true);
				Out.PopClip();
			}
			DrawArc(Out, Layer + 8, G, M, S / 2 - 1, 0, 1, (I == Over ? Gold : Knows(I) ? Mix(Own, Cream, .3f) : Rgb(0x8A7A68, .4f)).CopyWithNewOpacity((Knows(I) ? 1 : .45f) * K), I == Over ? 4 : 2.5f);
		}
		return SCompoundWidget::OnPaint(Args, G, Cull, Out, Layer + 9, Style, bOn);
	}
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override
	{
		if (!bRing) return FReply::Unhandled();
		if (E.GetEffectingButton() == EKeys::LeftMouseButton && Over >= 0) pages::Hold(Over);
		else if (E.GetEffectingButton() != EKeys::LeftMouseButton || (FVector2f(G.AbsoluteToLocal(E.GetScreenSpacePosition())) - At).Size() > R + Size) pages::Ring(false);
		return FReply::Handled();
	}
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& G, const FPointerEvent& E) override { return OnMouseButtonDown(G, E); }
	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override { return bRing ? FReply::Handled() : FReply::Unhandled(); }

private:
	/** What stands in the middle: what the mouse points at, and why not. */
	TSharedRef<SWidget> Middle_()
	{
		const UNefesTown* T = Town();
		const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
		auto Add = [&](const FString& S, const FSlateFontInfo& F, const FLinearColor& C, float Top = 0) { const TSharedRef<STextBlock> B = Lines(S, Core * 1.62f, F, C); B->SetJustification(ETextJustify::Center); V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, Top, 0, 0)[B]; };
		if (Over < 0)
		{
			const bool bAny = Algo::AnyOf(T->Town.callings, [](const nefes::Known& K) { return K.known; });
			Add(TEXT("What shall we call?"), look::Title(24), Cream);
			Add(bAny ? TEXT("Pick one, then draw it on the land.") : TEXT("Nobody has shown you yet. Somebody will."), Text(16), Rgb(0xE9D6B4, .8f), 6);
			return V;
		}
		const nefes::CallingDef& D = T->Defs.callings[Over];
		Add(Say(D.name), look::Title(26), Knows(Over) ? Cream : Rgb(0xD8CBB4, .75f));
		if (!Knows(Over)) { Add(T->Town.winter ? OpensAt(D.folk, 0) : Tr(TEXT("Taught at bond {0} with the {1}. Now it's {2}."), int32(D.bond), FolkName(D.folk), int32(T->Town.bondWith(D.folk))), Text(16), Rgb(0xE9D6B4, .8f), 4); return V; }
		if (const std::string Why = T->Town.mayCall(Over, {}); !Why.empty()) Add(Say(Why), Text(16), Gold, 4);
		else Add(Say(D.how), Text(16), Rgb(0xF0E0C2), 4);
		return V;
	}
	FVector2f At = FVector2f(400, 400);
	bool bWas = false;
	FSpring In, Lift[12];
};

/** On the ground under the cursor: how far it reaches, how much of the stroke is left, the stroke, and where somebody waits for it. */
class SReach : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SReach) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); SetCanTick(true); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1, 1); }
	virtual void Tick(const FGeometry&, const double, const float Dt) override
	{
		const bool bOn = Town()->Hand == ENefesHand::Call && !Town()->bPhoto;
		if (!bOn && In <= 0) return;
		In = FMath::Clamp(In + (bOn ? Dt : -Dt) * 7, 0.f, 1.f); Time += Dt;
		Invalidate(EInvalidateWidgetReason::Paint);
	}
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		const UNefesTown* T = Town();
		const APlayerController* C = T->GetWorld()->GetFirstPlayerController();
		if (In <= 0 || !C || T->HandCalling < 0 || T->HandCalling >= int32(T->Defs.callings.size())) return Layer;
		const nefes::CallingDef& D = T->Defs.callings[T->HandCalling];
		int32 W = 1, H = 1; C->GetViewportSize(W, H);
		const FVector2f Room = G.GetLocalSize();
		auto Seen = [&](float X, float Y, FVector2f& P) { FVector2D S; if (!C->ProjectWorldLocationToScreen(T->OnGround(X, Y) + FVector(0, 0, 12), S)) return false; P = FVector2f(S / FVector2D(W, H)) * Room; return true; };
		auto Draw = [&](TArray<FVector2f> P, const FLinearColor& Color, float Thick, int32 L) { if (P.Num() > 1) FSlateDrawElement::MakeLines(Out, L, G.ToPaintGeometry(), MoveTemp(P), ESlateDrawEffect::None, Color, true, Thick); };
		auto Circle = [&](float X, float Y, float R, float To, const FLinearColor& Color, float Thick, int32 L)
		{
			TArray<FVector2f> P;
			const int32 N = 40;
			for (int32 I = 0; I <= FMath::CeilToInt(N * To); ++I) { const float A = I * UE_TWO_PI / N; if (FVector2f Q; Seen(X + FMath::Sin(A) * R, Y - FMath::Cos(A) * R, Q)) P.Add(Q); }
			Draw(MoveTemp(P), Color, Thick, L);
		};
		const FLinearColor Own = Mix(Folk(D.folk), Cream, .35f);
		// Where somebody waits for just this one.
		for (const nefes::Spot& S : nefes::storyCalls(T->Town, T->HandCalling))
			for (int32 I = 0; I < 2; ++I) { const float K = FMath::Frac(Time * .45f + I * .5f); Circle(S.x, S.y, 1 + K * 3, 1, Gold.CopyWithNewOpacity((1 - K) * .85f * In), 3, Layer); }
		if (T->Under.X < 0) return Layer + 1;
		const bool bNo = !T->HandWhy.empty(), bDrawing = !T->Drawn.empty();
		float Gone = 0;
		if (bDrawing)
		{
			TArray<FVector2f> P;
			for (size_t I = 0; I < T->Drawn.size(); ++I) { if (I) Gone += FMath::Sqrt(FMath::Square(T->Drawn[I].x - T->Drawn[I - 1].x) + FMath::Square(T->Drawn[I].y - T->Drawn[I - 1].y)); if (FVector2f Q; Seen(T->Drawn[I].x, T->Drawn[I].y, Q)) P.Add(Q); }
			Draw(P, Own.CopyWithNewOpacity(.22f * In), 14, Layer); Draw(P, Own.CopyWithNewOpacity(.8f * In), 3, Layer + 1);
		}
		const float X = bDrawing ? T->Drawn.back().x : T->UnderExact.X, Y = bDrawing ? T->Drawn.back().y : T->UnderExact.Y, Left = D.length > 1 ? FMath::Clamp(1 - Gone / D.length, 0.f, 1.f) : 1;
		Circle(X, Y, D.reach, 1, Rgb(0x1A0E07, .35f * In), 8, Layer);
		Circle(X, Y, D.reach, 1, (bNo ? Rgb(0xB8AFA2) : Own).CopyWithNewOpacity((bNo ? .55f : .28f) * In), 3, Layer + 1);
		if (!bNo) Circle(X, Y, D.reach, Left, Own.CopyWithNewOpacity(In), 4, Layer + 2);
		// A refusal stands at the cursor, in one line.
		if (FVector2f P; bNo && !bDrawing && Seen(X, Y, P))
		{
			const FSlateFontInfo F = Text(19);
			const FString S = Tr(Say(T->HandWhy));
			const FVector2f Size(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, F));
			const FVector2f To(FMath::Clamp(P.X - Size.X / 2, 24.f, FMath::Max(24.f, Room.X - Size.X - 24)), P.Y + 34);
			FSlateDrawElement::MakeBox(Out, Layer + 3, G.ToPaintGeometry(Size + FVector2f(28, 14), FSlateLayoutTransform(To - FVector2f(14, 6))), Soft_(12), ESlateDrawEffect::None, Rgb(0x2E1D12, .86f * In));
			FSlateDrawElement::MakeText(Out, Layer + 4, G.ToPaintGeometry(Size, FSlateLayoutTransform(To)), S, F, ESlateDrawEffect::None, Cream.CopyWithNewOpacity(In));
		}
		return Layer + 5;
	}
private:
	float In = 0, Time = 0;
};

/** The Night: everybody looks at whoever holds the ladle. */
static TSharedRef<SWidget> Kettle()
{
	UNefesTown* T = Town();
	return SNew(SLive).Every(.25f).Sign([T] { return Mark(nefes::storyLesson(T->Town).stage >= 4 ? nefes::storyLesson(T->Town).stage : 0); }).Make([T]() -> TSharedRef<SWidget>
	{
		const int32 Stage = nefes::storyLesson(T->Town).stage;
		if (Stage < 4) return SNullWidget::NullWidget;
		const nefes::Json& Say_ = T->Defs.file("lessons")["now"];
		return SNew(SAppear).From(FVector2f(0, 40))
		[
			SNew(SPlate).Frame(TEXT("levha")).Padding(FMargin(26, 16, 26, 20))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[Lines(Say(Say_["tea"].str()), 620, look::Title(24), Cream)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 12, 0, 0)
				[Stage == 4 ? TextButton(Say(Say_["go"].str()), FSimpleDelegate::CreateLambda([] { pages::Come(); }), TEXT("bakir"), true, 22) : TextButton(Say(Say_["ready"].str()), FSimpleDelegate::CreateLambda([T] { pages::Do(nefes::storyReady(T->Town)); }), TEXT("bakir"), true, 26)]
			]
		];
	});
}
/** The board at the lower edge while the hand calls. */
static TSharedRef<SWidget> Board()
{
	UNefesTown* T = Town();
	return SNew(SLive).Every(.05f).Sign([T] { return T->Hand == ENefesHand::Call ? Mark(1, T->HandCalling) : 0; }).Make([T]() -> TSharedRef<SWidget>
	{
		if (T->Hand != ENefesHand::Call || T->HandCalling < 0) return SNullWidget::NullWidget;
		const nefes::CallingDef& D = T->Defs.callings[T->HandCalling];
		return SNew(SAppear).From(FVector2f(0, 40))
		[
			SNew(SPlate).Frame(TEXT("levha")).Padding(FMargin(22, 12, 26, 14))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(Picture_(T->HandCalling), 66, Folk(D.folk), Say(D.name))]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 26, 0)
				[
					SNew(SBox).MinDesiredWidth(430)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[Words(Say(D.name), look::Title(26), Cream)]
						+ SVerticalBox::Slot().AutoHeight()[Words(Say(D.how), Text(19), Rgb(0xF0E0C2))]
						+ SVerticalBox::Slot().AutoHeight()[Words(TEXT("V picks another, right-click puts it away"), Text(16), Rgb(0xE9D6B4, .62f))]
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[D.cost.empty() ? SNullWidget::NullWidget : Amounts(D.cost, 30, true, Cream)]
			]
		];
	});
}

TSharedRef<SWidget> pages::Reach() { return SNew(SReach); }
TSharedRef<SWidget> pages::Calls()
{
	return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 170)[Kettle()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 18)[Board()]
		+ SOverlay::Slot()[SNew(SRing)];
}
