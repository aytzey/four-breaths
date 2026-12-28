#include "UI/NefesLedger.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

using namespace look;

/** A hand draws no straight line: how far it is off at this place. */
static float Shaky(float X, float Row) { return FMath::Sin(X * .021f + Row * 2.3f) * .7f + FMath::Sin(X * .0073f + Row * 5.1f) * .9f; }
static void Stroke(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, float X0, float X1, float Y, const FLinearColor& C, float Thick)
{
	TArray<FVector2f> P;
	for (float X = X0; X < X1; X += 60) P.Emplace(X, Y + Shaky(X, Y));
	P.Emplace(X1, Y + Shaky(X1, Y));
	FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), MoveTemp(P), ESlateDrawEffect::None, C, true, Thick);
}
static FVector2f Measured(const FString& S, const FSlateFontInfo& F) { return FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, F)); }
static void Write(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, FVector2f At, const FString& S, const FSlateFontInfo& F, const FLinearColor& C) { FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(Measured(S, F), FSlateLayoutTransform(At)), S, F, ESlateDrawEffect::None, C); }

// ---------------------------------------------------------------- the table
void SLedger::Construct(const FArguments& A)
{
	Heads = A._Heads; Rows = A._Rows; Cell = A._Cell; Press = A._Press; By = A._Sort;
	for (const FHead& H : Heads) Wide += H.Wide;
	SetCanTick(true);
	Order();
}
void SLedger::Order()
{
	const int32 N = Rows();
	TArray<TPair<float, FString>> Keys;
	Keys.Reserve(N); Sorted.SetNum(N);
	for (int32 I = 0; I < N; ++I) { FCell C = Cell(I, By); Keys.Emplace(C.Size, MoveTemp(C.Text)); Sorted[I] = I; }
	const bool bWord = Heads[By].Kind == Word, bDown = (Heads[By].Kind == Number) != bTurned;
	Sorted.StableSort([&](int32 A, int32 B) { if (bDown) Swap(A, B); return !bWord ? Keys[A].Key < Keys[B].Key : Keys[A].Key != Keys[B].Key ? Keys[A].Key < Keys[B].Key : Keys[A].Value < Keys[B].Value; });
	Invalidate(EInvalidateWidgetReason::Paint);
}
int32 SLedger::RowAt(FVector2f P) const
{
	if (P.Y < HeadHigh || P.X < 0 || P.X > Wide) return -1;
	const int32 I = FMath::FloorToInt32((P.Y - HeadHigh + Off) / RowHigh);
	return Sorted.IsValidIndex(I) ? I : -1;
}
void SLedger::Tick(const FGeometry& G, const double, const float Dt)
{
	if (Rows() != Sorted.Num()) Order();
	Goal = FMath::Clamp(Goal, 0.f, Most(G));
	if (FMath::Abs(Goal - Off) > .3f) { Off += (Goal - Off) * (1 - FMath::Exp(-Dt * 16)); Invalidate(EInvalidateWidgetReason::Paint); }
	else if (Off != Goal) { Off = Goal; Invalidate(EInvalidateWidgetReason::Paint); }
	if ((Again += Dt) > .5f) { Again = 0; Invalidate(EInvalidateWidgetReason::Paint); }      // the numbers live on
}
int32 SLedger::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const FLinearColor All = Style.GetColorAndOpacityTint();
	const FVector2f S = G.GetLocalSize();
	float X = 0;
	for (int32 C = 0; C < Heads.Num(); ++C)
	{
		const FHead& H = Heads[C];
		const bool bOver = Mouse.Y >= 0 && Mouse.Y < HeadHigh && Mouse.X >= X && Mouse.X < X + H.Wide;
		const FSlateFontInfo F = Slant(20);
		const FLinearColor Color = (C == By ? Copper : bOver ? Ink : Soft) * All;
		const float Long = Measured(H.Name, F).X, At = H.Kind == Number ? X + H.Wide - 18 - Long : X + 4;
		Write(Out, Layer + 1, G, FVector2f(At, 10), H.Name, F, Color);
		if (C == By) Stroke(Out, Layer + 1, G, At, At + Long, 36, Color, 2);
		X += H.Wide;
	}
	Stroke(Out, Layer, G, 0, Wide, HeadHigh - 4, Ink.CopyWithNewOpacity(.55f) * All, 1.6f);
	const float High = Room(G);
	Out.PushClip(FSlateClippingZone(G.MakeChild(FVector2f(S.X, High), FSlateLayoutTransform(FVector2f(0, HeadHigh)))));
	const int32 First = FMath::Max(0, FMath::FloorToInt32(Off / RowHigh)), Last = FMath::Min(Sorted.Num() - 1, FMath::CeilToInt32((Off + High) / RowHigh) - 1), Over = HasMouseCapture() ? -1 : RowAt(Mouse);
	const FSlateFontInfo F = Text(19);
	for (int32 I = First; I <= Last; ++I)
	{
		const float Y = HeadHigh + I * RowHigh - Off;
		if (I == Over) FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2f(Wide, RowHigh - 4), FSlateLayoutTransform(FVector2f(0, Y + 1))), Soft_(6), ESlateDrawEffect::None, Copper.CopyWithNewOpacity(.16f) * All);
		Stroke(Out, Layer, G, 0, Wide, Y + RowHigh - 2, Ink.CopyWithNewOpacity(.13f) * All, 1);
		X = 0;
		for (int32 C = 0; C < Heads.Num(); X += Heads[C++].Wide)
		{
			FCell V = Cell(Sorted[I], C);
			float At = X + 4, Room = Heads[C].Wide - 18;
			if (V.Picture) { FSlateDrawElement::MakeBox(Out, Layer + 1, G.ToPaintGeometry(FVector2f(32, 32), FSlateLayoutTransform(FVector2f(At, Y + 1))), V.Picture, ESlateDrawEffect::None, All); At += 40; Room -= 40; }
			if (Heads[C].Kind == Bar)
			{
				// As with a dry brush: a pale stroke for what could be, a dark one for what is.
				Stroke(Out, Layer + 1, G, At, At + Room, Y + 18, Ink.CopyWithNewOpacity(.12f) * All, 7);
				if (V.Size > .02f) Stroke(Out, Layer + 2, G, At, At + Room * FMath::Min(V.Size, 1.f), Y + 18, V.Color * All, 7);
				continue;
			}
			float Long = Measured(V.Text, F).X;
			while (Long > Room && V.Text.Len() > 2) { V.Text = V.Text.LeftChop(V.Text.EndsWith(TEXT("…")) ? 2 : 1).TrimEnd() + TEXT("…"); Long = Measured(V.Text, F).X; }
			Write(Out, Layer + 1, G, FVector2f(Heads[C].Kind == Number ? X + Heads[C].Wide - 18 - Long : At, Y + 6), V.Text, F, V.Color * All);
		}
	}
	Out.PopClip();
	if (const float M = Most(G); M > 0)
	{
		const float Long = FMath::Max(40.f, High * High / (High + M));
		FSlateDrawElement::MakeBox(Out, Layer + 2, G.ToPaintGeometry(FVector2f(7, Long), FSlateLayoutTransform(FVector2f(Wide + 12, HeadHigh + (High - Long) * Off / M))), Soft_(6), ESlateDrawEffect::None, Rgb(0xA0785A, .75f) * All);
	}
	return Layer + 2;
}
FReply SLedger::OnMouseWheel(const FGeometry& G, const FPointerEvent& E) { Goal = FMath::Clamp(Goal - E.GetWheelDelta() * RowHigh * 3, 0.f, Most(G)); return FReply::Handled(); }
FReply SLedger::OnMouseMove(const FGeometry& G, const FPointerEvent& E)
{
	Mouse = FVector2f(G.AbsoluteToLocal(E.GetScreenSpacePosition()));
	if (HasMouseCapture()) Off = Goal = FMath::Clamp((Mouse.Y - HeadHigh) / Room(G), 0.f, 1.f) * Most(G);
	Invalidate(EInvalidateWidgetReason::Paint);
	return FReply::Handled();
}
FReply SLedger::OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E)
{
	const FVector2f P(G.AbsoluteToLocal(E.GetScreenSpacePosition()));
	if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
	if (P.X > Wide + 4 && P.Y > HeadHigh) return FReply::Handled().CaptureMouse(AsShared());
	if (P.Y < HeadHigh)
	{
		float X = 0;
		for (int32 C = 0; C < Heads.Num(); X += Heads[C++].Wide)
			if (P.X >= X && P.X < X + Heads[C].Wide) { bTurned = C == By && !bTurned; By = C; Goal = 0; Order(); Sound(TEXT("sec")); }
	}
	else if (const int32 I = RowAt(P); I >= 0 && Press)
	{
		int32 C = 0;
		for (float X = Heads[0].Wide; C + 1 < Heads.Num() && P.X >= X; X += Heads[C].Wide) ++C;
		Sound(TEXT("tik")); Press(Sorted[I], C, E.GetScreenSpacePosition());
	}
	return FReply::Handled();
}

