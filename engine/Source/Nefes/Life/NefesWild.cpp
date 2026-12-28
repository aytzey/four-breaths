#include "Life/NefesWild.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Audio/NefesSound.h"
#include "Engine/StaticMesh.h"
#include "Game/NefesTown.h"
#include "GameFramework/Actor.h"
#include "Life/NefesHouses.h"
#include "Life/NefesMesh.h"
#include "Life/NefesSparks.h"
#include "Materials/MaterialInstanceDynamic.h"

using nefes::Land;

/** Gait: see NefesBeast in the shader; -1: a vehicle, painted like the houses. Pace in tiles a second. */
struct FKindInfo { const TCHAR* Mesh; int32 Gait; float Pace, WaitFrom, WaitTo; };
static const FKindInfo Info[] = {
	{ TEXT("hayvan_manda"), 1, .22f, 5, 16 }, { TEXT("hayvan_keci"), 1, .4f, 3, 10 }, { TEXT("hayvan_fok"), 3, .12f, 12, 40 }, { TEXT("hayvan_fok"), 3, .6f, 0, 3 }, { TEXT("hayvan_vatoz"), 2, 0, 0, 0 },
	{ TEXT("hayvan_semender"), 4, .25f, 5, 20 }, { TEXT("hayvan_turna"), 5, .2f, 4, 14 }, { TEXT("hayvan_kedi"), 1, .55f, 6, 25 }, { TEXT("hayvan_balik"), 3, 0, 0, 0 },
	{ TEXT("tasit_kayik"), -1, .7f, 12, 40 }, { TEXT("tasit_tekne"), -1, 4, 0, 0 }, { TEXT("tasit_yelkanat"), -1, 6, 0, 0 }, { TEXT("tasit_araba"), -1, 1.6f, 0, 0 }, { TEXT(""), 0, 0, 0, 0 } };

static float DirOf(FVector2f Way) { return FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)); }
static float Ground(const UNefesTown& T, FVector2f P) { return P.X >= 0 && P.Y >= 0 && P.X < nefes::MapSize && P.Y < nefes::MapSize ? T.Town.land.heightAt(P.X, P.Y) : T.Town.land.natural(P.X, P.Y); }
static bool IsDeep(const UNefesTown& T, int32 X, int32 Y) { return !T.Town.land.pond[Land::at(X, Y)] && T.Town.path[Land::at(X, Y)] == 0 && T.Town.taken[Land::at(X, Y)] < 0 && T.Town.land.abyss(X + .5f, Y + .5f) < -2 && T.Town.land.heightAt(X + .5f, Y + .5f) < -.35f; }

void FNefesWild::Begin(AActor* InOwner, FNefesSparks* InSparks)
{
	Owner = InOwner; Sparks = InSparks;
	for (int32 K = 0; K < Kinds; ++K)
	{
		if (K == Bird)
		{
			// A gull: a body one sees from every side, wings bent at the elbow, grey above and with dark tips.
			FNefesShape S; const FColor White(240, 240, 236, 0), Grey(150, 158, 170, 0), Tip(44, 46, 54, 0), Beak(226, 160, 60, 0);
			const FVector3f Nose(30, 0, 1), Tail(-34, 0, 2), Top(4, 0, 6), Under(4, 0, -6);
			for (float Side : { -1.f, 1.f })
			{
				const FVector3f Flank(4, 7 * Side, 0), A(15, 5 * Side, 2), B(-11, 5 * Side, 2), C(23, 38 * Side, 3), D(1, 40 * Side, 3), E(-8, 80 * Side, 2), F(12, 57 * Side, 3), G(-1, 57 * Side, 3);
				S.Face({ Nose, Flank, Top }, White); S.Face({ Tail, Top, Flank }, White); S.Face({ Nose, Under, Flank }, White); S.Face({ Tail, Flank, Under }, White);
				S.Face({ A, C, D, B }, Grey); S.Face({ C, F, G, D }, Grey); S.Face({ F, E, G }, Tip);
				S.Face({ FVector3f(-12, 0, 4), FVector3f(-44, 9 * Side, 2), FVector3f(-42, 0, 2) }, White);
			}
			S.Face({ Nose, FVector3f(38, 0, -1), FVector3f(29, 2, 0) }, Beak);
			Kinds_[K].M = NefesMesh::Many(Owner, S.Done(TEXT("Thing"), 60), 5);
			Kinds_[K].M->SetCastShadow(false);
			continue;
		}
		UStaticMesh* Mesh = NefesMesh::Find(Info[K].Mesh);
		if (!Mesh) continue;                       // an animal that is not modelled stays away
		FKind& F = Kinds_[K];
		F.M = NefesMesh::Many(Owner, Mesh, 5);
		F.Size = Mesh->GetBoundingBox().GetSize();
		if (Info[K].Gait < 0) continue;
		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(F.M->GetMaterial(0), F.M);
		Paint->SetVectorParameterValue("Size", FLinearColor(F.Size.X / 2, F.Size.Y / 2, F.Size.Z, Info[K].Gait));
		F.M->SetMaterial(0, Paint);
		F.M->SetBoundsScale(1.4f);
	}
}
void FNefesWild::Forget() { Beasts.Empty(); Jumps.Empty(); Way.Empty(); Visitor.clear(); Along = 0; Seen = -1; CartAt = CartNext = FIntPoint(-1, -1); Dice = nefes::Dice(7); }

