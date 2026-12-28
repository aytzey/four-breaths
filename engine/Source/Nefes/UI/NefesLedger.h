#pragma once
#include "UI/NefesWidgets.h"

/** A table as a page of the account book. It paints itself, and only the rows one sees: four hundred cost no more than twenty. A click on a head sorts by it, another one turns the order round. */
class SLedger : public SLeafWidget
{
public:
	enum EKind : uint8 { Word, Number, Bar };                // words from A on, the largest number first, the shortest bar first
	struct FHead { FString Name; float Wide = 100; EKind Kind = Word; };
	struct FCell { FString Text; float Size = 0; const FSlateBrush* Picture = nullptr; FLinearColor Color = look::Ink; };      // Size: a number to sort by (also words, when they have an order), or how long the bar is, 0 to 1
	SLATE_BEGIN_ARGS(SLedger) : _Sort(0) {}
		SLATE_ARGUMENT(TArray<FHead>, Heads)
		SLATE_ARGUMENT(TFunction<int32()>, Rows)
		SLATE_ARGUMENT(TFunction<FCell(int32 Row, int32 Column)>, Cell)
		SLATE_ARGUMENT(TFunction<void(int32 Row, int32 Column, FVector2D At)>, Press)
		SLATE_ARGUMENT(int32, Sort)
	SLATE_END_ARGS()
	void Construct(const FArguments& A);
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(Wide + 28, 200); }
	virtual void Tick(const FGeometry& G, const double Now, const float Dt) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const override;
	virtual FReply OnMouseWheel(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override;
	virtual void OnMouseLeave(const FPointerEvent& E) override { SLeafWidget::OnMouseLeave(E); Mouse = FVector2f(-1, -1); Invalidate(EInvalidateWidgetReason::Paint); }
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override;
	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override { if (!HasMouseCapture()) return FReply::Handled(); Goal = FMath::RoundToFloat(Goal / RowHigh) * RowHigh; return FReply::Handled().ReleaseMouseCapture(); }
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override { return FCursorReply::Cursor(Mouse.Y >= 0 && (Mouse.Y < HeadHigh || (Press && RowAt(Mouse) >= 0)) ? EMouseCursor::Hand : EMouseCursor::Default); }
private:
	static constexpr float HeadHigh = 46, RowHigh = 38;
	void Order();
	int32 RowAt(FVector2f P) const;
	static float Room(const FGeometry& G) { return FMath::Max(1.f, FMath::FloorToFloat((G.GetLocalSize().Y - HeadHigh) / RowHigh)) * RowHigh; }      // whole rows
	float Most(const FGeometry& G) const { return FMath::Max(0.f, Sorted.Num() * RowHigh - Room(G)); }
	TArray<FHead> Heads;
	TFunction<int32()> Rows;
	TFunction<FCell(int32, int32)> Cell;
	TFunction<void(int32, int32, FVector2D)> Press;
	TArray<int32> Sorted;
	int32 By = 0;
	bool bTurned = false;
	float Wide = 0, Off = 0, Goal = 0, Again = 0;
	FVector2f Mouse = FVector2f(-1, -1);
};

/** How long things last: each one a pile that shrinks from today on, day by day. Far away it gets wider and paler, because nobody knows the weather. A red thread stands where it has to reach. */
class SPiles : public SLeafWidget
{
public:
	struct FPile { FString Name, Unit; FLinearColor Color; std::vector<float> Left; const FSlateBrush* Picture = nullptr; float Lasts = 0; int32 Sees = 0; };       // Left: in days' worth, for each day from now on; Lasts: the number of the Count, or the words here and those of the headline differ
	SLATE_BEGIN_ARGS(SPiles) : _Until(0), _High(440) {}
		SLATE_ARGUMENT(TArray<FPile>, Piles)
		SLATE_ARGUMENT(int32, Until)
		SLATE_ARGUMENT(FString, Thread)                  // what the red thread is
		SLATE_ARGUMENT(float, High)                       // of all together: what stands below them has its place also when water makes a third
		SLATE_ARGUMENT(TFunction<void(int32 Pile, FVector2D At)>, Press)
	SLATE_END_ARGS()
	void Construct(const FArguments& A);
	void Set(const TArray<FPile>& P, int32 InUntil) { Goal = P; Until = InUntil; SetCanTick(true); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(900, Now.Num() * High + 56); }
	virtual void Tick(const FGeometry& G, const double Time, const float Dt) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const override;
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override { const int32 Was = Over; Over = PileAt(G, E); if (Over != Was) Invalidate(EInvalidateWidgetReason::Paint); return FReply::Unhandled(); }
	virtual void OnMouseLeave(const FPointerEvent& E) override { SLeafWidget::OnMouseLeave(E); Over = -1; Invalidate(EInvalidateWidgetReason::Paint); }
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override { if (const int32 I = PileAt(G, E); I >= 0) Press(I, E.GetScreenSpacePosition()); return FReply::Handled(); }
	virtual FCursorReply OnCursorQuery(const FGeometry&, const FPointerEvent&) const override { return FCursorReply::Cursor(Over >= 0 ? EMouseCursor::Hand : EMouseCursor::Default); }
private:
	int32 PileAt(const FGeometry& G, const FPointerEvent& E) const { const int32 I = FMath::FloorToInt32((float(G.AbsoluteToLocal(E.GetScreenSpacePosition()).Y) - 34) / High); return Press && Now.IsValidIndex(I) ? I : -1; }
	TFunction<void(int32, FVector2D)> Press;
	int32 Over = -1;
	TArray<FPile> Now, Goal;
	int32 Until = 0;
	FString Thread;
	float All_ = 440, High = 220;                       // of all, of one
};
