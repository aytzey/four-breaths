#include "World/NefesPlants.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/Yards.h"
#include "Engine/StaticMesh.h"
#include "Game/NefesTown.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "World/NefesGround.h"
#include "World/ValleyShape.h"

using namespace nefes;

TArray<ANefesPlants::FCrag> ANefesPlants::Crags(const Land& L)
{
	TArray<FCrag> All;
	for (const Crag& C : L.plan.crags) { const Point P = L.out(C.folk, C.x, C.y); All.Add({ P[0], P[1], C.r, C.top, C.folk == Folk::Esin }); }
	return All;
}

ANefesPlants::ANefesPlants() { RootComponent = CreateDefaultSubobject<USceneComponent>("Root"); }

UInstancedStaticMeshComponent* ANefesPlants::Many(UStaticMesh* Mesh, int32 Numbers, float SeenTo, bool bShadow)
{
	UInstancedStaticMeshComponent* M = NewObject<UInstancedStaticMeshComponent>(this);
	M->SetupAttachment(RootComponent);
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetNumCustomDataFloats(Numbers);
	M->SetStaticMesh(Mesh);
	M->SetCastShadow(bShadow);
	if (SeenTo > 0) { M->SetCullDistances(int32(SeenTo * 80), int32(SeenTo * 100)); M->SetCullDistance(SeenTo * 100); }
	// Nobody sees a far tree move; what does not move is cheaper.
	M->SetWorldPositionOffsetDisableDistance(9000);
	M->bAffectDistanceFieldLighting = false;
	M->RegisterComponent();
	return M;
}