// ---------------------------------------------------------------- the piles
void SPiles::Construct(const FArguments& A)
{
	Now = Goal = A._Piles; Until = A._Until; Thread = A._Thread; All_ = A._High; High = All_ / FMath::Max(2, Now.Num()); Press = A._Press;
	for (FPile& P : Now) for (float& F : P.Left) F = 0;          // they grow when the page opens
	SetCanTick(true);
}
void SPiles::Tick(const FGeometry&, const double, const float Dt)
{
	const float K = 1 - FMath::Exp(-Dt * 7);
	bool bRests = Now.Num() == Goal.Num();
	Now.SetNum(Goal.Num()); High = All_ / FMath::Max(2, Now.Num());
	for (int32 I = 0; I < Now.Num(); ++I)
	{
		std::vector<float> Was = MoveTemp(Now[I].Left);
		Now[I] = Goal[I];
		Was.resize(Now[I].Left.size(), 0);
		for (size_t D = 0; D < Was.size(); ++D) { if (FMath::Abs(Goal[I].Left[D] - Was[D]) > .02f) bRests = false, Now[I].Left[D] = Was[D] + (Goal[I].Left[D] - Was[D]) * K; }
	}
	Invalidate(EInvalidateWidgetReason::Paint);
	if (bRests) SetCanTick(false);
}
/** How many days a pile lasts, in quarters: its height each morning, and evenly in between. */
static float HowLong(const std::vector<float>& Left)
{
	int32 I = 0;
	for (const int32 N = (int32(Left.size()) - 1) * 4; I < N; ++I) { const float A = Left[size_t(I / 4)]; if (FMath::Lerp(A, Left[size_t(I / 4) + 1], (I % 4) / 4.f) <= .04f) break; }
	return I / 4.f;
}
int32 SPiles::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const FLinearColor All = Style.GetColorAndOpacityTint();
	const FVector2f S = G.GetLocalSize();
	constexpr float Left = 190, Right = 30, Head = 34;
	int32 Days = Until + 4;
	float Most = 1;
	for (const FPile& P : Now) for (const float F : P.Left) Most = FMath::Max(Most, F);
	for (const FPile& P : Goal) for (const float F : P.Left) Most = FMath::Max(Most, F);
	const float Step = (S.X - Left - Right) / Days, Tall = High * .74f / Most, Goes = Left + Until * Step;
	const FSlateResourceHandle White = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("WhiteBrush"));
	const FLinearColor Red = Rgb(0xA8332A);
	// How sure one is of a day: ink that gets paler.
	auto Sure = [&](float D) { return FMath::Lerp(1.f, .30f, FMath::Clamp(D / Days, 0.f, 1.f)); };
	/** A band of colour between two lines, from day to day. */
	auto Band = [&](int32 N, TFunctionRef<FVector2f(int32)> Up, TFunctionRef<FVector2f(int32)> Low, TFunctionRef<FLinearColor(int32)> Of, int32 L)
	{
		TArray<FSlateVertex> V; TArray<SlateIndex> I;
		for (int32 K = 0; K < N; ++K)
		{
			const FColor C = (Of(K) * All).ToFColor(false);
			V.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(G.GetAccumulatedRenderTransform(), Up(K), FVector2f(0, 0), C));
			V.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(G.GetAccumulatedRenderTransform(), Low(K), FVector2f(0, 1), C));
			if (K) { const SlateIndex B = SlateIndex(K * 2); I.Append({ SlateIndex(B - 2), SlateIndex(B - 1), B, B, SlateIndex(B - 1), SlateIndex(B + 1) }); }
		}
		if (N > 1) FSlateDrawElement::MakeCustomVerts(Out, L, White, V, I, nullptr, 0, 0);
	};
	for (int32 K = 0; K < Now.Num(); ++K)
	{
		const FPile& P = Now[K];
		const float Base = Head + (K + 1) * High - 26;
		if (P.Picture) FSlateDrawElement::MakeBox(Out, Layer + 1, G.ToPaintGeometry(FVector2f(54, 54), FSlateLayoutTransform(FVector2f(6, Base - 108))), P.Picture, ESlateDrawEffect::None, All);
		const int32 Will = FMath::FloorToInt32(Goal[K].Lasts);      // rounded down, as the bar and the headline do
		Write(Out, Layer + 1, G, FVector2f(6, Base - 52), P.Name, Bold(22), (Over == K ? Copper : Ink) * All);
		if (Over == K) Write(Out, Layer + 1, G, FVector2f(6 + Measured(P.Name, Bold(22)).X + 12, Base - 50), Tr(TEXT("why?")), Slant(20), Copper * All);
		const FString Lasts_ = Tr(Goal[K].Lasts >= Goal[K].Sees ? TEXT("over {0}") : TEXT("{0}"), Counted(Will, P.Unit));
		Write(Out, Layer + 1, G, FVector2f(6, Base - 26), Lasts_, Slant(20), Soft * All);
		// Dots under it: this can be asked.
		if (Press) for (float X = 7, To = Measured(Lasts_, Slant(20)).X; X < To; X += 6) FSlateDrawElement::MakeBox(Out, Layer + 1, G.ToPaintGeometry(FVector2f(2.4f, 2.4f), FSlateLayoutTransform(FVector2f(X, Base))), Disc(), ESlateDrawEffect::None, (Over == K ? Copper : Soft) * All);
		Stroke(Out, Layer + 2, G, Left, S.X - Right, Base, Ink.CopyWithNewOpacity(.6f) * All, 1.6f);
		for (int32 D = 0; D <= Days; ++D)
			FSlateDrawElement::MakeLines(Out, Layer + 2, G.ToPaintGeometry(), TArray<FVector2f>{ FVector2f(Left + D * Step, Base), FVector2f(Left + D * Step, Base + (D % 5 ? 4 : 9)) }, ESlateDrawEffect::None, Ink.CopyWithNewOpacity(.45f) * All, true, 1.2f);
		// Four points to a day, so that the edge can wobble like a wash.
		const int32 N = FMath::Min(int32(P.Left.size()), Days + 1) * 4 - 3;
		auto Of = [&](int32 I) { const int32 D = I / 4; const float A = P.Left[D], B = P.Left[FMath::Min(size_t(D) + 1, P.Left.size() - 1)]; return FMath::Lerp(A, B, (I % 4) / 4.f); };
		int32 End = 0;
		while (End < N && Of(End) > .04f) ++End;
		auto Up = [&](int32 I, float Wider) { const float D = I / 4.f, H = Of(I); return FVector2f(Left + D * Step, Base - FMath::Max(0.f, H + Wider * .055f * FMath::Pow(D, 1.25f) * FMath::Min(1.f, H + .4f)) * Tall + FMath::Sin(I * 1.7f + K) * 1.1f * FMath::Min(1.f, H)); };
		Band(N, [&](int32 I) { return Up(I, 1); }, [&](int32 I) { return Up(I, -1); }, [&](int32) { return P.Color.CopyWithNewOpacity(.24f); }, Layer);
		Band(FMath::Min(End + 1, N), [&](int32 I) { return Up(I, 0); }, [&](int32 I) { return FVector2f(Left + I / 4.f * Step, Base); }, [&](int32 I) { return P.Color.CopyWithNewOpacity(.72f * Sure(I / 4.f)); }, Layer + 1);
		for (int32 I = 1; I <= FMath::Min(End, N - 1); ++I) FSlateDrawElement::MakeLines(Out, Layer + 2, G.ToPaintGeometry(), TArray<FVector2f>{ Up(I - 1, 0), Up(I, 0) }, ESlateDrawEffect::None, Mix(P.Color, Ink, .55f).CopyWithNewOpacity(.9f * Sure(I / 4.f)) * All, true, 2.2f);
		// Does it reach the thread?
		const float Lasts = HowLong(P.Left), X = Left + Lasts * Step;
		if (Will < Until)
		{
			for (float A = X + 8; A < Goes - 6; A += 13) FSlateDrawElement::MakeLines(Out, Layer + 3, G.ToPaintGeometry(), TArray<FVector2f>{ FVector2f(A, Base - 7), FVector2f(FMath::Min(A + 7, Goes - 4), Base - 7) }, ESlateDrawEffect::None, Red * All, true, 2.4f);
			const FString Says = Tr(TEXT("{0} short"), Counted(Until - Will, P.Unit));
			const FVector2f Z = Measured(Says, Slant(24));
			// A gap too small for its words: they stand behind the thread.
			Write(Out, Layer + 3, G, FVector2f(Goes - X > Z.X + 12 ? (X + Goes - Z.X) / 2 : Goes + 12, Base - 44), Says, Slant(24), Red * All);
		}
	}
	// The red thread, with its knot.
	TArray<FVector2f> P;
	for (float Y = Head - 6; Y <= Head + Now.Num() * High - 20; Y += 12) P.Emplace(Goes + FMath::Sin(Y * .045f) * 1.8f, Y);
	FSlateDrawElement::MakeLines(Out, Layer + 4, G.ToPaintGeometry(), MoveTemp(P), ESlateDrawEffect::None, Red * All, true, 2.2f);
	DrawArc(Out, Layer + 4, G, FVector2f(Goes, Head - 4), 4, 0, 1, Red * All, 3);
	const FVector2f Z = Measured(Thread, Slant(21));
	Write(Out, Layer + 4, G, FVector2f(FMath::Min(Goes - Z.X / 2, S.X - Z.X), 0), Thread, Slant(21), Red * All);
	for (int32 D = 0; D < Days; D += 5)
	{
		const FString W = D ? Tr(TEXT("in {0} days"), D) : Tr(TEXT("today"));
		Write(Out, Layer + 2, G, FVector2f(Left + D * Step - (D ? Measured(W, Text(16)).X / 2 : 0), Head + Now.Num() * High - 14), W, Text(16), Soft * All);
	}
	return Layer + 4;
}
