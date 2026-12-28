#include "Game/NefesMode.h"
#include <algorithm>
#include "Audio/NefesSound.h"
#include "Core/Yards.h"
#include "Game/NefesSow.h"
#include "Game/NefesTown.h"

/** ENefesHand::Draw: yards are drawn on the ground like with a brush. Pulling adds, pulling with the right button on a yard takes away, the wheel makes the brush wider. What it leaves is a list of tiles. */
void ANefesController::PullYard(bool bOn)
{
	UNefesTown* T = UNefesTown::Get(this);
	if (T->Hand != ENefesHand::Draw) { T->Drawing = 0; T->HandTiles.clear(); T->HandTrees.Reset(); Counted = 0; return; }
	if (bOn && !(IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl)))
		T->Brush = FMath::Clamp(T->Brush * (WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.22f : WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1 / 1.22f : 1), .7f, 5.f);
	const FVector2f At(T->UnderExact);
	const bool bIn = T->Under.X >= 0;
	auto Around = [&](FVector2f P, TFunctionRef<void(int32, int32)> Do)
	{
		for (int32 Y = FMath::FloorToInt32(P.Y - T->Brush); Y <= P.Y + T->Brush; ++Y) for (int32 X = FMath::FloorToInt32(P.X - T->Brush); X <= P.X + T->Brush; ++X)
			if (nefes::Land::inside(X, Y) && FMath::Square(X + .5f - P.X) + FMath::Square(Y + .5f - P.Y) <= FMath::Max(.5f, FMath::Square(T->Brush))) Do(X, Y);
	};
	// The trees it takes light up. As the core counts them (Yards.cpp: standOf): neither bushes nor what is down already, nor what nobody can walk to. Every plant is asked, so only when something has changed.
	if (const uint32 S = HashCombineFast(GetTypeHash(bOn ? T->Under : FIntPoint(-1, -1)), HashCombineFast(GetTypeHash(T->Brush), HashCombineFast(uint32(T->HandTiles.size()), HashCombineFast(uint32(T->Drawing + 1) * 8 + uint32(T->HandYard), uint32(T->Town.version))))) | 1; S != Counted)
	{
		Counted = S; T->HandTrees.Reset();
		if (T->HandYard == nefes::YardKind::Wood && T->Drawing >= 0)
		{
			TSet<int32> Taken;
			for (const int I : T->HandTiles) Taken.Add(I);
			if (!T->Drawing && bOn && bIn) Around(At, [&](int32 X, int32 Y) { if (T->MayDraw(X, Y).empty()) Taken.Add(int32(nefes::Land::at(X, Y))); });
			const std::vector<nefes::Plant>& All = T->Town.land.plants;
			for (int32 I = 0; I < int32(All.size()); ++I)
				if (const nefes::Plant& P = All[size_t(I)]; !P.gone && nefes::tree(P) && nefes::Land::inside(int(P.x), int(P.y)) && Taken.Contains(int32(nefes::Land::at(int(P.x), int(P.y))))
					&& std::none_of(T->Town.felled.begin(), T->Town.felled.end(), [I](const nefes::Felled& F) { return F.plant == I; }) && nefes::onFoot(T->Town, int(nefes::Land::at(int(P.x), int(P.y))))) T->HandTrees.Add(I);
		}
	}
	if (!T->Drawing && bOn && bIn)
	{
		const int32 Here = T->YardAt(T->Under.X, T->Under.Y, T->HandYard);
		if (WasInputKeyJustPressed(EKeys::LeftMouseButton))
		{
			// What touches one of the same kind belongs to it.
			T->Drawing = 1; T->HandInto = Here;
			if (T->HandInto < 0) Around(At, [&](int32 X, int32 Y) { if (T->HandInto < 0) T->HandInto = T->YardAt(X, Y, T->HandYard); });
		}
		else if (WasInputKeyJustPressed(EKeys::RightMouseButton) && Here >= 0) T->Drawing = -1, T->HandInto = Here;
		Pulled = At;
	}
	if (!T->Drawing) return;
	if (bIn && (At != Pulled || T->HandTiles.empty()))      // a hand that rests asks nothing: whether there is stone under a tile costs a look at every boulder
	{
		const nefes::Yard* Old = T->Town.yard(T->HandInto);
		const size_t Room = T->Drawing > 0 && Old ? UNefesTown::YardMost - FMath::Min(Old->tiles.size(), UNefesTown::YardMost) : UNefesTown::YardMost;
		// The whole way since the last frame, or a quick hand leaves holes.
		const int32 N = FMath::CeilToInt32(FVector2f::Distance(Pulled, At) * 2) + 1;
		for (int32 K = 1; K <= N; ++K)
			Around(FMath::Lerp(Pulled, At, float(K) / N), [&](int32 X, int32 Y)
			{
				const int I = int(nefes::Land::at(X, Y));
				if (T->HandTiles.size() >= Room || std::find(T->HandTiles.begin(), T->HandTiles.end(), I) != T->HandTiles.end()) return;
				if (T->Drawing > 0 ? T->MayDraw(X, Y).empty() : T->YardAt(X, Y, T->HandYard) == T->HandInto) T->HandTiles.push_back(I);
			});
		Pulled = At;
	}
	if (IsInputKeyDown(T->Drawing > 0 ? EKeys::LeftMouseButton : EKeys::RightMouseButton)) return;
	if (!T->HandTiles.empty())
	{
		FDone D; D.Tiles = T->HandTiles; D.Yard = T->Drawing; D.Kind = T->HandYard; D.Into = T->HandInto;
		if (Answer(D.Yard > 0 ? T->Town.draw(D.Kind, D.Tiles, T->HandInto) : T->Town.rub(D.Tiles), D.Yard > 0 ? TEXT("temel") : TEXT("al")))
		{
			// A new one shows what was assumed: its card opens, and the brush rests. "Draw more" takes it up again.
			if (D.Yard > 0 && T->HandInto < 0 && D.Kind != nefes::YardKind::Drying && D.Kind != nefes::YardKind::Burial)
			{
				const int32 New = T->Town.yards.back().id;
				valley::sowToday(T->Town, New);
				T->Hand = ENefesHand::Look; T->PickedBuilding = New; T->PickedPerson = -1;
			}
			Done.Add(MoveTemp(D));
		}
	}
	T->Drawing = 0; T->HandTiles.clear();
}