void ANefesPlants::Refresh(const ANefesGround& Ground, const TArray<int32>& Pieces, bool bAll)
{
	const Town& W = UNefesTown::Get(this)->Town;
	const std::vector<Plant>& All = W.land.plants;
	auto Place = [&](const Plant& P, float H) { return FTransform(FRotator(0, P.turn, 0), UNefesTown::Place(P.x, P.y, H), P.gone ? FVector(.0001) : FVector(P.size)); };
	auto Foot = [&](const Plant& P) { return P.mesh.starts_with("doga_buz") ? FMath::Max(Ground.Height(P.x, P.y), -.35f) : Ground.Height(P.x, P.y); };
	if (bAll || !Stones) Float(), Raise(Ground);
	auto Kind = [&](const Plant& P)
	{
		const FString Name = UNefesTown::Say(P.mesh);
		int32& K = Names.FindOrAdd(Name, -1);
		if (K >= 0) return K;
		const bool bSmall = Name.Contains(TEXT("cicek")) || Name.Contains(TEXT("_ot")) || Name.Contains(TEXT("gelincik")) || Name.Contains(TEXT("yaylaotu")) || Name.Contains(TEXT("sazlik"));
		K = Kinds.Add(Many(FValleyShape::Plant(Name), 2, bSmall ? 150 : 0, !bSmall));
		// What is lower than the knee goes under the snow, also far away. Reeds and bushes look out of it.
		if ((bSmall && !Name.Contains(TEXT("sazlik"))) || Name.Contains(TEXT("egrelti")))
			if (UMaterialInstanceDynamic* Paint = Kinds[K]->CreateDynamicMaterialInstance(0)) Paint->SetScalarParameterValue("Low", 1), Paint->SetTextureParameterValue("Signs", Ground.Signs), Kinds[K]->SetWorldPositionOffsetDisableDistance(0);
		return K;
	};
	auto Look = [&](const Plant& P)
	{
		const bool bKaya = W.land.region[Land::at(FMath::Clamp(int32(P.x), 0, MapSize - 1), FMath::Clamp(int32(P.y), 0, MapSize - 1))] == Folk::Kaya;
		return TArray<float>{ P.mesh == "doga_ladin" ? -1.f : Blossoms(P) ? 1.f : bKaya && P.mesh == "doga_hurma" ? 2.f : 0.f, float(GetTypeHash(FVector2f(P.x, P.y)) / 7 % 100) / 100 };
	};
	if (bAll || Stands.Num() > int32(All.size()))
	{
		for (UInstancedStaticMeshComponent* M : Kinds) M->DestroyComponent();
		Bright.Reset(); Kinds.Reset(); Stands.Reset(); Names.Reset(); Sprouts.Reset();
		TArray<TArray<FTransform>> Where;
		TArray<TArray<float>> Numbers;
		for (const Plant& P : All)
		{
			const int32 K = Kind(P); if (K == Where.Num()) Where.AddDefaulted(), Numbers.AddDefaulted();
			const float H = Foot(P);
			Stands.Add({ K, Where[K].Add(Place(P, H)), H, P.size, P.gone });
			Numbers[K].Append(Look(P));
		}
		// Pines and bushes on top of the pillars.
		Dice D(91);
		for (const FCrag& C : Crags(W.land))
			for (int32 I = 0; I < 7; ++I)
			{
				const float A = D.unit() * 6.28f, R = C.R * .42f * FMath::Sqrt(D.unit()), Size = D.between(.8f, 1.5f), Turn = D.unit() * 360, Luck = D.unit();
				const int32* K = Names.Find(C.Of ? TEXT("doga_ardic") : I < 3 ? TEXT("doga_karacam") : TEXT("doga_cali"));
				if (!K) continue;
				Where[*K].Add(FTransform(FRotator(0, Turn, 0), UNefesTown::Place(C.X + FMath::Cos(A) * R, C.Y + FMath::Sin(A) * R, C.Top - .3f), FVector(I < 3 || C.Of ? Size : Size * 1.8f)));
				Numbers[*K].Append({ 0, Luck });
			}
		// Woods on the heights around the map, as far as one can tell a tree from a wood.
		for (int32 I = 0; I < 1600; ++I)
		{
			const float U = D.between(-34, 158), V = D.between(-40, 150), Turn = D.unit() * 360, Size = D.between(.8f, 1.3f), Luck = D.unit();
			const Point P = W.land.out(Folk::Ortak, U, V);
			const float X = P[0], Y = P[1], H = W.land.natural(X, Y);
			if ((X > -1 && Y > -1 && X < MapSize + 1 && Y < MapSize + 1) || H < 2 || W.land.glacier(X, Y) > -4 || W.land.abyss(X, Y) > -2 || W.land.river(X, Y) < 4 || noise(X / 9, Y / 9, 241) < -.05f || FMath::Abs(W.land.natural(X + .5f, Y) - H) + FMath::Abs(W.land.natural(X, Y + .5f) - H) > .8f) continue;
			static const TCHAR* const Trees[] = { TEXT("doga_kamelya"), TEXT("doga_ladin"), TEXT("doga_karacam"), TEXT("doga_ardic"), TEXT("doga_mese") };
			const Folk Who = W.land.whose(X, Y);
			const int32* K = Names.Find(Trees[Luck < .3f && Who != Folk::Kor && Who != Folk::Akar ? 4 : int32(Who)]);
			if (!K) continue;
			Where[*K].Add(FTransform(FRotator(0, Turn, 0), UNefesTown::Place(X, Y, H - .3f), FVector(Size)));
			Numbers[*K].Append({ Who == Folk::Akar ? -1.f : 0.f, Luck });
		}
		for (int32 K = 0; K < Kinds.Num(); ++K)
		{
			Kinds[K]->AddInstances(Where[K], false, true);
			for (int32 I = 0; I < Where[K].Num(); ++I) Kinds[K]->SetCustomData(I, MakeArrayView(&Numbers[K][I * 2], 2));
			Kinds[K]->MarkRenderStateDirty();
		}
	}
	else
	{
		TSet<int32> New;
		// What a calling has brought: a stone is simply there, whatever has roots comes up.
		for (int32 I = Stands.Num(); I < int32(All.size()); ++I)
		{
			const Plant& P = All[I]; const int32 K = Kind(P); const float H = Foot(P);
			const bool bStone = P.mesh.find("kaya") != std::string::npos || P.mesh.find("bazalt") != std::string::npos || P.mesh.find("asi") != std::string::npos || P.mesh.find("solgun") != std::string::npos || P.mesh.find("buz") != std::string::npos;
			FTransform At = Place(P, H); if (!bStone) At.SetScale3D(FVector(.001)), Sprouts.Add({ I, -.35f * (I % 8) });
			Stands.Add({ K, Kinds[K]->AddInstance(At), H, P.size, P.gone }); Kinds[K]->SetCustomData(Stands.Last().Nth, Look(P)); New.Add(K);
		}
		for (int32 I = 0; I < Stands.Num(); ++I)
		{
			const Plant& P = All[I];
			FStand& S = Stands[I];
			const float H = Foot(P);
			if (S.bGone == P.gone && S.Size == P.size && FMath::Abs(S.Height - H) < .02f) continue;
			S.bGone = P.gone; S.Height = H; S.Size = P.size;
			Kinds[S.Kind]->UpdateInstanceTransform(S.Nth, Place(P, H), true, false, true); New.Add(S.Kind);
		}
		for (int32 K : New) Kinds[K]->MarkRenderInstancesDirty();
	}
	for (int32 K : Pieces) Carpet(Ground, K);
	Planks(); Stumps();
}
void ANefesPlants::Light(const TArray<int32>& Which)
{
	if (Which == Bright) return;
	const std::vector<Plant>& All = UNefesTown::Get(this)->Town.land.plants;
	TSet<int32> New;
	auto Set = [&](int32 I, bool bLit)
	{
		if (!Stands.IsValidIndex(I) || I >= int32(All.size())) return;
		// The second number is how light its colours are: 0 to 1 by luck (paints_world.py).
		New.Add(Stands[I].Kind);
		Kinds[Stands[I].Kind]->SetCustomDataValue(Stands[I].Nth, 1, bLit ? 4.5f : float(GetTypeHash(FVector2f(All[I].x, All[I].y)) / 7 % 100) / 100, false);
	};
	for (const int32 I : Bright) if (!Which.Contains(I)) Set(I, false);
	for (const int32 I : Which) if (!Bright.Contains(I)) Set(I, true);
	for (const int32 K : New) Kinds[K]->MarkRenderInstancesDirty();       // once for each kind: a wood can be a hundred trees
	Bright = Which;
}
void ANefesPlants::Leave()
{
	const std::vector<Plant>& All = UNefesTown::Get(this)->Town.land.plants; TSet<int32> New;
	for (int32 I = 0; I < FMath::Min(Stands.Num(), int32(All.size())); ++I)
		if (FStand& S = Stands[I]; All[I].gone && !S.bGone) S.bGone = true, New.Add(S.Kind), Kinds[S.Kind]->UpdateInstanceTransform(S.Nth, FTransform(FQuat::Identity, UNefesTown::Place(All[I].x, All[I].y, S.Height), FVector(.0001)), true, false, true);
	for (int32 K : New) Kinds[K]->MarkRenderInstancesDirty();
}
void ANefesPlants::Grow(float Dt)
{
	if (Sprouts.IsEmpty()) return;
	const std::vector<Plant>& All = UNefesTown::Get(this)->Town.land.plants; TSet<int32> New;
	for (FSprout& S : Sprouts)
	{
		S.Age += Dt; if (S.Age <= 0 || S.Of >= int32(All.size())) continue;
		// Up, a little too far, and back.
		const Plant& P = All[S.Of]; const FStand& Of = Stands[S.Of]; const float K = FMath::Clamp(S.Age / 2.6f, 0.f, 1.f), E = FMath::SmoothStep(0.f, 1.f, K) + .13f * FMath::Sin(UE_PI * K) * K;
		if (!P.gone) Kinds[Of.Kind]->UpdateInstanceTransform(Of.Nth, FTransform(FRotator(0, P.turn, 0), UNefesTown::Place(P.x, P.y, Of.Height), FVector(P.size * E * (1.08f - .08f * K), P.size * E * (1.08f - .08f * K), P.size * E)), true, false, true), New.Add(Of.Kind);
	}
	for (int32 K : New) Kinds[K]->MarkRenderInstancesDirty();
	Sprouts.RemoveAll([](const FSprout& S) { return S.Age > 2.6f; });
}
/** Pillars of ochre rock behind Kaya, needles of limestone in the clouds of Esin. */
void ANefesPlants::Raise(const ANefesGround& Ground)
{
	const Land& L = UNefesTown::Get(this)->Town.land;
	const TArray<FCrag> All = Crags(L);
	for (UInstancedStaticMeshComponent* M : Rocks) M->DestroyComponent();
	Rocks.Reset();
	for (int32 Of = 0; Of < 2; ++Of)
		for (int32 Shape = 0; Shape < 3; ++Shape)
		{
			TArray<FTransform> Where;
			for (int32 K = Shape; K < All.Num(); K += 3)
			{
				const FCrag& C = All[K];
				const float Foot = FMath::Max(L.natural(C.X, C.Y), -9.f) - 3;
				if (C.Of == Of) Where.Add(FTransform(FRotator(0, K * 77.f, 0), UNefesTown::Place(C.X, C.Y, Foot), FVector(C.R * 2, C.R * 2, C.Top - Foot)));
			}
			UInstancedStaticMeshComponent* M = Many(FValleyShape::Crag(Ground.RockPaint(Of), Of * 3 + Shape + 1), 0, 0, true);
			M->AddInstances(Where, false, true);
			Rocks.Add(M);
		}
}
/** Stones that hang over the sea of clouds and rise when the source of Esin wakes. */
void ANefesPlants::Float()
{
	const Land& L = UNefesTown::Get(this)->Town.land;
	Dice D(77);
	TArray<FTransform> Where;
	TArray<float> Numbers;
	for (int32 K = 0; K < 400 && Where.Num() < 26; ++K)
	{
		const float U = D.between(96, 150), V = D.between(-14, 50), Turn = D.unit() * 360, High = D.between(7, 21), Size = D.between(1.2f, 3.6f), Luck = D.unit();
		const Point P = L.out(Folk::Esin, U, V);
		const float X = P[0], Y = P[1];
		if (L.abyss(X, Y) < 2.2f) continue;
		Where.Add(FTransform(FRotator(0, Turn, 0), UNefesTown::Place(X, Y, High), FVector(Size, Size, Size * .8f))); Numbers.Append({ 3, Luck });
	}
	if (Stones) Stones->DestroyComponent();
	Stones = Many(FValleyShape::Plant(TEXT("doga_solgun1")), 2, 0, false);
	Stones->SetWorldPositionOffsetDisableDistance(0);
	Stones->AddInstances(Where, false, true);
	for (int32 I = 0; I < Where.Num(); ++I) Stones->SetCustomData(I, MakeArrayView(&Numbers[I * 2], 2));
	Stones->MarkRenderInstancesDirty();
}

