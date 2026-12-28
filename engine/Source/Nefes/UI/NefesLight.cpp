#include "UI/NefesLight.h"
#include "Engine/World.h"
#include "Game/NefesTown.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UI/NefesPages.h"

void FNefesLight::Lay(const UNefesTown& T, int32 Section, FBox2f Box, TFunctionRef<FVector2f(float, float)> Value, const FLinearColor& Dye)
{
	// Two points to a tile; only where there is light.
	const FIntPoint Low(FMath::Max(0, FMath::FloorToInt32(Box.Min.X * 2)), FMath::Max(0, FMath::FloorToInt32(Box.Min.Y * 2))), Top(FMath::Min(nefes::MapSize * 2 - 1, FMath::CeilToInt32(Box.Max.X * 2)), FMath::Min(nefes::MapSize * 2 - 1, FMath::CeilToInt32(Box.Max.Y * 2)));
	const int32 W = Top.X - Low.X + 1, H = Top.Y - Low.Y + 1;
	if (W < 2 || H < 2) { Mesh->ClearMeshSection(Section); return; }
	TArray<FVector> V; TArray<FVector2D> U; TArray<FLinearColor> C; TArray<int32> I;
	const std::vector<float>& Snow = T.Town.fields.snow;
	V.Reserve(W * H); U.Reserve(W * H); C.Reserve(W * H);
	for (int32 Y = Low.Y; Y <= Top.Y; ++Y)
		for (int32 X = Low.X; X <= Top.X; ++X)
		{
			const float A = X / 2.f, B = Y / 2.f;
			const FVector2f L = Value(A, B);
			// Snow lifts the ground by its depth (Tools/paints_world.py), blurred over the next tile: the light lies on the deepest of them, or it is buried.
			float Deep = 0;
			if (!Snow.empty()) for (int32 K = 0; K < 9; ++K) if (const int32 East = X / 2 + K % 3 - 1, South = Y / 2 + K / 3 - 1; nefes::Land::inside(East, South)) Deep = FMath::Max(Deep, Snow[size_t(nefes::Land::at(East, South))]);
			V.Add(UNefesTown::Place(A, B, FMath::Max(T.Town.land.heightAt(A, B), .02f) + .15f + FMath::Min(Deep, 1.f))); U.Add(FVector2D(A, B)); C.Add(FLinearColor(L.X, L.Y, FMath::Clamp(Deep * 20, 0.f, 1.f), 1));      // on snow light alone is not seen
		}
	for (int32 Y = 0; Y + 1 < H; ++Y)
		for (int32 X = 0; X + 1 < W; ++X)
		{
			const int32 K = Y * W + X;
			if (FMath::Max3(C[K].R + C[K].G, C[K + 1].R + C[K + 1].G, FMath::Max(C[K + W].R + C[K + W].G, C[K + W + 1].R + C[K + W + 1].G)) > .01f) I.Append({ K, K + W, K + 1, K + 1, K + W, K + W + 1 });
		}
	if (I.IsEmpty()) { Mesh->ClearMeshSection(Section); return; }
	Mesh->CreateMeshSection_LinearColor(Section, V, I, {}, U, C, {}, false);
	Mesh->SetMaterial(Section, Paint[Section]);
	Paint[Section]->SetVectorParameterValue("Dye", Dye);
}
void FNefesLight::Tick(UNefesTown& T, float Dt)
{
	if (!Mesh)
	{
		AActor* Owner = T.GetWorld()->SpawnActor<AActor>();
		Mesh = NewObject<UProceduralMeshComponent>(Owner);
		Owner->SetRootComponent(Mesh);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision); Mesh->SetCastShadow(false);
		Owner->AddInstanceComponent(Mesh); Mesh->RegisterComponent();
		for (int32 K = 0; K < 2; ++K) Paint[K] = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Mark")), Mesh), Mesh->SetMaterial(K, Paint[K]);
	}
	using E = ENefesHand;
	const bool bIn = T.Under.X >= 0, bBuild = (T.Hand == E::Build || T.Hand == E::Move) && T.HandDef >= 0 && bIn, bDraw = T.Hand == E::Draw, bRub = T.Drawing < 0;
	static const FLinearColor Dyes[] = { FLinearColor(1, .60f, .20f), FLinearColor(.34f, .60f, .16f), FLinearColor(1, .46f, .20f), FLinearColor(1, .86f, .42f), FLinearColor(.62f, .72f, 1), FLinearColor(.86f, .30f, .42f), FLinearColor(.24f, .62f, .86f), FLinearColor(.70f, .58f, .48f) }; static_assert(UE_ARRAY_COUNT(Dyes) == int(nefes::YardKind::Count));      // by YardKind

	// ---- what lies there
	static TArray<float> Mask;                             // by tile
	Mask.SetNumUninitialized(nefes::MapSize * nefes::MapSize);
	FLinearColor Dye(1, .82f, .45f);
	FIntRect Room(MAX_int32, MAX_int32, MIN_int32, MIN_int32);
	uint32 Sign = 0;
	auto Mix = [&Sign](uint32 X) { Sign = HashCombineFast(Sign, X); };
	TArray<TPair<int32, float>> Tiles;
	auto Put = [&](int32 X, int32 Y, float F) { if (!nefes::Land::inside(X, Y)) return; Tiles.Add({ int32(nefes::Land::at(X, Y)), F }); Room.Include(FIntPoint(X, Y)); Mix(uint32(Tiles.Last().Key) * 8 + uint32(F * 7)); };
	FVector2f Door(0, 0), Out(0, 0);
	auto House = [&](const nefes::BuildingDef& D, int32 X0, int32 Y0, int32 Turn, float F)
	{
		const int32 W = nefes::Town::width(D, Turn), H = nefes::Town::depth(D, Turn);
		for (int32 Y = 0; Y < H; ++Y) for (int32 X = 0; X < W; ++X) Put(X0 + X, Y0 + Y, F);
		// Models look south, a turn is a quarter to the right (Core/People.cpp, `door`). What only decorates has none.
		static const FVector2f Ways[4] = { { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 0 } };
		if (D.kind == "sus" || D.kind == "anit") return;
		Out = Ways[Turn & 3]; Door = FVector2f(X0 + W / 2.f, Y0 + H / 2.f) + Out * FVector2f(W / 2.f, H / 2.f);
	};
	if (bBuild)
	{
		House(T.Defs.buildings[T.HandDef], T.Under.X, T.Under.Y, T.HandTurn, 1);
		if (!T.HandWhy.empty()) Dye = FLinearColor(1, .16f, .07f), Mix(3);
	}
	else if (T.Hand == E::Path && bIn) { if (T.Stroke.IsEmpty()) Put(T.Under.X, T.Under.Y, 1); for (const FIntPoint& P : T.Stroke) Put(P.X, P.Y, 1); }
	else if (T.Hand == E::Remove && bIn && T.OverBuilding < 0) Put(T.Under.X, T.Under.Y, 1), Dye = FLinearColor(1, .16f, .07f);
	else if (T.Hand == E::Look && T.PickedBuilding >= 0) { if (const nefes::Building* B = T.Town.building(T.PickedBuilding)) House(T.Town.def(*B), B->x, B->y, B->turn, .8f); else if (const nefes::Yard* Y = T.Town.yard(T.PickedBuilding)) { Dye = Dyes[int32(Y->kind)]; for (const int I : Y->tiles) Put(I % nefes::MapSize, I / nefes::MapSize, .7f); } }
	else if (const nefes::Yard* Of = T.Hand == E::Look && T.PickedSpot.Tile >= 0 && size_t(T.PickedSpot.Tile) < T.Town.yardOf.size() ? T.Town.yard(T.Town.yardOf[size_t(T.PickedSpot.Tile)]) : nullptr) { Dye = Dyes[int32(Of->kind)]; for (const int I : Of->tiles) Put(I % nefes::MapSize, I / nefes::MapSize, .55f); }
	else if (bDraw || (T.Hand == E::Look && pages::Open == TEXT("insa")))
	{
		// While one draws or looks for one, all places lie open. Where two meet, a dark seam.
		if (bDraw) Dye = Dyes[int32(T.HandYard)], Mix(uint32(T.HandYard));
		auto Seam = [&](const nefes::Yard& Y, int I) { for (const int N : { I + 1, I + nefes::MapSize }) if (N < int(T.Town.yardOf.size()) && T.Town.yardOf[size_t(N)] >= 0 && T.Town.yardOf[size_t(N)] != Y.id) return true; return false; };
		for (const nefes::Yard& Y : T.Town.yards) for (const int I : Y.tiles) if (!bRub || std::find(T.HandTiles.begin(), T.HandTiles.end(), I) == T.HandTiles.end()) Put(I % nefes::MapSize, I / nefes::MapSize, Seam(Y, I) ? .1f : !bDraw || Y.kind == T.HandYard ? .85f : .4f);
		if (!bRub) for (const int I : T.HandTiles) Put(I % nefes::MapSize, I / nefes::MapSize, 1);
	}
	// It fades where it was when nothing is held any more.
	auto Fade = [&](int32 K, bool bOn) { In[K] = FMath::Clamp(In[K] + (bOn ? Dt : -Dt) * 8, 0.f, 1.f); Paint[K]->SetScalarParameterValue("In", In[K]); Mesh->SetMeshSectionVisible(K, In[K] > 0); };
	Fade(0, !Tiles.IsEmpty());
	if (!Tiles.IsEmpty() && Sign != Shown[0])
	{
		Shown[0] = Sign;
		FMemory::Memzero(Mask.GetData(), Mask.Num() * sizeof(float));
		for (const auto& [At, F] : Tiles) Mask[At] = F;
		// Every point asks the tiles around it: that rounds all corners.
		auto Soft = [&](float X, float Y)
		{
			float Sum = 0, All = 0;
			const int32 I = FMath::FloorToInt32(X), J = FMath::FloorToInt32(Y);
			for (int32 B = J - 2; B <= J + 2; ++B) for (int32 A = I - 2; A <= I + 2; ++A)
			{
				const float W = FMath::Exp(-(FMath::Square(A + .5f - X) + FMath::Square(B + .5f - Y)) / (bBuild ? .5f : .95f));
				All += W; if (nefes::Land::inside(A, B)) Sum += W * Mask[nefes::Land::at(A, B)];
			}
			// Light out of the open door: a tongue that gets wider and paler.
			float Lit = 0;
			if (!Out.IsZero())
			{
				const FVector2f P = FVector2f(X, Y) - Door;
				const float Far = P | Out, Side = FMath::Abs(P | FVector2f(-Out.Y, Out.X));
				if (Far > -.6f && Far < 4.4f) Lit = FMath::SmoothStep(0.f, 1.f, 1 - Side / (.8f + FMath::Max(0.f, Far) * .45f)) * FMath::SmoothStep(-.6f, .1f, Far) * FMath::Square(1 - FMath::Max(0.f, Far) / 4.4f);
			}
			return FVector2f(Sum / All, Lit);
		};
		Lay(T, 0, FBox2f(FVector2f(Room.Min) - (Out.IsZero() ? 2.f : 5.f), FVector2f(Room.Max) + (Out.IsZero() ? 3.f : 6.f)), Soft, Dye);
	}

	// ---- what moves: the brush under the cursor, or the place somebody reads about
	const float Foot = T.PickedSpot.Plant >= 0 && size_t(T.PickedSpot.Plant) < T.Town.land.plants.size() ? float(T.Defs.file("nokta")[T.Town.land.plants[size_t(T.PickedSpot.Plant)].mesh]["half"][0].num()) : 0;      // metres
	const FVector2f Read = pages::Lit.X >= 0 || T.Hand != E::Look || T.PickedSpot.Tile < 0 ? pages::Lit : Foot > 0 ? FVector2f(T.Town.land.plants[size_t(T.PickedSpot.Plant)].x, T.Town.land.plants[size_t(T.PickedSpot.Plant)].y) : FVector2f(T.PickedSpot.Tile % nefes::MapSize + .5f, T.PickedSpot.Tile / nefes::MapSize + .5f);
	const bool bBrush = bDraw && T.UnderExact.X >= 0 && bIn;
	const FVector2f At = bBrush ? FVector2f(T.UnderExact) : Read;
	const float R = bBrush ? T.Brush : pages::Lit.X >= 0 ? 2.2f : FMath::Clamp(Foot * .6f, .9f, 2.2f);
	Fade(1, bBrush || Read.X >= 0);
	if (bBrush || Read.X >= 0)
		if (const uint32 S = HashCombineFast(GetTypeHash(At), HashCombineFast(GetTypeHash(R), uint32(bRub) + uint32(bBrush) * 2 + uint32(T.HandYard) * 4)); S != Shown[1])
		{
			Shown[1] = S;
			Lay(T, 1, FBox2f(At - (R + 1.5f), At + (R + 1.5f)), [&](float X, float Y) { return FVector2f(FMath::Clamp(.5f + (R - FVector2f::Distance(FVector2f(X, Y), At)) * .55f, 0.f, 1.f) * .8f, 0); }, bRub ? FLinearColor(1, .22f, .10f) : bBrush ? Dyes[int32(T.HandYard)] : FLinearColor(1, .78f, .36f));
		}
}