int32 UNefesTown::YardAt(int32 X, int32 Y, nefes::YardKind Kind) const
{
	const size_t I = nefes::Land::at(X, Y);
	const nefes::Yard* Q = nefes::Land::inside(X, Y) && I < Town.yardOf.size() ? Town.yard(Town.yardOf[I]) : nullptr;
	return Q && Q->kind == Kind ? Q->id : -1;
}
/** The same questions as wrong() of Core/Yards.cpp, for the light and the line at the cursor; what counts is what Town::draw says. */
std::string UNefesTown::MayDraw(int32 X, int32 Y) const
{
	const size_t I = nefes::Land::at(X, Y);
	if (Town.taken[I] >= 0) return "taken";
	if (I < Town.yardOf.size() && Town.yardOf[I] >= 0) return "other";
	if (Town.land.wet(X, Y)) return "water";
	if (Town.land.ground[I] == nefes::Ground::Lav) return "hot";
	if (Town.land.steep(X, Y) > nefes::Land::Climb) return "steep";
	if (Town.path[I] && HandYard != nefes::YardKind::Wood) return "path";
	if (HandYard == nefes::YardKind::Dig && !nefes::yardsMay(Town, HandYard, int(I)).empty()) return "soil";
	if (HandYard == nefes::YardKind::Fish && !nefes::bank(Town, int(I))) return "dry";
	if (HandYard == nefes::YardKind::Field && I < Town.fields.depth.size() && Town.fields.depth[I] < .15f) return "rock";
	return "";
}
