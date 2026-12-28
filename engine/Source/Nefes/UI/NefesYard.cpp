#include "Fonts/FontMeasure.h"
#include <algorithm>
#include "Framework/Application/SlateApplication.h"
#include "Core/Yards.h"
#include "Game/NefesTown.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "UI/NefesPages.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

/** What the brush of the yards says at the cursor: how much it is, and what the ground there is like. Only what matters for this kind. Words: data/yards.json. */
using namespace look;

static const nefes::Json& Told() { return Town()->Defs.file("yards"); }
static FString Said(const nefes::Json& S, int32 N) { return Say(S.str()).Replace(TEXT("{n}"), *FString::FromInt(N)); }
const char* pages::YardId(nefes::YardKind K) { static const char* const Ids[] = { "field", "wood", "store", "drying", "burial", "gather", "fish", "dig" }; static_assert(UE_ARRAY_COUNT(Ids) == int(nefes::YardKind::Count)); return Ids[int(K)]; }

FString pages::Feeds(float Portions)
{
	const nefes::Town& W = Town()->Town;
	const int32 Meals = Portions < 50 ? FMath::RoundToInt32(Portions) : FMath::RoundToInt32(Portions / 10) * 10, Days = FMath::FloorToInt32(Portions / FMath::Max(.1f, nefes::eatenADay(W)));
	return Said(Told()["stand"]["feeds"].list[size_t(FMath::Min(Days, 2))], Meals).Replace(TEXT("{d}"), *FString::FromInt(Days)).Replace(TEXT("{m}"), *FString::FromInt(int32(W.people.size())));
}
static FString Many()
{
	const UNefesTown* T = Town();
	int32 N = int32(T->HandTiles.size());
	if (T->HandYard == nefes::YardKind::Dig)
	{
		// What there is: "stone 60, clay 4". Where the easy part of everything is gone, all of it with its nought.
		FString S;
		const std::vector<nefes::Find> All = nefes::findsAt(T->Town, T->HandTiles, nefes::YardKind::Dig);
		const bool bAny = std::any_of(All.begin(), All.end(), [](const nefes::Find& F) { return F.left >= .5f; });
		for (const nefes::Find& F : All) if (!bAny || F.left >= .5f) S += (S.IsEmpty() ? TEXT("") : TEXT(", ")) + Say(nefes::lowered(nefes::tr(T->Defs.goods[size_t(F.good)].name))) + TEXT(" ") + FString::FromInt(FMath::RoundToInt32(F.left));
		return S.IsEmpty() ? Say(Told()["kinds"]["dig"]["none"].str()) : S;
	}
	if (T->HandYard == nefes::YardKind::Gather || T->HandYard == nefes::YardKind::Fish)
	{
		// The two there is most of.
		std::vector<nefes::Find> All;
		for (const nefes::Find& F : nefes::findsAt(T->Town, T->HandTiles)) if (F.left >= .5f && (T->Defs.good("balik") == F.good) == (T->HandYard == nefes::YardKind::Fish)) All.push_back(F);
		std::sort(All.begin(), All.end(), [](const nefes::Find& A, const nefes::Find& B) { return A.left > B.left; });
		FString S;
		for (size_t I = 0; I < All.size() && I < 2; ++I) S += (I ? TEXT(", ") : TEXT("")) + Said(Told()["finds"][All[I].left < 1.5f ? "load1" : "load"], FMath::RoundToInt32(All[I].left)).Replace(TEXT("{g}"), *Say(nefes::lowered(T->Defs.goods[size_t(All[I].good)].name)));
		return S.IsEmpty() ? Say(Told()["kinds"][pages::YardId(T->HandYard)]["none"].str()) : S;
	}
	if (T->HandYard == nefes::YardKind::Wood) N = T->HandTrees.Num();
	else if (T->HandYard == nefes::YardKind::Store) N *= 3;
	else if (T->HandYard == nefes::YardKind::Drying) N = FMath::Max(1, N / 2);
	const FString How = Said(Told()["kinds"][pages::YardId(T->HandYard)][N == 0 ? "none" : N == 1 ? "one" : "many"], N);
	if (T->HandYard != nefes::YardKind::Field) return How;
	const auto Usual = std::find_if(T->Town.crops.begin(), T->Town.crops.end(), [](const nefes::Crop& C) { return !C.warm; });      // what a new field is sown with (Yards.cpp: yardsDraw)
	return Usual == T->Town.crops.end() ? How : How + TEXT(", ") + pages::Feeds(nefes::growthOf(T->Town, T->HandTiles, int(Usual - T->Town.crops.begin())).could);
}
/** What is true about this place, from what the land knows (Core/Lie.h) and what has become of it (Fields). shortcut: wind only by whether it lies in a hollow or on a ridge, until Fields::lee follows the weather. */
static FString Ground(int32 X, int32 Y)
{
	const nefes::Town& W = Town()->Town;
	const nefes::Lie& L = W.land.lie;
	const nefes::Json& J = Told();
	const size_t I = nefes::Land::at(X, Y);
	const bool bNew = I < W.fields.depth.size();
	const float Depth = bNew ? W.fields.depth[I] : L.depth[I], Strength = bNew ? W.fields.strength[I] : L.strength[I];
	auto Of = [&](const char* What, float K) { return Say(J[What].list[size_t(FMath::Clamp(FMath::FloorToInt32(K * 3), 0, 2))].str()); };
	const FString Soil = Strength < .25f && Depth > .35f ? Say(J["tired"].str()) : Of("soil", Depth), Wind = Of("wind", .5f + L.hollow[I] * .25f);
	const FString Damp = L.warm[I] > .4f ? Say(J["warm"].str()) : Of("damp", (bNew ? W.fields.damp[I] : .5f) - L.leak[I] * .3f + (L.toWater[I] < 5 ? .3f : 0) + FMath::Clamp(L.hollow[I] * .2f, -.2f, .3f));
	const FString Way = Said(J["way"], FMath::RoundToInt(FVector2f::Distance(FVector2f(X, Y), FVector2f(W.land.hearthX + 2.5f, W.land.hearthY + 2.5f)) * 3.3f));
	switch (Town()->HandYard)
	{
	case nefes::YardKind::Field: return Soil + TEXT(", ") + Damp + TEXT(", ") + Way;
	case nefes::YardKind::Wood: case nefes::YardKind::Gather: case nefes::YardKind::Fish: case nefes::YardKind::Dig: return Way;
	case nefes::YardKind::Drying: return Wind + TEXT(", ") + Way;
	default: return Damp + TEXT(", ") + Way;
	}
}
class SBrushLine : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SBrushLine) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); SetCanTick(true); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1, 1); }
	virtual void Tick(const FGeometry&, const double, const float) override
	{
		const UNefesTown* T = Town();
		const bool bOn = T->Hand == ENefesHand::Draw && !T->bPhoto && T->Under.X >= 0;
		if (bOn || bWas) Invalidate(EInvalidateWidgetReason::Paint);
		bWas = bOn;
		if (!bOn) return;
		if (const uint32 S = Mark(T->Under.X, T->Under.Y, T->HandTiles.size(), T->HandTrees.Num(), T->Drawing, int(T->HandYard)); S != Last)
		{
			Last = S;
			// Over a place where nothing can be drawn: why not. While pulling: how much it is by now.
			const std::string No = T->Drawing || T->YardAt(T->Under.X, T->Under.Y, T->HandYard) >= 0 ? "" : T->MayDraw(T->Under.X, T->Under.Y);
			bNo = !No.empty();
			const nefes::Yard* const Old = T->Drawing > 0 ? T->Town.yard(T->HandInto) : nullptr;      // it only grows: no new card opens
			Line = bNo ? Say(Told()["no"][No].str()) : T->Drawing > 0 && T->HandTiles.size() >= UNefesTown::YardMost ? Say(Told()["no"]["full"].str()) : T->Drawing < 0 ? FString() : Old ? With(Told()["into"], "place", Say(Old->name)) : Ground(T->Under.X, T->Under.Y);
			// A wood says it before the first click, too: the crowns hide where the trunks stand.
			const bool bWood = T->HandYard == nefes::YardKind::Wood && !T->Drawing && !bNo && T->YardAt(T->Under.X, T->Under.Y, T->HandYard) < 0;
			Head = bWood || (T->Drawing > 0 && !T->HandTiles.empty()) ? Many() : FString();
		}
	}
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const override
	{
		const UNefesTown* T = Town();
		const APlayerController* C = T->GetWorld()->GetFirstPlayerController();
		FVector2D S;
		if (!bWas || (Line.IsEmpty() && Head.IsEmpty()) || !C || !C->ProjectWorldLocationToScreen(T->OnGround(T->UnderExact.X, T->UnderExact.Y), S)) return Layer;
		int32 W = 1, H = 1; C->GetViewportSize(W, H);
		const FVector2f Room = G.GetLocalSize(), P = FVector2f(S / FVector2D(W, H)) * Room;
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const FSlateFontInfo Big = Bold(21), Small = Text(18);
		const float K = FMath::Max(.1f, G.Scale);
		const FVector2f A(Measure->Measure(Head, Big, K) / K), B(Measure->Measure(Line, Small, K) / K);
		const float Gap = Head.IsEmpty() || Line.IsEmpty() ? 0 : 14, Long = A.X + Gap + B.X, High = 26;
		const FVector2f To(FMath::Clamp(P.X - Long / 2, 24.f, FMath::Max(24.f, Room.X - Long - 24)), FMath::Min(P.Y + 44, Room.Y - 180));
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2f(Long + 30, High + 12), FSlateLayoutTransform(To - FVector2f(15, 7))), Soft_(12), ESlateDrawEffect::None, Rgb(0x2E1D12, .84f));
		if (!Head.IsEmpty()) FSlateDrawElement::MakeText(Out, Layer + 1, G.ToPaintGeometry(A, FSlateLayoutTransform(To + FVector2f(0, (High - A.Y) / 2))), Head, Big, ESlateDrawEffect::None, Cream);
		if (!Line.IsEmpty()) FSlateDrawElement::MakeText(Out, Layer + 1, G.ToPaintGeometry(B, FSlateLayoutTransform(To + FVector2f(A.X + Gap, (High - B.Y) / 2 + 1))), Line, Small, ESlateDrawEffect::None, bNo ? Gold : Rgb(0xEAD9B8));
		return Layer + 1;
	}