/** Tufts of grass and small flowers of one piece of the ground; they take the colour of the ground they grow from. */
void ANefesPlants::Carpet(const ANefesGround& Ground, int32 Piece)
{
	const Town& W = UNefesTown::Get(this)->Town;
	if (!Tuft)
	{
		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Tuft")), this); Paint->SetTextureParameterValue("Signs", Ground.Signs);       // the meshes hold it
		FValleyShape S, F;
		const FVector3f Up(0, 0, 1);
		for (int32 K = 0; K < 8; ++K)
		{
			// A blade is two triangles that bend outward; it is seen from both sides.
			const float A = K * 2.4f, R = 3 + K * 2.6f, H = 34 - K * 1.6f;
			const FVector3f D(FMath::Cos(A), FMath::Sin(A), 0), O = D * R + FVector3f(0, 0, -4), Q(-D.Y * 3.4f, D.X * 3.4f, 0), M = O + D * 4 + FVector3f(0, 0, H * .6f), T = O + D * 13 + FVector3f(0, 0, H);
			const FLinearColor Lo(.42f, .42f, .42f), Mi(.68f, .68f, .68f), Hi(1, .97f, .83f);
			const FVector2f U0(0, 0), U1(0, .6f), U2(0, 1);
			S.Tri({ O - Q, M, O + Q }, { Up, Up, Up }, { Lo, Mi, Lo }, { U0, U1, U0 }); S.Tri({ O + Q, M, O - Q }, { Up, Up, Up }, { Lo, Mi, Lo }, { U0, U1, U0 });
			S.Tri({ M - Q * .75f, T, M + Q * .75f }, { Up, Up, Up }, { Mi, Hi, Mi }, { U1, U2, U1 }); S.Tri({ M + Q * .75f, T, M - Q * .75f }, { Up, Up, Up }, { Mi, Hi, Mi }, { U1, U2, U1 });
		}
		const FLinearColor Pale(.68f, .68f, .68f);
		for (int32 K = 0; K < 5; ++K)
		{
			const float A = K * 2.5f, R = 6 + K * 7, H = 20 + (K * 7) % 13;
			const FVector3f O(FMath::Cos(A) * R, FMath::Sin(A) * R, H);
			for (int32 E = 0; E < 5; ++E)
			{
				const float B = E * 1.2566f + K, C = B + .75f;
				F.Tri({ O, O + FVector3f(FMath::Cos(C) * 6.5f, FMath::Sin(C) * 6.5f, 3), O + FVector3f(FMath::Cos(B) * 6.5f, FMath::Sin(B) * 6.5f, 3) }, { Up, Up, Up }, { FLinearColor(.83f, .55f, .14f), Pale, Pale }, { FVector2f(0, 1), FVector2f(0, 1), FVector2f(0, 1) });
			}
		}
		Tuft = S.Build(Paint, 20); Flower = F.Build(Paint, 20);
		for (int32 K = 0; K < ANefesGround::Pieces * ANefesGround::Pieces; ++K) Grass.Add(Many(Tuft, 3, 62, false)), Flowers.Add(Many(Flower, 3, 70, false));
	}
	Dice D(uint32(Piece) * 7919 + 17);
	TArray<FTransform> G, F;
	TArray<float> Gc, Fc;
	constexpr int32 S = ANefesGround::Piece;
	const int32 X0 = Piece % ANefesGround::Pieces * S, Y0 = Piece / ANefesGround::Pieces * S;
	for (int32 Y = Y0; Y < Y0 + S; ++Y)
		for (int32 X = X0; X < X0 + S; ++X)
			for (int32 K = 0; K < 4; ++K)
			{
				const float A = X + D.unit(), B = Y + D.unit(), Turn = D.unit() * 360, Size = D.between(.8f, 1.35f), Luck = D.unit(), Shade = D.between(.85f, 1.2f);
				const size_t T = Land::at(X, Y);
				const nefes::Ground Of = W.land.ground[T];
				const Folk Who = W.land.region[T];
				if (W.taken[T] >= 0 || W.path[T] || W.land.wet(X, Y) || W.land.steep(X, Y) > 1.1f || Of == Ground::Kum || Of == Ground::Lav || (Of == Ground::Buz && Luck > .12f) || (Of == Ground::Asi && Luck > .3f) || (Of == Ground::Bazalt && Luck > .4f)) continue;
				if (const float H = Ground.Height(A, B); std::any_of(W.land.pools.begin(), W.land.pools.end(), [&](const Pool& P) { return FMath::Square(A - P.x) + FMath::Square(B - P.y) < FMath::Square(P.r + 1) && H < P.z + .05f; })) continue;       // the rim of a pool is wider than its tiles
				const float Thick = noise(A / 4.5f, B / 4.5f, 231);
				static const FLinearColor Leaf[] = { FLinearColor(.15f, .15f, .06f), FLinearColor(.20f, .23f, .12f), FLinearColor(.22f, .22f, .07f), FLinearColor(.46f, .40f, .18f), FLinearColor(.21f, .23f, .07f) }, Petal[] = { FLinearColor(.85f, .06f, .05f), FLinearColor(.50f, .26f, .62f), FLinearColor(.95f, .55f, .10f), FLinearColor(.16f, .30f, .95f), FLinearColor(1, .95f, .80f) }, Wild[] = { FLinearColor(.95f, .62f, .16f), FLinearColor(.95f, .90f, .78f), FLinearColor(.52f, .34f, .72f), FLinearColor(.85f, .30f, .26f) };
				const FTransform At(FRotator(0, Turn, 0), UNefesTown::Place(A, B, Ground.Height(A, B)), FVector(Size));
				// The terraces of Kaya are full of flowers when their water runs.
				if (Thick < (Who == Folk::Kaya && W.source[size_t(Folk::Kaya)] ? .25f : -.18f) && K < (Who == Folk::Ortak ? 2 : 1)) { F.Add(At); const FLinearColor& C = Who == Folk::Ortak ? Wild[int32((noise(A / 11, B / 11, 232) + 1) * 4.99f) % 4] : Petal[int32(Who)]; Fc.Append({ C.R, C.G, C.B }); }
				else if (Luck < .45f + Thick) { G.Add(At); const FLinearColor C = Leaf[int32(Who)] * Shade; Gc.Append({ C.R, C.G, C.B }); }
			}
	auto Fill = [](UInstancedStaticMeshComponent* M, const TArray<FTransform>& Where, const TArray<float>& Numbers)
	{
		M->ClearInstances();
		if (Where.IsEmpty()) return;
		M->AddInstances(Where, false, true);
		for (int32 I = 0; I < Where.Num(); ++I) M->SetCustomData(I, MakeArrayView(&Numbers[I * 3], 3));
		M->MarkRenderInstancesDirty();
	};
	Fill(Grass[Piece], G, Gc); Fill(Flowers[Piece], F, Fc);
}