bool FNefesWild::May(const UNefesTown& T, EKind Kind, FVector2f P) const
{
	const int32 X = FMath::FloorToInt(P.X), Y = FMath::FloorToInt(P.Y);
	if (!Land::inside(X, Y)) return false;
	const nefes::Town& W = T.Town;
	const size_t I = Land::at(X, Y);
	// Where a ship lies or will lie nobody rows.
	if (Kind == Rowboat && Coming == Ship && Way.Num() && FVector2f::DistSquared(P, Way.Last()) < 9) return false;
	if (Kind == Diver || Kind == Rowboat) return IsDeep(T, X, Y);
	if (W.taken[I] >= 0 || W.land.steep(X, Y) > (Kind == Goat ? 1.6f : 1.f) || W.land.ground[I] == nefes::Ground::Lav) return false;
	const float High = W.land.heightAt(P.X, P.Y);
	if (Kind == Seal) return High > .03f && High < 2.6f && !W.path[I];
	if (Kind == Crane) return High > -.25f && W.land.river(P.X, P.Y) < 7 && !W.path[I];
	return !W.land.wet(X, Y) && (Kind == Cat || !W.path[I]);
}
FVector2f FNefesWild::Near(const UNefesTown& T, EKind Kind, FVector2f Home, float Range)
{
	for (int32 Try = 0; Try < 60; ++Try)
	{
		const float W = Dice.unit() * 2 * UE_PI, R = Range * FMath::Sqrt(Dice.unit()) * (1 + Try / 30.f);
		const FVector2f P = Home + FVector2f(FMath::Cos(W), FMath::Sin(W)) * R;
		if (May(T, Kind, P)) return P;
	}
	return Home;
}
/** The land or the town changed: which herds there are, and where. */
void FNefesWild::Rebuild(UNefesTown& T)
{
	Deep.Reset();
	for (int32 Y = 0; Y < nefes::MapSize; ++Y) for (int32 X = 0; X < nefes::MapSize; ++X) if (IsDeep(T, X, Y)) Deep.Add(FIntPoint(X, Y));
	TArray<FHerd> Herds = {
		{ 1, Ox, FVector2f(24, 30), 6, 3 }, { 2, Goat, FVector2f(96, 26), 7, 5 }, { 3, Goat, FVector2f(84, 14), 6, 3 }, { 4, Seal, FVector2f(23, 92), 3, 3 }, { 11, Seal, FVector2f(31, 108), 4, 3 }, { 5, Diver, FVector2f(33, 98), 10, 3 },
		{ 6, Newt, FVector2f(97, 95), 6, 3 }, { 7, Newt, FVector2f(106, 84), 5, 2 }, { 8, Crane, FVector2f(48, 41), 6, 3 }, { 9, Crane, FVector2f(37, 64), 6, 3 }, { 10, Crane, FVector2f(66, 22), 5, 2 } };
	int32 Homes = 0;
	for (const nefes::Building& B : T.Town.buildings)
	{
		const nefes::BuildingDef& D = T.Town.def(B);
		if (B.built < 1) continue;
		const FVector2f At(B.x + nefes::Town::width(D, B.turn) / 2.f, B.y + nefes::Town::depth(D, B.turn) / 2.f);
		if (D.id == "esin_keci") Herds.Add({ 100 + B.id, Goat, At, 5, 4 });
		else if (D.id == "kaya_teras") Herds.Add({ 100 + B.id, Ox, At, 5, 1 });
		else if (D.id == "iskele" || D.id == "akar_balikci" || D.id == "akar_tekne") Herds.Add({ 100 + B.id, Rowboat, At, 9, 1 });
		// Every tenth home has a cat, and the cat has every tenth home.
		else if (D.homes > 0 && Homes++ % 10 == 1) Herds.Add({ 100 + B.id, Cat, At, 8, 1 });
	}
	Beasts.RemoveAll([&](const FBeast& B) { return !Herds.ContainsByPredicate([&](const FHerd& H) { return H.Key == B.Key; }); });
	for (const FHerd& H : Herds)
	{
		if (!Kinds_[H.Kind].M || Beasts.ContainsByPredicate([&](const FBeast& B) { return B.Key == H.Key; })) continue;
		FVector2f Home = H.Home;
		if (H.Kind == Rowboat)
		{
			// Its mooring is the water nearest to the door, but not next to another boat.
			float Best = 81; bool bFound = false;
			for (const FIntPoint& P : Deep)
			{
				const FVector2f Q(P.X + .5f, P.Y + .5f); const float D = FVector2f::DistSquared(Q, H.Home);
				if (D < Best && !Beasts.ContainsByPredicate([&](const FBeast& B) { return B.Kind == Rowboat && FVector2f::DistSquared(B.Home, Q) < 5; })) { Best = D; Home = Q; bFound = true; }
			}
			if (!bFound) continue;
		}
		for (int32 I = 0; I < H.Count; ++I)
		{
			FBeast B; B.Key = H.Key; B.Kind = H.Kind; B.Range = H.Range; B.Home = Home;
			B.At = B.Goal = H.Kind == Rowboat ? Home : Near(T, H.Kind, Home, H.Range);
			if (!May(T, H.Kind, B.At)) continue;
			B.Z = Ground(T, B.At); B.Dir = Dice.unit() * 360; B.Wait = Dice.unit() * Info[H.Kind].WaitTo;
			Beasts.Add(B);
		}
	}
}
void FNefesWild::Put(EKind Kind, const FVector& At, const FRotator& Turn, TConstArrayView<float> Numbers, float Size)
{
	FKind& F = Kinds_[Kind];
	if (!F.M) return;
	F.At.Add(FTransform(Turn, At, FVector(Size)));
	F.Numbers.Append(Numbers.GetData(), Numbers.Num());
}
/** One that walks, swims or rows about its home. */
void FNefesWild::Step(UNefesTown& T, FBeast& B, float Dt)
{
	const FKindInfo& I = Info[B.Kind];
	const float Hour = T.Town.hour(); const bool bNight = Hour < 5.5f || Hour > 20.5f;
	const FVector Size = Kinds_[B.Kind].Size;
	FVector2f To = B.Goal - B.At;
	float Went = 0;
	if (B.Wait > 0)
	{
		B.Wait -= Dt;
		if (B.Wait <= 0)
		{
			B.Goal = bNight && B.Kind == Rowboat ? B.Home : Near(T, B.Kind, B.Home, B.Range);
			if (bNight && B.Kind != Diver) B.Wait = FVector2f::Distance(B.Goal, B.At) < 1.5f || B.Kind != Rowboat ? 20 : 0;      // at night all rest
		}
	}
	else if (To.Size() < .25f) { B.Wait = FMath::Lerp(I.WaitFrom, I.WaitTo, Dice.unit()); B.Graze = Dice.unit() < .65f ? 1 : 0; }
	else
	{
		const float Off = FMath::FindDeltaAngleDegrees(B.Dir, DirOf(To));
		B.Dir += FMath::Clamp(Off, -1.f, 1.f) * FMath::Min(FMath::Abs(Off), Dt * (B.Kind == Rowboat ? 35 : 110));
		const float R = FMath::DegreesToRadians(B.Dir), Go = I.Pace * Dt * FMath::Clamp(1.2f - FMath::Abs(Off) / 70, 0.f, 1.f);
		const FVector2f Next = B.At + FVector2f(FMath::Cos(R), FMath::Sin(R)) * Go;
		// What came to stand in a place where it may not be (somebody built there) walks out of it.
		if (May(T, B.Kind, Next) || !May(T, B.Kind, B.At)) { B.At = Next; Went = Go; }
		else B.Goal = Near(T, B.Kind, B.Home, B.Range), B.Wait = .4f;
	}
	const bool bSwims = B.Kind == Diver || B.Kind == Rowboat;
	B.Walk = FMath::FInterpTo(B.Walk, Went > 0 ? 1.f : 0.f, Dt, 4);
	// A leg reaches .87 of its length ahead and as much back: the foot that stands does not slide.
	B.Phase = FMath::Fmod(B.Phase + (I.Gait == 3 ? Went * 6 + Dt * .8f : Went * 200 / (Size.Z * (I.Gait == 5 ? .72f : .78f)) * 2 * UE_PI), 2000 * UE_PI);
	B.Pose = FMath::FInterpTo(B.Pose, B.Wait > 0 && Went == 0 && !bSwims && B.Kind != Cat ? B.Graze : 0.f, Dt, 1.6f);
	const float High = bSwims ? 0 : Ground(T, B.At);
	B.Z = FMath::FInterpTo(B.Z, High, Dt, 8);
	const float R = FMath::DegreesToRadians(B.Dir), Half = Size.X / 400;
	const FVector2f Nose = FVector2f(FMath::Cos(R), FMath::Sin(R)) * Half;
	const float Now = Clock + B.Key * 3;
	if (B.Kind == Rowboat)
	{
		const FVector At = UNefesTown::Place(B.At.X, B.At.Y, -.2f + .04f * FMath::Sin(Now * 1.3f));
		Put(Rowboat, At, FRotator(1.6f * FMath::Sin(Now * 1.1f), UNefesTown::Yaw(B.Dir) + 180, 2.2f * FMath::Sin(Now * .9f)), { 0, .5f, 0, 0, 0 });
		if (!bNight || FVector2f::Distance(B.At, B.Home) > 1) { FNefesGuest G; G.Folk = nefes::Folk::Akar; G.Look = B.Key & 1; G.Dir = B.Dir; const bool bRows = B.Walk > .5f; G.Move = bRows ? TEXT("row") : TEXT("sit"); G.Feet = At + FRotator(0, UNefesTown::Yaw(B.Dir), 0).RotateVector(bRows ? FVector(0, 0, 34) : FVector(-90, 0, 42)); Guests.Add(G); }      // on the planks, or on the bench at the back
		if (Went > 0 && FMath::Fmod(Now, 1.21f) < Dt) Sparks->Burst(At + FVector(0, 0, 10), FColor(214, 236, 246), 4, 90, ESpark::Drop);
		return;
	}
	if (B.Kind == Diver)
	{
		Put(Diver, UNefesTown::Place(B.At.X, B.At.Y, -Size.Z / 230 + .1f * FMath::Sin(Now * .8f)), FRotator(4 * FMath::Sin(Now * .8f + 1), UNefesTown::Yaw(B.Dir) + 180, 0), { 0, B.Phase, FMath::Max(B.Walk, .3f), .5f, 0 });
		return;
	}
	const float Slope = FMath::RadiansToDegrees(FMath::Atan2(Ground(T, B.At + Nose) - Ground(T, B.At - Nose), Half * 4));
	Put(B.Kind, UNefesTown::Place(B.At.X, B.At.Y, B.Z), FRotator(-FMath::Clamp(Slope, -28.f, 28.f), UNefesTown::Yaw(B.Dir) + 180, 0), { 0, B.Phase, B.Walk, B.Pose, 0 }, .9f + .2f * FMath::Frac(B.Home.X * .37f + (&B - Beasts.GetData()) * .618f));
}
/** Fish that jump, and the rings they leave. */
void FNefesWild::Water(UNefesTown& T, float Dt)
{
	if (!Kinds_[Fish].M || Deep.IsEmpty()) return;
	if ((NextJump -= Dt) < 0)
	{
		// Two or three of a school, one after the other, mostly in the river, where people pass.
		FIntPoint P = Deep[Dice.below(Deep.Num())];
		for (int32 Try = 0; Try < 8 && T.Town.land.river(P.X, P.Y) > 5; ++Try) P = Deep[Dice.below(Deep.Num())];
		const float Dir = Dice.unit() * 360;
		for (int32 I = Dice.below(3); I >= 0; --I) Jumps.Add({ UNefesTown::Place(P.X + .5f + Dice.between(-.5f, .5f), P.Y + .5f + Dice.between(-.5f, .5f), 0), Dir + Dice.between(-25, 25), -.35f * I, false });
		NextJump = Dice.between(1.2f, 4);
	}
	constexpr float Air = 1.05f, Up = 420, Pull = 2 * Up / Air;
	for (FJump& J : Jumps)
	{
		J.Age += Dt;
		if (J.Age < 0) continue;
		const FVector Ahead = FRotator(0, UNefesTown::Yaw(J.Dir), 0).Vector();
		if (!J.bIn) { J.bIn = true; Sparks->Burst(J.From, FColor(214, 236, 246), 7, 130, ESpark::Drop); }
		const float Rise = Up - Pull * J.Age;
		Put(Fish, J.From + Ahead * J.Age * 190 + FVector(0, 0, J.Age * Up - Pull * J.Age * J.Age / 2 - 20), FRotator(-FMath::RadiansToDegrees(FMath::Atan2(Rise, 190)), UNefesTown::Yaw(J.Dir) + 180, 0), { 0, J.Age * 22, 1, 0, 0 });
		if (J.Age >= Air) Sparks->Burst(J.From + Ahead * Air * 190, FColor(214, 236, 246), 9, 150, ESpark::Drop);
	}
	Jumps.RemoveAll([&](const FJump& J) { return J.Age >= Air; });
}
/** The great glider and its young one, and the birds. */
void FNefesWild::Sky(UNefesTown& T, float Dt)
{
	auto Fly = [&](float Time, FVector2f& P) { const float K = .5f - .5f * FMath::Cos(Time * .011f); P = FMath::Lerp(FVector2f(104, 22), FVector2f(66, 58), K * K) + FVector2f(FMath::Cos(Time * .083f) * 19, FMath::Sin(Time * .083f) * 13); };
	for (int32 I = 0; I < 2 && Kinds_[Glider].M; ++I)
	{
		const float Time = Clock - I * 3.4f, Young = I ? .42f : 1;
		FVector2f A, B, C; Fly(Time, A); Fly(Time + .5f, B); Fly(Time + 1, C);
		const float Dir = DirOf(B - A), Bend = FMath::FindDeltaAngleDegrees(Dir, DirOf(C - B));
		const float Beat = FMath::SmoothStep(-.2f, .6f, FMath::Sin(Time * .31f));                 // beats for a while, then glides
		const float High = 24 + 5 * FMath::Sin(Time * .11f) + I * 3 + FMath::Max(Ground(T, A), 3.f) * .35f;
		Put(Glider, UNefesTown::Place(A.X, A.Y, High), FRotator(-3 * FMath::Cos(Time * .11f), UNefesTown::Yaw(Dir) + 180, FMath::Clamp(Bend * 9, -24.f, 24.f)), { 0, Time * (I ? 2.1f : 1.5f), 1, 1 - Beat, 0 }, Young);
	}
	const bool bDay = T.Town.hour() > 5.5f && T.Town.hour() < 19.5f;
	const FVector Eye = Owner->GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation();
	static const FVector2f Around[] = { FVector2f(30, 92), FVector2f(60, 40), FVector2f(100, 60) };
	for (int32 F = 0; bDay && F < 3; ++F)
		for (int32 I = 0; I < 7; ++I)
		{
			auto At = [&](float Time) { return Around[F] + FVector2f(FMath::Cos(Time * .19f + F) * (15 + F * 3), FMath::Sin(Time * .27f + F * 2) * 12); };
			const float Time = Clock - .55f * ((I + 1) / 2);
			const FVector2f A = At(Time), Go = (At(Time + .1f) - A).GetSafeNormal(), Side(-Go.Y, Go.X);
			const FVector2f P = A + Side * (((I + 1) / 2) * (I & 1 ? .85f : -.85f) + .25f * FMath::Sin(Clock * .7f + I));
			const FVector Where = UNefesTown::Place(P.X, P.Y, 17 + F * 5 + 2 * FMath::Sin(Clock * .3f + F) + .5f * FMath::Sin(Clock * .9f + I));
			const float Size = FMath::SmoothStep(700.f, 1500.f, float(FVector::Distance(Where, Eye)));      // none passes right before the eye, where it would be a splinter
			if (Size > .01f) Put(Bird, Where, FRotator(0, UNefesTown::Yaw(DirOf(Go)), 0), { 1, 1, 1, 0, 4 }, Size);
		}
}
TArray<FVector2f> FNefesWild::FromOutside(const UNefesTown& T, FVector2f To, bool bSea) const
{
	auto Open = [&](int32 X, int32 Y) { return bSea ? IsDeep(T, X, Y) : T.Town.walk.cost[Land::at(X, Y)] < 6; };
	// It starts on the nearest tile that is open, a ship so far off that its bow (4.5 m) stays before the quay, in narrow water with room for its sides, and searches outwards to the edge.
	int32 Wide = bSea ? 2 : 0;
	auto Room = [&](int32 X, int32 Y) { for (int32 J = -Wide; J <= Wide; ++J) for (int32 I = -Wide; I <= Wide; ++I) if (!Land::inside(X + I, Y + J) || !Open(X + I, Y + J)) return false; return Open(X, Y) && !(bSea && Beasts.ContainsByPredicate([&](const FBeast& B) { return B.Kind == Rowboat && FVector2f::DistSquared(B.Home, FVector2f(X, Y)) < 9; })); };
	FIntPoint Start(-1, -1); float Best = 400;
	for (; Start.X < 0 && Wide >= (bSea ? 1 : 0); --Wide) for (int32 Y = 0; Y < nefes::MapSize; ++Y) for (int32 X = 0; X < nefes::MapSize; ++X) { const float D = FVector2f::DistSquared(FVector2f(X + .5f, Y + .5f), To); if (D < Best && Room(X, Y)) Best = D, Start = FIntPoint(X, Y); }
	if (Start.X < 0) return {};
	TArray<int32> From; From.Init(-1, nefes::MapSize * nefes::MapSize);
	TArray<FIntPoint> Queue = { Start }; From[Land::at(Start.X, Start.Y)] = int32(Land::at(Start.X, Start.Y));
	for (int32 I = 0; I < Queue.Num(); ++I)
	{
		const FIntPoint P = Queue[I];
		if (P.X == 0 || P.Y == 0 || P.X == nefes::MapSize - 1 || P.Y == nefes::MapSize - 1)
		{
			TArray<FVector2f> Out;
			const FVector2f Beyond(P.X == 0 ? -1 : P.X == nefes::MapSize - 1 ? 1 : 0, P.Y == 0 ? -1 : P.Y == nefes::MapSize - 1 ? 1 : 0);
			if (bSea) Out.Add(FVector2f(P) + Beyond * 40);
			for (int32 K = int32(Land::at(P.X, P.Y)); ; K = From[K]) { Out.Add(FVector2f(K % nefes::MapSize + .5f, K / nefes::MapSize + .5f)); if (From[K] == K) break; }
			// Corners of tiles are no way to sail: each point goes to the middle of its neighbours, some times over.
			for (int32 Round = 0; Round < 12; ++Round) for (int32 K = 1; K + 1 < Out.Num(); ++K) Out[K] = Out[K] * .4f + (Out[K - 1] + Out[K + 1]) * .3f;
			return Out;
		}
		for (int32 K = 0; K < 8; ++K)
		{
			static const FIntPoint Side[] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { -1, -1 }, { 1, -1 } };
			const FIntPoint N = P + Side[K];
			if (Land::inside(N.X, N.Y) && From[Land::at(N.X, N.Y)] < 0 && Open(N.X, N.Y) && (K < 4 || (Open(P.X, N.Y) && Open(N.X, P.Y)))) From[Land::at(N.X, N.Y)] = int32(Land::at(P.X, P.Y)), Queue.Add(N);
		}
	}
	return {};
}
/** Whoever visits comes from outside, stays, and leaves the same way. */
void FNefesWild::Visit(UNefesTown& T, float Dt)
{
	const nefes::Visitor& V = T.Town.visitor;
	auto Of = [&](const char* Id) { for (const nefes::Building& B : T.Town.buildings) if (T.Town.def(B).id == Id && B.built >= 1) return &B; return (const nefes::Building*)nullptr; };
	auto Middle = [&](const nefes::Building& B) { const nefes::BuildingDef& D = T.Town.def(B); return FVector2f(B.x + nefes::Town::width(D, B.turn) / 2.f, B.y + nefes::Town::depth(D, B.turn) / 2.f); };
	if (V.here && Visitor != V.key)
	{
		static const TArray<std::string> BySea = { "mirel", "kedi", "olto", "ufak" }, ByAir = { "karsu", "leprik", "nimra", "tilbe", "eflin" };
		const nefes::Building* Quay = Of("iskele"); const nefes::Building* Inn = Of("konuk"); if (!Inn) Inn = Of("pazar"); if (!Inn) Inn = Of("ocak");
		Visitor = V.key; Along = 0; Way.Reset();
		const FVector2f Door = Inn ? Middle(*Inn) + FVector2f(0, nefes::Town::depth(T.Town.def(*Inn), Inn->turn) / 2.f + 2) : FVector2f(64, 68);
		if (Quay && BySea.Contains(V.key)) { Coming = Ship; Way = FromOutside(T, Middle(*Quay), true); }
		else if (ByAir.Contains(V.key)) { Coming = Flyer; for (int32 I = 0; I <= 40; ++I) { const float K = I / 40.f; Way.Add(FMath::Lerp(FVector2f(150, -10), Near(T, Cat, Door, 2), K) + FVector2f(FMath::Sin(K * 3.14f) * 16, FMath::Sin(K * 6.28f) * 9)); } }
		if (Way.IsEmpty()) { Coming = Cart; Way = FromOutside(T, Door, false); }
		if (Way.Num() > 1) RideDir = DirOf(Way[1] - Way[0]);
	}
	if (Way.Num() < 2) return;
	const float End = Way.Num() - 1, Left = V.here ? End - Along : Along;
	const float Pace = Info[Coming].Pace * FMath::Clamp((V.here ? Left : FMath::Min(End - Along + .6f, 6.f)) / 6, .06f, 1.f) * Dt;
	const float Before = Along;
	Along = FMath::Clamp(Along + (V.here ? Pace : -Pace), 0.f, End);
	if (!V.here && Along <= 0) { Way.Reset(); Visitor.clear(); return; }
	const int32 I = FMath::Min(int32(Along), Way.Num() - 2);
	const FVector2f P = FMath::Lerp(Way[I], Way[I + 1], Along - I), Go = (Way[I + 1] - Way[I]) * (V.here ? 1 : -1);
	const bool bMoves = Along != Before;
	if (bMoves) { const float Off = FMath::FindDeltaAngleDegrees(RideDir, DirOf(Go)); RideDir += FMath::Clamp(Off, -Dt * 80, Dt * 80); }
	const float Yaw = UNefesTown::Yaw(RideDir) + 180, Lit = FNefesHouses::Dark(T.Town.hour());
	const FVector Size = Kinds_[Coming].Size;
	FNefesGuest G; G.Folk = nefes::Folk(GetTypeHash(UNefesTown::Say(V.key)) % 4); G.Look = GetTypeHash(UNefesTown::Say(V.key)) / 7 % 2; G.Dir = RideDir;
	if (Coming == Ship)
	{
		const FVector At = UNefesTown::Place(P.X, P.Y, -.35f + .07f * FMath::Sin(Clock * 1.1f));
		Put(Ship, At, FRotator(1.5f * FMath::Sin(Clock * .9f), Yaw, 2.5f * FMath::Sin(Clock * .7f)), { Lit, .5f, 0, 0, 0 });
		if (bMoves && FMath::Fmod(Clock, .22f) < Dt) Sparks->Burst(At - FRotator(0, Yaw, 0).Vector() * Size.X * .42f + FVector(0, 0, 25), FColor(226, 240, 246), 3, 120, ESpark::Drop);
	}
	else if (Coming == Flyer)
	{
		const float Air = FMath::SmoothStep(0.f, 14.f, End - Along) * 16 + FMath::Max(Ground(T, P), 0.f);
		const FVector At = UNefesTown::Place(P.X, P.Y, Air + (End - Along > .1f ? .25f * FMath::Sin(Clock * 1.4f) : 0));
		Put(Flyer, At, FRotator(0, Yaw, End - Along > 1 ? 5 * FMath::Sin(Clock * .8f) : 0), { Lit, .5f, 0, 0, 0 });
		if (End - Along > .3f) { G.Feet = At + FVector(0, 0, 46); G.Move = TEXT("sit"); Guests.Add(G); }
	}
	else
	{
		CartPhase = FMath::Fmod(CartPhase + FMath::Abs(Along - Before) * 200 / (Kinds_[Ox].Size.Z * .78f) * 2 * UE_PI, 2000 * UE_PI);
		const FVector At = UNefesTown::Place(P.X, P.Y, Ground(T, P)), Ahead = -FRotator(0, Yaw, 0).Vector();
		Put(Cart, At, FRotator(0, Yaw, 0), { 0, .5f, 0, 0, 0 });
		const FVector2f Front = UNefesTown::Tiles(At + Ahead * (Size.X + Kinds_[Ox].Size.X) * .42f);
		Put(Ox, UNefesTown::Place(Front.X, Front.Y, Ground(T, Front)), FRotator(0, Yaw, 0), { 0, CartPhase, bMoves ? 1.f : 0.f, bMoves ? 0.f : 1.f, 0 }, .85f);
	}
	// On land the visitor stands beside what brought him, and on the deck while it sails.
	if (Coming != Flyer || End - Along <= .3f)
	{
		const FVector Beside = UNefesTown::Place(P.X, P.Y, 0) + (Coming == Ship ? FRotator(0, Yaw, 0).Vector() * -170 : FRotator(0, Yaw + 90, 0).Vector() * (Size.Y * .5f + 70));
		const FVector2f Q = UNefesTown::Tiles(Beside);
		G.Feet = FVector(Beside.X, Beside.Y, Coming == Ship ? 75 - 35 : Ground(T, Q) * 100);
		G.Move = bMoves ? TEXT("stand") : FMath::Fmod(Clock, 9.f) < 3 ? TEXT("wave") : TEXT("talk");
		if (Coming == Cart && bMoves) G.Move = TEXT("walk"), G.Gone = Along * 2;
		Guests.Add(G);
	}
}
/** Once there are streets, an ox draws a cart over them, from corner to corner as it likes. */
void FNefesWild::CartRide(UNefesTown& T, float Dt)
{
	auto Street = [&](FIntPoint P) { return Land::inside(P.X, P.Y) && T.Town.path[Land::at(P.X, P.Y)] && T.Town.taken[Land::at(P.X, P.Y)] < 0 && T.Town.land.steep(P.X, P.Y) < 1.2f; };
	static const FIntPoint Side[] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
	if (!Street(CartAt) || !Street(CartNext))
	{
		if (Seen != T.Town.version || !Kinds_[Cart].M) return;
		TArray<FIntPoint> All;
		for (int32 Y = 0; Y < nefes::MapSize; ++Y) for (int32 X = 0; X < nefes::MapSize; ++X) if (Street(FIntPoint(X, Y))) All.Add(FIntPoint(X, Y));
		if (All.Num() < 40) return;
		CartAt = CartNext = All[Dice.below(All.Num())]; CartPart = 1;
	}
	const float Hour = T.Town.hour();
	const bool bGoes = Hour > 6.5f && Hour < 19;
	if (bGoes) CartPart += Dt * .34f;
	if (CartPart >= 1)
	{
		// Straight on when it can, back only at a dead end.
		const FIntPoint Went = CartNext - CartAt; TArray<FIntPoint> Ways;
		for (const FIntPoint& S : Side) if (Street(CartNext + S) && S != FIntPoint(-Went.X, -Went.Y)) { Ways.Add(S); if (S == Went) Ways.Append({ S, S, S }); }
		const FIntPoint S = Ways.Num() ? Ways[Dice.below(Ways.Num())] : FIntPoint(-Went.X, -Went.Y);
		CartAt = CartNext; CartPart = FMath::Frac(CartPart);
		if (Street(CartAt + S)) CartNext = CartAt + S;
	}
	const FVector2f A(CartAt.X + .5f, CartAt.Y + .5f), B(CartNext.X + .5f, CartNext.Y + .5f), P = FMath::Lerp(A, B, CartPart);
	if (A != B) { const float Off = FMath::FindDeltaAngleDegrees(CartDir, DirOf(B - A)); CartDir += Off * (1 - FMath::Exp(-Dt * 1.6f)); }
	if (bGoes) CartPhase = FMath::Fmod(CartPhase + Dt * .34f * 200 / (Kinds_[Ox].Size.Z * .85f * .78f) * 2 * UE_PI, 2000 * UE_PI);
	const FVector Ahead = FRotator(0, UNefesTown::Yaw(CartDir), 0).Vector(), Middle = UNefesTown::Place(P.X, P.Y, 0);
	const float Apart = (Kinds_[Cart].Size.X + Kinds_[Ox].Size.X) * .21f;
	auto On = [&](const FVector& Q) { const FVector2f E = UNefesTown::Tiles(Q); return FVector(Q.X, Q.Y, Ground(T, E) * 100 + 4); };
	const FVector Ox_ = On(Middle + Ahead * Apart), Box = On(Middle - Ahead * Apart);
	const float Slope = FMath::RadiansToDegrees(FMath::Atan2(Ox_.Z - Box.Z, Apart * 2));
	Put(Cart, Box, FRotator(-Slope, UNefesTown::Yaw(CartDir) + 180, 0), { 0, .5f, 0, 0, 0 });
	Put(Ox, Ox_, FRotator(-Slope, UNefesTown::Yaw(CartDir) + 180, 0), { 0, CartPhase, bGoes ? 1.f : 0.f, bGoes ? 0.f : 1.f, 0 }, .85f);
	if (bGoes) { FNefesGuest G; G.Folk = nefes::Folk::Kaya; G.Feet = On(Ox_ + FRotator(0, UNefesTown::Yaw(CartDir) + 90, 0).Vector() * 95); G.Dir = CartDir; G.Move = TEXT("walk"); G.Gone = CartPhase / (2 * UE_PI) * Kinds_[Ox].Size.Z * .85f * .0078f; Guests.Add(G); }
}
/** Whoever clicks on an animal strokes it. */
void FNefesWild::Pet(UNefesTown& T)
{
	if (Taps == T.Taps) return;
	Taps = T.Taps;
	double Best = 1e9; FVector Where;
	for (int32 K = 0; K < Bird; ++K)
	{
		if (Info[K].Gait < 0 || K == Fish) continue;
		for (const FTransform& A : Kinds_[K].At)
		{
			const FVector Middle = A.GetLocation() + FVector(0, 0, Kinds_[K].Size.Z / 2) - T.TapFrom; const double Far = Middle | T.TapWay;
			if (Far > 0 && Far < Best && (Middle - T.TapWay * Far).Size() < FMath::Max(Kinds_[K].Size.GetMax() * .45, Far * .02)) Best = Far, Where = T.TapFrom + Middle + FVector(0, 0, Kinds_[K].Size.Z / 2);
		}
	}
	if (Best < 1e9) { Sparks->Burst(Where, FColor(255, 110, 124), 4, 110, ESpark::Heart); ANefesSound::Play(Owner, TEXT("sec")); }
}
void FNefesWild::Tick(UNefesTown& T, float Dt)
{
	Dt = T.bPaused ? 0 : FMath::Min(Dt * T.Speed, .2f);
	Clock += Dt;
	Guests.Reset();
	for (FKind& F : Kinds_) F.At.Reset(), F.Numbers.Reset();
	if (Seen != T.Town.version) { Seen = T.Town.version; Rebuild(T); }
	for (FBeast& B : Beasts) Step(T, B, Dt);
	Sky(T, Dt); Water(T, Dt); Visit(T, Dt); CartRide(T, Dt);
	Pet(T);
	for (FKind& F : Kinds_) if (F.M) NefesMesh::Set(F.M, F.At, F.Numbers);
}