private:
	FString Head, Line;
	uint32 Last = 0;
	bool bWas = false, bNo = false;
};
TSharedRef<SWidget> pages::BrushLine() { return SNew(SBrushLine); }
TSharedRef<SWidget> pages::PlaceNames()
{
	UNefesTown* T = Town();
	return SNew(SLive).Every(.1f).Sign([T]
	{
		uint32 H = pages::Open != TEXT("insa") ? 0 : T->Hand == ENefesHand::Look ? 1 : T->Hand == ENefesHand::Draw ? 2 : 0;
		if (H) for (const nefes::Yard& Y : T->Town.yards) H = Mark(H, Y.id, Y.tiles.size());
		return H;
	}).Make([T]() -> TSharedRef<SWidget>
	{
		const bool bPress = T->Hand == ENefesHand::Look;
		if (pages::Open != TEXT("insa") || (!bPress && T->Hand != ENefesHand::Draw)) return SNullWidget::NullWidget;
		const TSharedRef<SConstraintCanvas> All = SNew(SConstraintCanvas).Visibility(bPress ? EVisibility::SelfHitTestInvisible : EVisibility::HitTestInvisible);
		for (const nefes::Yard& Y : T->Town.yards)
		{
			// Over the tile nearest to the middle: the middle of a bent one may lie outside.
			FVector2f Mid(0, 0), At(0, 0);
			for (const int I : Y.tiles) Mid += FVector2f(I % nefes::MapSize + .5f, I / nefes::MapSize + .5f) / float(Y.tiles.size());
			float Near = MAX_flt;
			for (const int I : Y.tiles) if (const FVector2f P(I % nefes::MapSize + .5f, I / nefes::MapSize + .5f); FVector2f::DistSquared(P, Mid) < Near) Near = FVector2f::DistSquared(P, Mid), At = P;
			const FString Name = Big(Say(Y.name));
			All->AddSlot().AutoSize(true).Alignment(FVector2D(.5, .5)).Offset(FMargin(0)).Anchors(TAttribute<FAnchors>::CreateLambda([T, At]
			{
				const APlayerController* C = T->GetWorld()->GetFirstPlayerController();
				FVector2D S; int32 W = 1, H = 1;
				if (!C || !C->ProjectWorldLocationToScreen(T->OnGround(At.X, At.Y), S)) return FAnchors(-1, -1);
				C->GetViewportSize(W, H);
				return FAnchors(S.X / W, S.Y / H);
			}))
			[
				SNew(SPress).Frame(TEXT("fis")).Grow(.05f).Sound(TEXT("sec")).Padding(FMargin(12, 4, 16, 6)).OnPress_Lambda([Id = Y.id] { pages::Go(FString::Printf(TEXT("yard:%d"), Id)); })
				[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(Say(Told()["kinds"][pages::YardId(Y.kind)]["icon"].str()), 28)] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)[Words(Name, Bold(18))]]
			];
		}
		return All;
	});
}