void ANefesPlants::Planks()
{
	const Town& W = UNefesTown::Get(this)->Town;
	TArray<FTransform> Where;
	for (int32 Y = 0; Y < MapSize; ++Y)
		for (int32 X = 0; X < MapSize; ++X)
		{
			if (W.path[Land::at(X, Y)] != 3) continue;
			auto Way = [&](int32 A, int32 B) { return Land::inside(A, B) && W.path[Land::at(A, B)] ? 1 : 0; };
			// The boards lie across the way one walks.
			const bool bEast = Way(X - 1, Y) + Way(X + 1, Y) > Way(X, Y - 1) + Way(X, Y + 1);
			Where.Add(FTransform(FRotator(0, bEast ? 90 : 0, 0), UNefesTown::Place(X + .5f, Y + .5f, UNefesTown::DeckHeight(W.land.heightAt(X + .5f, Y + .5f)))));
		}
	if (!Boards && Where.IsEmpty()) return;
	if (!Boards)
	{
		FValleyShape S;
		const FLinearColor Wood(.34f, .22f, .13f);
		for (int32 K = 0; K < 6; ++K) S.Box(FVector3f(-83 + K * 33.3f, (K * 37 % 5 - 2) * 1.5f, -5), FVector3f(15, 99, 5), Wood * (.85f + .07f * (K * 5 % 6)));
		for (int32 E = -1; E <= 1; E += 2)
		{
			S.Box(FVector3f(0, E * 70, -17), FVector3f(100, 8, 8), Wood * .55f);
			for (int32 K = -1; K <= 1; K += 2) S.Box(FVector3f(K * 70, E * 92, -110), FVector3f(9, 9, 125), Wood * .6f);
		}
		Boards = Many(S.Build(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Plant"))), 2, 0, true);
	}
	Boards->ClearInstances();
	Boards->AddInstances(Where, false, true);
}
void ANefesPlants::Stumps()
{
	const Town& W = UNefesTown::Get(this)->Town;
	TArray<FTransform> Where;
	for (const Felled& F : W.felled)
		if (const Plant& P = W.land.plants[size_t(F.plant)]; stump(W, F)) Where.Add(FTransform(FRotator(0, P.turn, 0), UNefesTown::Place(P.x, P.y, W.land.heightAt(P.x, P.y)), FVector(F.size)));
	if (!Cut && Where.IsEmpty()) return;
	if (!Cut)
	{
		FValleyShape S;
		const FLinearColor Bark(.085f, .052f, .032f), Wood(.46f, .25f, .095f);
		auto At = [](int32 K, float R, float Z) { const float A = K * UE_TWO_PI / 9; return FVector3f(FMath::Cos(A) * R * (1 + .12f * (K * 5 % 9 % 3)), FMath::Sin(A) * R, Z + FMath::Cos(A) * 4); };
		for (int32 K = 0; K < 9; ++K)
		{
			const FVector3f A = At(K, 34, -8), B = At((K + 1) % 9, 34, -8), C = At(K, 24, 46), D = At((K + 1) % 9, 24, 46), E = At(K, 12, 46), G = At((K + 1) % 9, 12, 46);
			S.Flat(A, C, B, Bark); S.Flat(C, D, B, Bark * 1.3f); S.Flat(E, D, C, Wood); S.Flat(E, G, D, Wood); S.Flat(FVector3f(0, 0, 46), G, E, Wood * .62f);
		}
		Cut = Many(S.Build(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Plant"))), 2, 150, false);
	}
	Cut->ClearInstances();
	Cut->AddInstances(Where, false, true);
}
