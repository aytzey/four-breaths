#include "Life/NefesHouses.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/Elements.h"
#include "Engine/StaticMesh.h"
#include "Game/NefesTown.h"
#include "GameFramework/Actor.h"
#include "Life/NefesGlow.h"
#include "Life/NefesMesh.h"
#include "Life/NefesSparks.h"
#include "Materials/MaterialInstanceDynamic.h"

static float Smooth(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
static FColor Bright(nefes::Folk F) { static const FColor All[] = { FColor(255, 120, 60), FColor(120, 190, 255), FColor(190, 220, 110), FColor(255, 214, 120), FColor(255, 226, 170) }; return All[int32(F)]; }

FTransform FNefesHouses::Spot(const nefes::BuildingDef& D, int32 X, int32 Y, int32 Turn, float Height)
{
	return FTransform(FRotator(0, Turn * 90, 0), UNefesTown::Place(X + nefes::Town::width(D, Turn) / 2.f, Y + nefes::Town::depth(D, Turn) / 2.f, Height));
}
FTransform FNefesHouses::Stands(const nefes::BuildingDef& D, const nefes::Building& B)
{
	const float Lean = LeanOf(B) * .7f, Way = B.id * 2.39996f;
	return FTransform(FRotator(Lean * FMath::Sin(Way), 0, Lean * FMath::Cos(Way) * .7f)) * Spot(D, B.x, B.y, B.turn, B.height - LeanOf(B) * .02f);
}
float FNefesHouses::Dark(float H) { return H > 12 ? Smooth(17.3f, 19.3f, H) : 1 - Smooth(5, 6.7f, H); }

void FNefesHouses::Begin(AActor* InOwner, FNefesSparks* InSparks, FNefesGlow* InGlow)
{
	Owner = InOwner; Sparks = InSparks; Glow = InGlow;
	FNefesShape Pole; Pole.Box(FVector3f(0, 0, .5f), FVector3f(1, 1, 1), FColor(146, 104, 62, 0));
	Poles = NefesMesh::Many(Owner, Pole.Done(TEXT("Thing")), 5);
}
UInstancedStaticMeshComponent* FNefesHouses::Of(UNefesTown& T, int32 Def)
{
	const nefes::BuildingDef& D = T.Defs.buildings[Def];
	return NefesMesh::Many(Owner, UNefesTown::Say(D.mesh), D.folk, FVector(D.d * 1.7f, D.w * 1.7f, D.kind == "sus" ? 1.5f : 4.f));
}
/** Only when the town changed: kinds of which something came, went or moved are laid out anew. */
void FNefesHouses::Rebuild(UNefesTown& T)
{
	++Round;
	TSet<int32> Changed;
	if (bFresh) Kinds.GetKeys(Changed);            // another town: kinds it does not have must go as well
	for (const nefes::Building& B : T.Town.buildings)
	{
		const nefes::BuildingDef& D = T.Town.def(B);
		const FTransform At = Stands(D, B);
		FHouse* H = Houses.Find(B.id);
		if (!H)
		{
			H = &Houses.Add(B.id);
			H->Luck = FMath::Frac(B.id * .618034f); H->bDone = B.built >= 1;
			Changed.Add(B.def);
			if (!bFresh) Sparks->Dust(At.GetLocation(), D.w * 200, D.d * 200, 10 + D.w * 2);
		}
		else if (!H->At.Equals(At)) { Changed.Add(B.def); if (!bFresh) Sparks->Dust(At.GetLocation(), D.w * 200, D.d * 200, 12); }
		H->Def = B.def; H->At = At; H->Lean = LeanOf(B); H->bTurns = T.Defs.file("nokta")[D.mesh].has("turns"); H->Round = Round;
		H->Tiles = FIntRect(B.x, B.y, B.x + nefes::Town::width(D, B.turn), B.y + nefes::Town::depth(D, B.turn));
	}
	for (auto It = Houses.CreateIterator(); It; ++It)
		if (It->Value.Round != Round)
		{
			Changed.Add(It->Value.Def);
			const FIntPoint Size = It->Value.Tiles.Size();
			Sparks->Dust(It->Value.At.GetLocation(), Size.X * 200, Size.Y * 200, 16);
			It.RemoveCurrent();
		}
	for (int32 Def : Changed)
	{
		UInstancedStaticMeshComponent*& M = Kinds.FindOrAdd(Def);
		if (!M) M = Of(T, Def);
		TArray<FTransform> At; TArray<float> N;
		for (auto& [Id, H] : Houses) if (H.Def == Def) { H.Index = At.Add(H.At); H.Lit = H.Cut = -1; N.Append({ 0, H.Luck, H.bDone ? 0.f : 1.f, 0, 0 }); }
		NefesMesh::Set(M, At, N);
	}
	bFresh = false;
}
void FNefesHouses::Tick(UNefesTown& T, float Dt)
{
	if (Seen != T.Town.version) { Seen = T.Town.version; Rebuild(T); NextWork = 0; }
	const float Hour = T.Town.hour(), Now = Owner->GetWorld()->GetTimeSeconds();
	const float Gone = FMath::Fmod(T.Town.day, 5.0);      // days into the season
	const std::vector<float>& Deep = T.Town.fields.snow; const bool bLaid = std::any_of(Deep.begin(), Deep.end(), [](float V) { return V > 0; });
	const float Year = T.Town.season() == 3 ? Smooth(.1f, 1.75f, Gone) : T.Town.season() == 0 && T.Town.day >= 5 ? 1 - Smooth(0, 1.1f, Gone) : 0;      // as on the ground (NefesSky, Lie)
	TArray<FTransform> Beams; TArray<float> BeamNumbers;
	for (const nefes::Building& B : T.Town.buildings)
	{
		FHouse* H = Houses.Find(B.id);
		if (!H) continue;
		UInstancedStaticMeshComponent* M = Kinds[H->Def];
		const nefes::BuildingDef& D = T.Defs.buildings[H->Def];
		const float High = NefesMesh::High(D) * 100, Snow = bLaid ? Smooth(0, .22f, Deep[nefes::Land::at(H->Tiles.Min.X + H->Tiles.Width() / 2, H->Tiles.Min.Y + H->Tiles.Height() / 2)]) : Year;
		if (!H->bDone && B.built >= 1)
		{
			H->bDone = true; H->Since = 0;
			Sparks->Dust(H->At.GetLocation(), D.w * 200, D.d * 200, 18);
			Sparks->Burst(H->At.GetLocation() + FVector(0, 0, High * .8f), Bright(D.folk), 22, 330);
		}
		// Done: it stretches once like somebody who gets up, then stands.
		if (H->Lean != LeanOf(B)) { H->Lean = LeanOf(B); H->At = Stands(D, B); if (H->Glow >= 0) M->UpdateInstanceTransform(H->Index, H->At, true, true, true); }
		const bool bMoves = H->Since < 1.3f, bHeld = T.Hand == ENefesHand::Move && T.HandId == B.id;
		if (bMoves || bHeld || H->Lit < 0)
		{
			H->Since += Dt;
			const float S = H->Since < 1.3f ? .13f * FMath::Sin(H->Since * 13) * FMath::Exp(-H->Since * 4.2f) : 0;
			FTransform At = H->At;
			At.SetScale3D(bHeld ? FVector(.001) : FVector(1 - S * .5f, 1 - S * .5f, 1 + S));
			M->UpdateInstanceTransform(H->Index, At, true, false, true);
		}
		else if (H->Glow < 0) { M->UpdateInstanceTransform(H->Index, H->At, true, false, true); H->Glow = 0; }
		if (bHeld) H->Glow = -1;                    // so that it comes back when the hand lets go
		// Every house has its own evening; at night few sit up, at dawn some light it again.
		const float Late = H->Luck * 1.7f;
		float Lit = Hour > 12 ? Smooth(16.7f + Late, 18 + Late, Hour) * (1 - .72f * Smooth(21.8f + Late, 23.6f + Late, Hour)) : .28f + .4f * Smooth(4.6f + Late * .4f, 5.6f + Late * .4f, Hour) - .68f * Smooth(6.2f + Late * .4f, 7.2f + Late * .4f, Hour);
		if (D.kind != "ev" && Hour > 12) Lit = FMath::Max(Lit, .5f * Smooth(17, 18, Hour));
		// In the new game there is no light without a fire, and it is as bright as that burns. With Ember only the gable over the hearth glows (2 and more: see the paint).
		if (T.Town.winter)
		{
			const nefes::FireAt* F = nefes::fireOf(T.Town, B.id); static const float Bright[] = { 0, .22f, .55f, 1, 1.15f };
			if (F || D.kind == "ev") Lit = F ? FMath::Min(1.f, FMath::Max(Lit, .25f * float(F->state > nefes::FireAt::Embers)) * Bright[F->state]) : 0;
			// Lanterns are the watcher's: half a watch goes home at midnight.
			else if (T.Town.customs.watch < 2) Lit = Hour > 12 ? Lit * (1 - Smooth(23.4f, 24, Hour)) : 0;
			else if (Hour < 12) Lit = .5f * (1 - Smooth(5.6f, 6.6f, Hour));
		}
		if (B.built < 1) Lit = 0;
		if (D.kind == "ev" && D.folk == nefes::Folk::Kor) Lit += 2;
		const float Cut = B.built >= 1 ? 0 : High * FMath::Lerp(.07f, 1.f, FMath::Max(0.f, B.built));
		const float Goal = B.id == T.PickedBuilding ? 1.f : B.id == T.OverBuilding ? .55f : 0.f;
		const float Picked = FMath::Abs(H->Glow - Goal) < .02f ? Goal : FMath::FInterpTo(FMath::Max(0.f, H->Glow), Goal, Dt, 12);
		if (FMath::Abs(Lit - H->Lit) > .012f || Cut != H->Cut || (H->Glow >= 0 && Picked != H->Glow) || FMath::Abs(Snow - H->Snow) > .02f)
		{
			H->Lit = Lit; H->Cut = Cut; H->Snow = Snow; if (H->Glow >= 0) H->Glow = Picked;
			M->SetCustomData(H->Index, TArray<float>{ Lit, H->Luck, Cut, FMath::Max(0.f, Picked), Snow });
		}
		if (B.built < 1)
		{
			const FVector At = H->At.GetLocation(), Half(H->Tiles.Height() * 100 - 14, H->Tiles.Width() * 100 - 14, 0);
			const float Top = FMath::Min(High, Cut + 130) + 40;
			auto Beam = [&](FVector P, FVector Size) { Beams.Add(FTransform(FQuat::Identity, At + P, Size)); BeamNumbers.Append({ 1, 1, 1, 0, 0 }); };
			for (int32 K = 0; K < 4; ++K) Beam(FVector(K & 1 ? Half.X : -Half.X, K & 2 ? Half.Y : -Half.Y, -30), FVector(14, 14, Top + 60));
			for (float Z = 150; Z < Top; Z += 170) for (int32 K = -1; K <= 1; K += 2) { Beam(FVector(K * Half.X, 0, Z), FVector(26, Half.Y * 2 + 60, 8)); Beam(FVector(0, K * Half.Y, Z), FVector(Half.X * 2 + 60, 26, 8)); }
			if ((Poled -= Dt * T.Speed) < 0) { Poled = .45f; FSpark S; S.Kind = ESpark::Smoke; S.Dye = FColor(190, 168, 136); S.At = At + FVector(FMath::FRandRange(-Half.X, Half.X), FMath::FRandRange(-Half.Y, Half.Y), Cut); S.Go = FVector3f(0, 0, 55); S.Life = 1.3f; S.From = 40; S.To = 150; Sparks->Throw(S); }
		}
	}
	NefesMesh::Set(Poles, Beams, BeamNumbers);
	Turn(T, Dt);
	Sparks->Night(Dark(Hour));
	if (Glow->bOpen && Dark(Hour) > 0) Shine(T);
	if (Now > NextWork) { NextWork = Now + 1.5f; Steady(T); }
	Ghost(T, Dt);
}
void FNefesHouses::Notice(UNefesTown& T, const nefes::Notice& N)
{
	FVector At = N.x >= 0 ? T.OnGround(N.x, N.y) : FVector::ZeroVector;
	if (const nefes::Person* P = T.Town.person(N.person)) At = UNefesTown::Place(P->x, P->y, T.Town.feet(*P)) + FVector(0, 0, 160);
	if (const FHouse* H = Houses.Find(N.building)) At = H->At.GetLocation() + FVector(0, 0, NefesMesh::High(T.Defs.buildings[H->Def]) * 80);
	if (At.IsZero()) return;
	switch (N.kind)
	{
	case nefes::Notice::WishDone: Sparks->Burst(At, FColor(255, 96, 110), 14, 200, ESpark::Heart); Sparks->Burst(At, FColor(255, 214, 120), 20, 320); break;
	case nefes::Notice::Joy: Sparks->Burst(At, FColor(255, 110, 120), 5, 130, ESpark::Heart); break;
	case nefes::Notice::Joined: Sparks->Burst(At, FColor(255, 226, 170), 16, 260); break;
	case nefes::Notice::Discovery: case nefes::Notice::Made: case nefes::Notice::Unlock: Sparks->Burst(At, FColor(140, 214, 255), 26, 340); break;
	case nefes::Notice::Source: for (int32 I = 0; I < 5; ++I) Sparks->Firework(At + FVector(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-900.f, 900.f), 0), Bright(nefes::Folk(I % 4))); break;
	default: break;
	}
}
/** What the windows and lanterns of the houses throw on the ground around them. */
void FNefesHouses::Shine(UNefesTown& T)
{
	const nefes::Json& Book = T.Defs.file("nokta");
	const float N = Dark(T.Town.hour());
	for (auto& [Id, H] : Houses)
	{
		if (!H.bDone) continue;
		// Embers light the benches, the great fire the whole square.
		if (T.Defs.buildings[H.Def].id == "ocak" && !T.Town.winter) { const bool bBurns = T.Town.chapter > 5; Glow->Add(H.At.GetLocation(), bBurns ? 17 : 12, FLinearColor(1, .42f, .1f) * N * (bBurns ? 1.5f : 1.f)); }
		// A window lights what is before it: the higher it sits the farther out its light lies, and a big one gives more.
		const bool bOnly = H.Lit >= 2; const float Lit = bOnly ? H.Lit - 2 : H.Lit;      // only the gable
		for (const nefes::Json& L : Book[T.Defs.buildings[H.Def].mesh]["lamps"].list)
		{
			if (bOnly && L[2].num() < 3 && L[4].num() <= 0) continue;
			const FVector P(L[0].num(), L[1].num(), 0); const bool bLantern = L[4].num() > 0;
			if (bLantern || L[3].num() > .3f) Glow->Add(H.At.TransformPosition((P + P.GetSafeNormal() * (bLantern ? .3f : 1.1f + .6f * L[2].num())) * 100), bLantern ? 7 : 6, FLinearColor(1, .55f, .19f) * N * (bLantern ? .55f : FMath::Clamp(L[3].num(), .3f, .8f) * Lit));
		}
	}
	// Fires of the new game, in the open and in the hearth of the square.
	static const float Reach[] = { 0, 5, 8, 12, 17 }, Power[] = { 0, .35f, .7f, 1, 1.5f };
	for (const nefes::FireAt& F : T.Town.fires)
	{
		const nefes::Building* B = F.building < 0 ? nullptr : T.Town.building(F.building); const FHouse* H = B ? Houses.Find(B->id) : nullptr;
		if (F.state == nefes::FireAt::Out || (B && T.Town.def(*B).id != "ocak")) continue;
		Glow->Add(H ? H->At.GetLocation() : T.OnGround(F.x, F.y), Reach[F.state], FLinearColor(1, .42f, .1f) * N * Power[F.state]);
	}
	const std::vector<int>& Burns = T.Town.fields.burns; const int32 Each = 1 + int32(Burns.size()) / 16;
	for (int32 I = 0; I < int32(Burns.size()); I += Each) Glow->Add(T.OnGround(Burns[I] % nefes::MapSize + .5f, Burns[I] / nefes::MapSize + .5f), 11, FLinearColor(1, .36f, .08f) * N * (.4f + T.Town.fields.blaze[size_t(Burns[I])]));
}
/** What the wind turns: "turns" in data/nokta.json, [model, x, y, z, how wide, turns a minute]. The axle looks to the front. */
void FNefesHouses::Turn(UNefesTown& T, float Dt)
{
	const nefes::Json& Book = T.Defs.file("nokta");
	Spin += Dt * T.Speed * (.4f + T.Wind);
	TMap<FString, TPair<TArray<FTransform>, TArray<float>>> All;
	for (auto& [Id, H] : Houses)
		if (H.bTurns) for (const nefes::Json& J : Book[T.Defs.buildings[H.Def].mesh]["turns"].list)
		{
			const FString Name = UNefesTown::Say(J[0].str());
			const UStaticMesh* Mesh = NefesMesh::Find(Name);
			if (!Mesh || !H.bDone || (T.Hand == ENefesHand::Move && T.HandId == Id)) continue;
			auto& [At, N] = All.FindOrAdd(Name);
			const FBox Box = Mesh->GetBoundingBox();
			At.Add(FTransform(-Box.GetCenter()) * FTransform(FRotator(0, 0, 360 * (H.Luck + Spin * J[5].num() / 60)), FVector(J[1].num(), J[2].num(), J[3].num()) * 100, FVector(J[4].num() * 100 / Box.GetSize().Y)) * H.At);
			N.Append({ 0, H.Luck, 0, FMath::Max(0.f, H.Glow), H.Snow });
			if (!Wheels.Contains(Name)) Wheels.Add(Name, NefesMesh::Many(Owner, Name, nefes::Folk::Esin, FVector(1)));
		}
	for (auto& [Name, M] : Wheels) { const auto* A = All.Find(Name); NefesMesh::Set(M, A ? A->Key : TArray<FTransform>(), A ? A->Value : TArray<float>()); }
}
/** A Source that woke up is seen from everywhere: a slow turning column of what its folk lives by. */
void FNefesHouses::Awake(nefes::Folk Folk, const FVector& At, TArray<FSpark>& All)
{
	static const ESpark Kinds[] = { ESpark::Ember, ESpark::Drop, ESpark::Leaf, ESpark::Petal };
	static const FColor Dyes[] = { FColor(255, 128, 48), FColor(170, 220, 255), FColor(150, 200, 90), FColor(250, 246, 232) };
	for (int32 I = 0; I < 28; ++I)
	{
		const float W = I * 2.39996f;
		FSpark S; S.Kind = Kinds[int32(Folk)]; S.Dye = Dyes[int32(Folk)]; S.Life = 7; S.Late = S.Life * I / 28; S.From = 26; S.To = 14;
		S.At = At + FVector(FMath::Cos(W), FMath::Sin(W), 0) * (120 + 13 * I) + FVector(0, 0, 60); S.Go = FVector3f(-FMath::Sin(W) * 70, FMath::Cos(W) * 70, 190 + 6 * (I % 7));
		All.Add(S);
	}
	FSpark S; S.Kind = ESpark::Lamp; S.At = At + FVector(0, 0, 500); S.Life = 5; S.From = S.To = 2400; S.Dye = Bright(Folk); All.Add(S);
}
/** The lasting lights and vapours of the buildings. Places come from data/nokta.json, in metres from the middle of the model. */
void FNefesHouses::Steady(UNefesTown& T)
{
	TArray<FSpark> All;
	const nefes::Json& Book = T.Defs.file("nokta");
	const float Hour = T.Town.hour();
	uint32 Mark_ = HashCombine(GetTypeHash(T.Town.version), GetTypeHash(T.Town.chapter));
	// Smoke says how a fire burns: a thread over embers, a column over a fierce one; wet wood smokes thick and pale, charcoal hardly at all. It leans with the wind.
	const nefes::Weather Sky = T.Town.weather(); const int32 Blow = T.Town.winter ? FMath::RoundToInt(Sky.wind * 5) : 1, Way = FMath::RoundToInt(Sky.from / 30);
	const FVector2f To(-FMath::Cos(Way * PI / 6), -FMath::Sin(Way * PI / 6)); const FVector3f Lean = T.Town.winter ? FVector3f(-To.Y, To.X, 0) * (12 + 26.f * Blow) : FVector3f(-20, 28, 0);
	if (T.Town.winter) Mark_ = HashCombine(Mark_, GetTypeHash(Blow * 16 + Way));
	auto Column = [&](const nefes::FireAt& F, const FVector& From, float Wide)
	{
		static const int32 Many[] = { 0, 3, 6, 10, 14 }; static const float Up[] = { 0, 45, 70, 110, 150 }, Big[] = { 0, .5f, .7f, 1, 1.3f };
		const nefes::FireAt::State State = F.banked ? nefes::FireAt::Embers : F.state; const float Wet = F.green * (1 - F.coal), Dry = 1 - .8f * F.coal; const int32 Count = FMath::CeilToInt(Many[State] * Dry * (1 + .15f * Wet));
		for (int32 K = 0; K < Count; ++K)
		{
			FSpark S; S.Kind = ESpark::Smoke; S.At = From; S.Life = 9; S.Late = S.Life * K / Count; S.Go = Lean + FVector3f(0, 0, Up[State] * (1 - .15f * Wet)); S.Fall = -11; S.From = 24 * Wide * Big[State]; S.To = 170 * Wide * Big[State] * (1 + .35f * Wet);
			S.Dye = FMath::Lerp(FLinearColor(.60f, .57f, .57f), FLinearColor(.80f, .78f, .70f), Wet).ToFColorSRGB(); All.Add(S);
		}
	};
	auto Say = [&](const nefes::FireAt& F) { Mark_ = HashCombine(Mark_, GetTypeHash(((F.id * 8 + int32(F.state)) * 8 + FMath::RoundToInt(F.green * 7)) * 8 + FMath::RoundToInt(F.coal * 3) * 2 + F.banked)); };
	for (const nefes::FireAt& F : T.Town.fires)
		if (F.building < 0 && F.state != nefes::FireAt::Out)
		{
			const FVector At = T.OnGround(F.x, F.y); const float Z = .35f + .2f * F.state; Say(F); Column(F, At + FVector(0, 0, 60), .5f);
			if (F.state >= nefes::FireAt::Low) for (int32 K = 0; K < 3; ++K) { FSpark S; S.Kind = ESpark::Flame; S.At = At + FVector(FMath::Cos(K * 2.1f) * 14, FMath::Sin(K * 2.1f) * 14, 30 * Z) ; S.Life = 900; S.From = S.To = 52 * Z; All.Add(S); }
			else { FSpark S; S.Kind = ESpark::Coals; S.At = At + FVector(0, 0, 12); S.Life = 900; S.From = S.To = 40; All.Add(S); }
			for (int32 K = 0; K < 3; ++K) { FSpark S; S.Kind = ESpark::Ember; S.Dye = FColor(255, 150, 60); S.At = At + FVector(0, 0, 25); S.Life = 2.4f; S.Late = .8f * K; S.Go = FVector3f(0, 0, 110) + Lean * .5f; S.From = 8; S.To = 3; All.Add(S); }
		}
	// A loose fire: flames where it is, on the roof when it has a house. shortcut: of a very wide one only every nth tile, until fires become wider than a hundred tiles.
	const std::vector<int>& Burns = T.Town.fields.burns; const int32 Each = 1 + int32(Burns.size()) / 100;
	for (int32 I = 0; I < int32(Burns.size()); I += Each)
	{
		const int32 L = Burns[I]; const float Hot = FMath::RoundToInt(FMath::Min(T.Town.fields.blaze[size_t(L)], 1.f) * 3) / 3.f, Much = .5f + .8f * Hot; Mark_ = HashCombine(Mark_, GetTypeHash(L * 4 + int32(Hot * 3.1f)));
		FVector At = T.OnGround(L % nefes::MapSize + .5f, L / nefes::MapSize + .5f);
		if (const nefes::Building* B = T.Town.building(T.Town.taken[size_t(L)])) if (const FHouse* H = Houses.Find(B->id))
		{	// up the roof: the nearer to its middle, the higher
			const FVector Mid = H->At.GetLocation(); const float High = NefesMesh::High(T.Town.def(*B)) * 100, Off = FVector::Dist2D(At, Mid) / 400; At = FMath::Lerp(At, FVector(Mid.X, Mid.Y, At.Z), .3f) + FVector(0, 0, High * FMath::Lerp(.7f, .3f, FMath::Min(Off, 1.f)));
		}
		for (int32 K = 0; K < 2; ++K)
		{	// anywhere in and about its tile, and of any size, so that no rows are seen
			auto Luck = [&](int32 M) { const float V = FMath::Sin(L * 12.9898f + K * 4.1f + M * 78.233f) * 43758.547f; return V - FMath::FloorToFloat(V); };
			FSpark S; S.Kind = ESpark::Flame; S.Fall = 1; S.Dye = FColor(255, 120, 0); S.At = At + FVector(Luck(1) - .5f, Luck(2) - .5f, 0) * 115; S.Life = 900; S.From = S.To = (62 + 75 * FMath::Square(Luck(3))) * Much * (K ? .75f : 1) * 1.1f; All.Add(S);
		}
		for (int32 K = 0; K < 3; ++K) { FSpark S; S.Kind = ESpark::Smoke; S.At = At + FVector(0, 0, 90); S.Life = 7; S.Late = S.Life * K / 3; S.Go = Lean * 1.4f + FVector3f(0, 0, 120); S.Fall = -11; S.From = 60 * Much; S.To = 330 * Much; S.Dye = FColor(116, 104, 100); All.Add(S); }
		FSpark S; S.Kind = ESpark::Ember; S.Dye = FColor(255, 140, 50); S.At = At + FVector(0, 0, 60); S.Life = 2.8f; S.Go = Lean + FVector3f(0, 0, 150); S.From = 10; S.To = 3; All.Add(S);
	}
	for (bool bAwake : T.Town.source) Mark_ = Mark_ * 2 + bAwake;
	for (const nefes::Building& B : T.Town.buildings)
	{
		const FHouse* H = Houses.Find(B.id);
		if (!H || B.built < 1) continue;
		const nefes::BuildingDef& D = T.Defs.buildings[H->Def];
		const nefes::Json& P = Book[D.mesh];
		auto At = [&](const nefes::Json& J) { return H->At.TransformPosition(FVector(J[0].num(), J[1].num(), J[2].num()) * 100); };
		for (const nefes::Json& L : P["lamps"].list)
			if (L[4].num() > 0) { FSpark S; S.Kind = ESpark::Lamp; S.At = At(L); S.Life = 5; S.From = S.To = 220 + L[3].num() * 500; S.Dye = FColor(255, 170, 74); All.Add(S); }
		if (D.kind == "anit" && D.folk != nefes::Folk::Ortak && T.Town.source[int32(D.folk)]) Awake(D.folk, H->At.GetLocation(), All);
		// The hearth is cold until the four have lit it together; before that its ashes grow warm.
		if (D.id == "ocak" && T.Town.chapter < 5 && !T.Town.winter) continue;
		const nefes::FireAt* F = T.Town.winter ? nefes::fireOf(T.Town, B.id) : nullptr; if (F) Say(*F);
		const bool bBusy = T.Town.winter && (F || D.homes > 0 || D.id == "ocak") ? F && F->state != nefes::FireAt::Out : D.jobs > 0 ? B.recipe >= 0 && !B.people.empty() && Hour > 6 && Hour < 20 : D.homes > 0 ? !B.people.empty() && (Hour < 9 || Hour > 16.5f) && Hour > 5 && Hour < 23 : true;
		Mark_ = HashCombine(Mark_, GetTypeHash(B.id * 2 + bBusy));
		auto Plume = [&](const char* Key, ESpark Kind, FColor Dye, int32 Count, float Life, float Rise, float From, float To)
		{
			for (const nefes::Json& J : P[Key].list)
				for (int32 K = 0; K < Count; ++K) { FSpark S; S.Kind = Kind; S.At = At(J); S.Dye = Dye; S.Life = Life; S.Late = Life * K / Count; const float Z = J[3].num(1); S.Go = FVector3f(-20, 28, Rise); S.From = From * Z; S.To = To * Z; if (Kind == ESpark::Smoke) S.Fall = -11; if (Kind == ESpark::Flame) S.At += FVector(FMath::Cos(K * 2.1f), FMath::Sin(K * 2.1f), 0) * From * Z * .28f; All.Add(S); }
		};
		// The bed of an open fire tells by itself how it stands: it covers the painted one, which glows in summer when nothing burns and lies under snow in winter when something does.
		if (T.Town.winter) Plume("coals", ESpark::Coals, !F || F->state == nefes::FireAt::Out ? FColor::Black : F->banked || F->state == nefes::FireAt::Embers ? FColor(120, 120, 120) : FColor::White, 1, 900, 0, 100, 100);      // the fourth number is its radius in metres
		if (!bBusy) continue;
		if (!F) Plume("smoke", ESpark::Smoke, FColor(212, 206, 206), 12, 9, 120, 24, 170);
		else if (!P["smoke"].list.empty()) for (const nefes::Json& J : P["smoke"].list) Column(*F, At(J), J[3].num(1) * 1.6f);
		else Column(*F, H->At.TransformPosition(FVector(0, 0, D.id == "ocak" ? 120 : NefesMesh::High(D) * 96)), .8f);      // a hole in the top of the roof
		Plume("steam", ESpark::Smoke, FColor(205, 212, 220), 6, 4.5f, 90, 60, 170);
		Plume("ember", ESpark::Ember, FColor(255, 120, 40), 5, 2.4f, 130, 16, 5);
		static const float Tall[] = { 0, 0, 46, 62, 84 };      // a low fire comes up to the hip, a fierce one stands over everybody
		if (F ? F->state >= nefes::FireAt::Low : D.id != "ocak" || T.Town.chapter > 5) { const float Z = F ? Tall[F->state] : 58; Plume("fire", ESpark::Flame, FColor::White, 3, 900, 0, Z, Z); }
		Plume("fire", ESpark::Ember, FColor(255, 150, 60), 6, 2.6f, 150, 11, 4);
	}
	// Fireflies where all four breaths meet.
	nefes::Dice Dice(77);
	for (int32 Y = 0; Y < nefes::MapSize; Y += 2)
		for (int32 X = 0; X < nefes::MapSize; X += 2)
			if (T.Town.taken[nefes::Land::at(X, Y)] < 0 && nefes::unionOf(T.Town.breath[nefes::Land::at(X, Y)]) == nefes::Union::Four && All.Num() < 1400) { FSpark S; S.Kind = ESpark::Firefly; S.At = T.OnGround(X + Dice.unit() * 2, Y + Dice.unit() * 2) + FVector(0, 0, 130); S.Life = 1000 + Dice.unit() * 100; S.From = S.To = 34; S.Dye = FColor(200, 255, 110); All.Add(S); }
	if (Mark_ == Marked) return;
	Marked = Mark_;
	Sparks->Steady(All);
}
void FNefesHouses::Ghost(UNefesTown& T, float Dt)
{
	const bool bGhost = (T.Hand == ENefesHand::Build || T.Hand == ENefesHand::Move) && T.HandDef >= 0 && T.Under.X >= 0;
	if (Held && (!bGhost || HeldDef != T.HandDef)) { Held->DestroyComponent(); Held = nullptr; }
	if (!bGhost) return;
	const nefes::BuildingDef& D = T.Defs.buildings[T.HandDef];
	const int32 W = nefes::Town::width(D, T.HandTurn), E = nefes::Town::depth(D, T.HandTurn);
	float Z = .6f; int32 Count = 0; float Sum = 0;
	for (int32 Y = 0; Y <= E; ++Y) for (int32 X = 0; X <= W; ++X) Sum += T.Town.land.heightAt(T.Under.X + X, T.Under.Y + Y), ++Count;
	Z = FMath::Max(Z, Sum / Count);
	const FTransform Goal = Spot(D, T.Under.X, T.Under.Y, T.HandTurn, Z);
	if (!Held)
	{
		Held = Of(T, T.HandDef); HeldDef = T.HandDef; HeldAt = Goal.GetLocation(); HeldTurn = T.HandTurn * 90;
		Held->CreateDynamicMaterialInstance(0);      // the paint it has already: one made from another one of these is black
		Held->SetCastShadow(false);
	}
	// It follows the hand softly, so that the eye can go with it.
	HeldAt = FMath::VInterpTo(HeldAt, Goal.GetLocation(), Dt, 22);
	HeldTurn += FMath::FindDeltaAngleDegrees(HeldTurn, T.HandTurn * 90.f) * FMath::Min(1.f, Dt * 16);
	CastChecked<UMaterialInstanceDynamic>(Held->GetMaterial(0))->SetVectorParameterValue("Ghost", T.HandWhy.empty() ? FLinearColor(.55f, 1, .62f, .42f) : FLinearColor(1, .16f, .1f, .72f));
	NefesMesh::Set(Held, { FTransform(FRotator(0, HeldTurn, 0), HeldAt + FVector(0, 0, 14 + 5 * FMath::Sin(Owner->GetWorld()->GetTimeSeconds() * 3))) }, { FMath::Max(.6f, Dark(T.Town.hour())), .3f, 0, .5f, 0 });
}
