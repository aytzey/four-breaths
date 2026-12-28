#include "Life/NefesForms.h"
#include "Algo/Reverse.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/NefesTown.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Life/NefesGlow.h"
#include "Life/NefesHouses.h"
#include "Life/NefesMesh.h"
#include "Life/NefesSparks.h"

static float Soft(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
static float Luck(int32 I, float Of = 0) { return FMath::Frac(I * .618034f + Of * .3819f); }
static const FVector Up(0, 0, 1);
/** At most so many big ones at a time; whoever is farther away only moves. */
static constexpr int32 Most = 12;

void FNefesForms::Begin(AActor* Owner, FNefesSparks* InSparks, FNefesGlow* InGlow)
{
	using V = FVector3f; using P = FVector2f; const FColor W = FColor::White; Sparks = InSparks; Glow = InGlow;
	auto Of = [&](EMany K, FNefesShape& S, const TCHAR* Paint, float Around, int32 Numbers, bool bShadow) { Many[K].M = NefesMesh::Many(Owner, S.Done(Paint, Around), Numbers); Many[K].M->SetCastShadow(bShadow); };
	for (EMany K : { Ribbon, Arc })
	{	// Ten long, two across; the shader lays it along its piece of the curve and turns it to the eye.
		FNefesShape S; for (int32 I = 0; I < 10; ++I) for (int32 J = 0; J < 2; ++J) { const float X = I * 10.f, Y = J * 50 - 50.f; S.Face({ V(X, Y, 0), V(X + 10, Y, 0), V(X + 10, Y + 50, 0), V(X, Y + 50, 0) }, W); }
		Of(K, S, K == Ribbon ? TEXT("Ribbon") : TEXT("Arc"), 200, 18, false);
	}
	{	// A squared stone as they lie in a wall of the Stonefolk: x thick, y long, z high; no corner like another. Its lowest point is at 0.
		FNefesShape S; const P L[] = { P(-49, 3), P(-44, 0), P(45, 0), P(50, 5), P(48, 41), P(42, 46), P(-41, 47), P(-50, 40) }; constexpr int32 N = 8; TArray<V> A, B;
		for (const P& Q : L) A.Add(V(20 + Q.X * .03f, Q.X * .95f, Q.Y * .96f + 1)), B.Add(V(-20 + Q.X * .02f, Q.X * .95f, Q.Y * .96f + 1));
		S.Face(A, W); for (int32 I = 0; I < N; ++I) { const int32 J = (I + 1) % N; S.Face({ B[I], B[J], A[J], A[I] }, FColor(255, 255, 255, 0)); } Algo::Reverse(B); S.Face(B, W);
		Of(Slab, S, TEXT("Slab"), 0, 5, true);
	}
	if (UStaticMesh* Mesh = NefesMesh::Find(TEXT("doga_kaya1"))) Many[Boulder].M = NefesMesh::Many(Owner, Mesh, 2);
	{
		FNefesShape S; const V A(-16, 0, 2), B(-4, 0, -2), C(8, 0, -2), D(17, 0, 3);
		for (float K : { -1.f, 1.f }) S.Face({ A, B, V(-5, 6.5f * K, 1) }, W), S.Face({ B, C, V(6, 5.5f * K, 1), V(-5, 6.5f * K, 1) }, W), S.Face({ C, D, V(6, 5.5f * K, 1) }, W);
		Of(Leaf, S, TEXT("Thing"), 0, 5, false);
	}
}
void FNefesForms::Stroke(EMany Kind, TConstArrayView<FVector> P, float Wide, float State, float Luck_, bool bRing)
{
	const int32 N = P.Num(); if (N < 2 || Wide < 1) return;
	TArray<float> S; S.Add(0); for (int32 I = 1; I < N; ++I) S.Add(S.Last() + float(FVector::Dist(P[I], P[I - 1])));
	const float Long = S.Last(); if (Long < 8) return;
	auto At = [&](int32 I) { return bRing ? P[(I + N - 1) % (N - 1)] : P[FMath::Clamp(I, 0, N - 1)]; };
	for (int32 I = 0; I + 1 < N; ++I)
	{
		if (S[I + 1] - S[I] < .5f) continue;
		const float Third = (S[I + 1] - S[I]) / 3; const FVector3f C(P[I + 1] - P[I]), A((At(I + 1) - At(I - 1)).GetSafeNormal() * Third), B = C - FVector3f((At(I + 2) - At(I)).GetSafeNormal() * Third);
		// A ring has neither head nor tail: both lie far away.
		Put(Kind, FTransform(P[I]), { A.X, A.Y, A.Z, B.X, B.Y, B.Z, C.X, C.Y, C.Z, S[I], S[I + 1], bRing ? -1e4f : 0.f, bRing ? Long + 1e4f : Long, State, bRing ? 1.f : 0.f, Wide, Luck_, Long });
	}
}
void FNefesForms::Puff(const FVector& At, float Wide, int32 Count, FColor Dye)
{
	for (int32 I = 0; I < Count; ++I) { FSpark D; const float A = FMath::FRand() * 2 * UE_PI; const FVector G(FMath::Cos(A), FMath::Sin(A), 0); D.Kind = ESpark::Smoke; D.At = At + G * Wide * .4f + Up * 6; D.Go = FVector3f(G * Wide * 1.1f) + FVector3f(0, 0, 18); D.Life = FMath::FRandRange(.8f, 1.3f); D.From = 14; D.To = Wide * .8f; D.Dye = Dye; Sparks->Throw(D); }
}

// ---------------------------------------------------------------- water: a rope that is drawn through the air and never stands
void FNefesForms::Water(const FNefesFolk& Folk, const FCaller& C, float Near)
{
	const FNefesFolk::FForm F = Folk.FormOf(C, C.Since); const bool bBig = F.Is("water_big"), bEnd = F.Is("water_end"); const float Tall = C.High, Foot = C.At.GetLocation().Z;
	const FVector Heart = C.At.GetLocation() + Up * Tall * .72f, Pool = C.At.TransformPosition(FVector(-Tall * .8f, Tall * .1f, 0)) + Up * 4;
	// It lies on the ground first, and there it lies down again.
	const float Sinks = bEnd ? Soft(.45f, .92f, F.Part) : 0, Swells = bBig ? Soft(.3f, .6f, F.Part) * (1 - Soft(.86f, 1, F.Part)) : 0, Frozen = bBig ? Soft(.76f, .8f, F.Part) * (1 - Soft(.86f, .92f, F.Part)) : 0;
	const float Lasts = FMath::Lerp(2.0f, 2.6f, Swells);
	for (int32 Hand = 0; Hand < 2; ++Hand)
	{
		if (Hand && Near > .98f && !bBig) break;      // from far away one ribbon says it all
		constexpr int32 N = 15; FVector P[N]; int32 Have = 0;
		for (int32 I = 0; I < N; ++I)
		{
			const float Ago = Lasts * (1 - I / (N - 1.f)) * (Hand ? .7f : 1), Old = Ago / Lasts, When = C.Since - Ago;
			FVector Q = Folk.HandOf(C, FMath::Max(When, 0.f), Hand == 0);
			// Farther out and later than the hand, as a rope swings.
			const float Out = 1.12f + Old * (.55f + 1.0f * Swells); Q = Heart + (Q - Heart) * FVector(Out, Out, FMath::Lerp(1.f, 1.15f + .5f * Swells, Old)); Q.Z += Tall * .05f * FMath::Sin(When * 3.1f + Hand * 2) * Old;
			if (When < .9f) Q = FMath::Lerp(Pool + (Q - Pool) * FVector(.15f, .15f, 0), Q, Soft(0, .9f, FMath::Max(When, 0.f)));
			Q = FMath::Lerp(Q, Pool + (Q - Pool) * FVector(.4f, .4f, 0), Sinks); Q.Z = FMath::Max(Q.Z, Foot + 5);
			if (!Have || FVector::Dist(P[Have - 1], Q) > 7) P[Have++] = Q;
		}
		Stroke(Ribbon, MakeArrayView(P, Have), Tall * (Hand ? .042f : .062f) * (1 + .7f * Swells) * C.Strength * (1 - .7f * Soft(.8f, 1, Sinks)), Frozen, Luck(C.Person, Hand));
		// Drops tear off where it is swung fastest.
		if (const float Fast = Have > 2 ? FVector::Dist(P[Have - 1], P[Have - 2]) : 0; Fast > 22 && Frozen <= 0 && FMath::FRand() < .16f * Near)
		{
			FSpark D; D.Kind = ESpark::Drop; D.At = P[Have / 2] + FMath::VRand() * 8; D.Go = FVector3f((P[Have / 2 + 1] - P[Have / 2]) * 5); D.Fall = 420; D.Life = .7f; D.From = 7; D.To = 4; D.Dye = FColor(196, 224, 228); Sparks->Throw(D);
		}
	}
}
// ---------------------------------------------------------------- fire: comes with the breath and is gone in less than a second
void FNefesForms::Fire(const FNefesFolk& Folk, const FCaller& C, float Near, float Dt, float Dark)
{
	const FNefesFolk::FForm F = Folk.FormOf(C, C.Since); const float Now = F.Part * F.Seconds, Tall = C.High; float Light = 0; FVector Where = C.At.GetLocation() + Up * Tall * .8f;
	const FVector Ahead = C.At.TransformVectorNoScale(FVector(-1, 0, 0)), Side = C.At.TransformVectorNoScale(FVector(0, 1, 0));
	auto Embers = [&](const FVector& At, const FVector& Go, float Rate) { if (FMath::FRand() < Rate * Dt * Near) { FSpark S; S.At = At + FMath::VRand() * 14; S.Go = FVector3f(Go * FMath::FRandRange(.3f, 1.f) + FMath::VRand() * 24) + FVector3f(0, 0, 40); S.Fall = 30; S.Life = FMath::FRandRange(.7f, 1.6f); S.From = 8; S.To = 2; S.Dye = FMath::RandBool() ? FColor(255, 150, 60) : FColor(255, 104, 40); Sparks->Throw(S); } };
	// A breath of fire out of the open palm: Begun: seconds in the form when the arm is straight.
	auto Flare = [&](float Begun, bool bLeft, float Far, float Lift)
	{
		const float T = Now - Begun; if (T < 0 || T > .62f) return;
		const FVector Palm = Folk.HandOf(C, C.Since - T, bLeft); const float Head = Far * (1 - FMath::Square(1 - FMath::Min(T / .26f, 1.f))), Tail = Far * FMath::Square(FMath::Clamp((T - .1f) / .5f, 0.f, 1.f)) * .92f; if (Head - Tail < 10) return;
		FVector P[7]; for (int32 I = 0; I < 7; ++I) { const float S = FMath::Lerp(Tail, Head, I / 6.f), U = S / Far; P[I] = Palm + Ahead * (S * (1 - .25f * Lift * U)) + Up * (Far * Lift * U * U + 46 * T * T * (1 - U)) + Side * 12 * FMath::Sin(U * 5 + T * 9) * U; }
		Stroke(Arc, P, Tall * .10f * C.Strength * (1 + .7f * T), Soft(.24f, .62f, T), Luck(C.Person, Begun)); Light = FMath::Max(Light, 1 - Soft(.3f, .62f, T)); Where = P[4]; Embers(P[5], Ahead * 120, 26);
	};
	if (F.Is("fire_begin")) Flare(.57f * F.Seconds, true, Tall * 1.0f, .16f), Flare(.57f * F.Seconds, false, Tall * 1.0f, .16f);
	if (F.Is("fire_a")) Flare(.27f * F.Seconds, false, Tall * 1.7f, .20f), Flare(.66f * F.Seconds, true, Tall * 1.8f, .30f);
	if (F.Is("fire_many")) Flare(.40f * F.Seconds, false, Tall * 2.4f, .62f);
	if (F.Is("fire_b") && F.Part > .26f && F.Part < .96f)
	{	// The long arc hangs on the hand that sweeps round, and curls behind it.
		constexpr int32 N = 12; FVector P[N]; int32 Have = 0; const float Lasts = .85f * Soft(.26f, .45f, F.Part); const FVector Heart = C.At.GetLocation() + Up * Tall * .74f;
		for (int32 I = 0; I < N; ++I) { const float Ago = Lasts * (1 - I / (N - 1.f)); FVector Q = Folk.HandOf(C, C.Since - Ago, false); Q = Heart + (Q - Heart) * (1.25f + 1.15f * Ago) + Up * 60 * Ago * Ago; if (!Have || FVector::Dist(P[Have - 1], Q) > 6) P[Have++] = Q; }
		Stroke(Arc, MakeArrayView(P, Have), Tall * .115f * C.Strength, Soft(.78f, .96f, F.Part), Luck(C.Person, 5)); if (Have > 2) Light = 1 - Soft(.8f, .96f, F.Part), Where = P[Have - 1], Embers(P[Have / 2], P[Have - 1] - P[Have - 2], 30);
	}
	if (F.Is("fire_big"))
	{	// Gathered low between the hands like glass on the pipe, then a ring that opens above and closes again: so high and so narrow that its near side passes over the head for an eye that looks down at up to 38 degrees.
		const FVector Mid = (Folk.HandOf(C, C.Since, true) + Folk.HandOf(C, C.Since, false)) / 2;
		if (F.Part > .2f && F.Part < .6f)
		{
			const float Fat = Soft(.2f, .42f, F.Part) * (1 - Soft(.56f, .6f, F.Part)); FVector P[4]; for (int32 I = 0; I < 4; ++I) P[I] = Mid + Up * ((I - 1) * Tall * .085f * Fat) + Side * 5 * FMath::Sin(C.Since * 9 + I) * (I / 3.f);
			Stroke(Arc, P, Tall * .17f * Fat, 0, Luck(C.Person, 2)); Light = Fat * .7f; Where = Mid;
		}
		if (F.Part > .55f && F.Part < .92f)
		{
			const float Opens = Soft(.55f, .72f, F.Part), Closes = Soft(.79f, .92f, F.Part), R = Tall * (.12f + .58f * Opens * (1 - .8f * Closes)), Z = Tall * (1.18f + .64f * Opens - .35f * Closes); constexpr int32 N = 15; FVector P[N];
			for (int32 I = 0; I < N; ++I) { const float A = (I % (N - 1)) * 2 * UE_PI / (N - 1) + C.Since * 2.4f; P[I] = C.At.GetLocation() + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, Z + 9 * FMath::Sin(A * 3 + C.Since * 6)); }
			Stroke(Arc, P, Tall * .095f * C.Strength, .85f * Closes, Luck(C.Person, 3), true); Light = 1.3f * (1 - Closes); Where = C.At.GetLocation() + Up * Z; Embers(P[FMath::RandHelper(N)], FVector::ZeroVector, 40);
		}
	}
	if (F.Is("fire_end") && F.Part > .3f && F.Part < .8f) Embers((Folk.HandOf(C, C.Since, true) + Folk.HandOf(C, C.Since, false)) / 2, FVector::ZeroVector, 14);
	if (Glow->bOpen && Light > 0) Glow->Add(Where, 5 + 2 * Light, FLinearColor(1, .44f, .12f) * Light * C.Strength * (.25f + 1.1f * Dark));
}
// ---------------------------------------------------------------- stone: heavy, late, and then still
void FNefesForms::Stone(const FNefesFolk& Folk, const FCaller& C, float Near, float Dt)
{
	const FNefesFolk::FForm F = Folk.FormOf(C, C.Since); const float Tall = C.High, Now = F.Part * F.Seconds; const FColor Dust(198, 178, 148);
	const float Yaw = C.At.Rotator().Yaw; auto On = [&](float Ahead_, float Left) { return C.At.TransformPosition(FVector(-Ahead_, Left, 0) / C.At.GetScale3D().X); };
	auto Once = [&](float When) { return Now >= When && Now - Dt < When; };
	// What a stamp does: small stones hop, farther out later.
	auto Ripple = [&](float Begun, float Far)
	{
		const float T = Now - Begun; if (Once(Begun)) Puff(On(0, -.2f * Tall), 70, FMath::RoundToInt(5 * Near), Dust); if (T < 0 || T > 1.2f) return;
		for (int32 I = 0; I < 22; ++I)
		{
			const float A = I * 2.39996f, R = Tall * (.45f + Far * FMath::Sqrt((I + .5f) / 22)), Late = T - R / (Tall * 3.2f), Hop = .34f + .1f * Luck(I); if (Late < -.1f) continue; const float U = Late / Hop, H = U > 0 && U < 1 ? 4 * U * (1 - U) : 0;
			Put(Slab, FTransform(FRotator(H * 40 * (Luck(I, 1) - .5f), I * 77.f, H * 30), On(FMath::Cos(A) * R, FMath::Sin(A) * R) + Up * (H * Tall * (.24f - .05f * Far) - 6 - 10 * Soft(.7f, 1.2f, T)), FVector(.24f, .14f, .20f) * (.6f + .7f * Luck(I, 2)) * C.Strength), { 1.8f, 1.5f, 1.15f, 0, Luck(I) });
		}
	};
	if (F.Is("stone_begin")) Ripple(.45f * F.Seconds, .9f);
	if (F.Is("stone_many")) Ripple(.29f * F.Seconds, 1.5f);
	const float Hands = (Folk.HandOf(C, FMath::Max(C.Since - .14f, 0.f), true).Z + Folk.HandOf(C, FMath::Max(C.Since - .14f, 0.f), false).Z) / 2 - C.At.GetLocation().Z;
	if (F.Is("stone_a"))
	{	// It comes out of the ground after the hands, trembles while it hangs, and settles.
		const float Up_ = Soft(.22f, .3f, F.Part) * (1 - Soft(.93f, 1, F.Part)), Z = FMath::Max(Hands - .32f * Tall, 0.f) * 1.25f, Tremble = Soft(.5f, .56f, F.Part) * (1 - Soft(.7f, .76f, F.Part));
		Put(Slab, FTransform(FRotator(4 * FMath::Sin(Now * 2.1f), Yaw, 3 * FMath::Sin(Now * 1.7f)), On(.85f * Tall, 0) + Up * (Z - 62 * (1 - Up_) + Tremble * FMath::Sin(Now * 47)), FVector(1.25f, 1.15f, 1.25f) * (Tall / 175)), { 1.9f, 1.62f, 1.22f, 0, Luck(C.Person) });
		for (int32 I = 0; I < 5; ++I) { const float B = (I - 2) * .22f + .06f; Put(Slab, FTransform(FRotator(Now * 30 + I * 50, I * 70, 0), On(Tall * (.7f + .3f * Luck(I)), Tall * B) + Up * (FMath::Max(Z * (.45f + .3f * Luck(I, 1)), 0.f) - 14 * (1 - Up_)), FVector(.24f, .14f, .20f) * (.5f + .5f * Luck(I, 3))), { 1.8f, 1.5f, 1.15f, 0, Luck(I) }); }
		if (Once(.25f * F.Seconds) || Once(.93f * F.Seconds)) Puff(On(.85f * Tall, 0), 60, FMath::RoundToInt(4 * Near), Dust);
	}
	if (F.Is("stone_b"))
	{	// Up before the chest, one push, and it lands with a thud and sinks where it lies.
		const float Rises = Soft(.1f, .36f, F.Part), Flies = FMath::Clamp((F.Part - .47f) / .15f, 0.f, 1.f), Sinks = Soft(.8f, .98f, F.Part), Out = 1 - FMath::Square(1 - Flies);
		const FVector At = On(Tall * (.62f + 1.35f * Out), 0) + Up * (-70 * (1 - Rises) + Tall * .52f * Rises * (1 - Flies * Flies) - 75 * Sinks);
		Put(Boulder, FTransform(FRotator(-150 * Out, Yaw + 40, 12 * Rises), At + Up * 26, FVector(.36f * Tall / 175)), { 0, Luck(C.Person, 1) });
		if (Once(.15f * F.Seconds)) Puff(On(.62f * Tall, 0), 50, FMath::RoundToInt(3 * Near), Dust); if (Once(.62f * F.Seconds)) Puff(On(1.97f * Tall, 0), 95, FMath::RoundToInt(7 * Near), Dust);
	}
	if (F.Is("stone_big"))
	{	// A wall course by course, in a bow around the one who calls it; every course waits for its lift.
		const float Lift[] = { .34f, .53f, .69f }, Course = 47 * .72f * Tall / 175; if (F.Part < .24f) Ripple(.17f * F.Seconds, .8f);
		for (int32 K = 0; K < 3; ++K)
		{
			const float Comes = Soft(Lift[K], Lift[K] + .075f, F.Part), Goes = Soft(.93f - K * .012f, 1, F.Part), Bump = 4 * FMath::Exp(-22 * FMath::Max(F.Part - Lift[K] - .075f, 0.f)) * FMath::Sin(Now * 40) * (F.Part > Lift[K] + .075f);
			if (Comes <= 0) continue; const int32 Stones = K & 1 ? 4 : 5;
			for (int32 I = 0; I < Stones; ++I)
			{	// The upper ones come from below too: they push through behind the wall and set down on it.
				const float A = (I - (Stones - 1) * .5f) * .3f, R = Tall * 1.15f; const float Over = FMath::Sin(Comes * UE_PI) * 16 * (K > 0);
				Put(Slab, FTransform(FRotator(2 * (Luck(I, K) - .5f), Yaw - FMath::RadiansToDegrees(A), 0), On(FMath::Cos(A) * R - Tall * .22f - Over * .6f, FMath::Sin(A) * R) + Up * (Course * K * Comes - (1 - Comes) * 60 + Over + Bump * .5f - Goes * Course * (K + 1.4f)), FVector(.9f, .62f + .06f * Luck(I, K), .72f) * (Tall / 175)), { 1.9f - .3f * Luck(I, K), 1.62f - .25f * Luck(I, K), 1.22f, 0, Luck(I * 3 + K, C.Person) });
			}
			if (Once((Lift[K] + .075f) * F.Seconds)) Puff(On(Tall * .95f, 0), 110, FMath::RoundToInt(5 * Near), Dust);
		}
		if (Once(.97f * F.Seconds)) Puff(On(Tall * .95f, 0), 130, FMath::RoundToInt(6 * Near), Dust);
	}
}
// ---------------------------------------------------------------- wind: only what it carries is seen
void FNefesForms::Wind(const FNefesFolk& Folk, const FCaller& C, float Near, float Dt, int32 Season)
{
	const FNefesFolk::FForm F = Folk.FormOf(C, C.Since); const float Tall = C.High, P = F.Part; const FVector Foot = C.At.GetLocation();
	static const FColor Dyes[4][3] = { { FColor(240, 176, 190), FColor(248, 230, 226), FColor(150, 170, 88) }, { FColor(134, 158, 74), FColor(212, 196, 118), FColor(238, 230, 200) }, { FColor(206, 110, 44), FColor(224, 164, 58), FColor(150, 84, 48) }, { FColor(240, 246, 250), FColor(226, 236, 244), FColor(176, 146, 104) } };
	// How strong, how wide at the foot and at the top, how high, in heights of the one who calls; Mid: around what it turns.
	float Much = .35f, Low = .5f, Wide = .7f, High = .9f, Turns = 1.1f; FVector Mid = Foot;
	if (F.Is("wind_begin")) Much = .5f * Soft(.35f, .8f, P), High = 1.3f, Low = .35f, Wide = .6f;
	else if (F.Is("wind_a")) Much = .8f, Mid = C.At.TransformPosition(FVector(0, .6f * C.Leg * 100 / C.At.GetScale3D().X, 0)), Low = .2f, Wide = .62f, High = 1.25f, Turns = 1.4f;
	else if (F.Is("wind_b")) { const float Jump = Soft(.26f, .4f, P) * (1 - Soft(.7f, .95f, P)); Much = .45f + .55f * Jump; Low = .5f + .9f * Soft(.3f, .6f, P) * (1 - Soft(.85f, 1, P)); Wide = .8f + .3f * Jump; High = .8f + .8f * Jump; Turns = 1.8f; }
	else if (F.Is("wind_big")) { const float G = Soft(.1f, .7f, P) * (1 - .6f * Soft(.88f, 1, P)); Much = .4f + .6f * G; Low = .32f; Wide = .6f + 1.0f * G; High = .8f + 1.7f * G; Turns = 1.2f + 1.1f * G; }
	else if (F.Is("wind_many")) Much = .8f, Low = .45f, Wide = 1.05f, High = 1.5f, Turns = 1.4f;
	else if (F.Is("wind_end")) Much = .5f * (1 - Soft(.4f, .95f, P)), High = .9f, Turns = .7f;
	Much *= C.Strength;
	for (int32 K = 0; K < 3; ++K)
	{	// Dust shows the way of it in a few dry strokes.
		constexpr int32 N = 12; FVector Q[N]; int32 Have = 0; const float Head = FMath::Frac(Luck(K, 2) + C.Since * .26f) * 1.4f, O = K * 2.0944f + C.Since * 1.1f;
		for (int32 I = 0; I < N; ++I) if (const float U = Head - .4f * (1 - I / (N - 1.f)); U > 0 && U < 1) { const float H = FMath::Pow(U, 1.25f), R = Tall * FMath::Lerp(Low, Wide, H), A = U * Turns * 2 * UE_PI / (.55f + .45f * U) + O; Q[Have++] = Mid + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 8 + H * High * Tall); }
		Stroke(Ribbon, MakeArrayView(Q, Have), Tall * .10f * FMath::Min(Much * 1.5f, 1.f), 2, Luck(C.Person, K));
	}
	const int32 Count = FMath::RoundToInt(34 * Much);
	for (int32 I = 0; I < Count; ++I)
	{
		// Each one climbs along the spiral and begins again below; light ones lag behind.
		const float Speed = .20f + .10f * Luck(I, 1), U = FMath::Frac(Luck(I, 2) + C.Since * Speed), H = FMath::Pow(U, 1.25f), R = Tall * FMath::Lerp(Low, Wide, H) * (.82f + .36f * Luck(I, 3)), A = U * Turns * 2 * UE_PI / (.55f + .45f * U) + Luck(I) * .9f + (I % 3) * 2.0944f + C.Since * 1.1f;
		const float Size = FMath::Min(U * 9, (1 - U) * 6); const FVector At = Mid + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 6 + H * High * Tall);
		const FLinearColor D(Dyes[Season & 3][I % 3]);
		Put(Leaf, FTransform(FRotator(30 * FMath::Sin(C.Since * 5 + I), FMath::RadiansToDegrees(A) + 90, C.Since * 260 + I * 80), At, FVector(FMath::Clamp(Size, 0.f, 1.f) * (.75f + .5f * Luck(I, 4)))), { D.R, D.G, D.B, .05f, 0 });
	}
	// Dust near the ground shows where it takes hold.
	if (FMath::FRand() < 9 * Much * Dt * Near) { FSpark D; const float A = FMath::FRand() * 2 * UE_PI; const FVector G(FMath::Cos(A), FMath::Sin(A), 0); D.Kind = ESpark::Smoke; D.At = Mid + G * Low * Tall + Up * 10; D.Go = FVector3f(FVector(-G.Y, G.X, .25f) * 90 + G * 30); D.Life = 1.1f; D.From = 12; D.To = 46; D.Dye = Season == 3 ? FColor(232, 238, 244) : FColor(206, 192, 164); Sparks->Throw(D); }
	if (F.Is("wind_b") && P * F.Seconds >= .3f * F.Seconds && P * F.Seconds - Dt < .3f * F.Seconds) Puff(Foot, 90, FMath::RoundToInt(6 * Near), FColor(206, 192, 164));
}
void FNefesForms::Tick(const UNefesTown& T, const FNefesFolk& Folk, float Dt)
{
	for (FMany& M : Many) M.At.Reset(), M.Numbers.Reset();
	Dt = T.bPaused ? 0 : Dt * FMath::Min(T.Speed, 2.f);      // as fast as the forms go
	if (Folk.Callers.Num())
	{
		FVector Eye = FVector::ZeroVector; if (const APlayerController* P = T.GetWorld() ? T.GetWorld()->GetFirstPlayerController() : nullptr; P && P->PlayerCameraManager) Eye = P->PlayerCameraManager->GetCameraLocation();
		TArray<const FCaller*> By; for (const FCaller& C : Folk.Callers) By.Add(&C);
		By.Sort([&](const FCaller& A, const FCaller& B) { return FVector::DistSquared(A.At.GetLocation(), Eye) < FVector::DistSquared(B.At.GetLocation(), Eye); });
		const float Dark = FNefesHouses::Dark(T.Town.hour());
		for (int32 I = 0; I < FMath::Min(By.Num(), Most); ++I)
		{
			const FCaller& C = *By[I]; const float Far = FVector::Dist(C.At.GetLocation(), Eye), Near = FMath::Clamp(Far / 1400, .3f, 1.f);      // close to the eye clouds cover much: fewer of them
			switch (C.Breath) { case nefes::Folk::Kor: Fire(Folk, C, Near, Dt, Dark); break; case nefes::Folk::Akar: Water(Folk, C, Near); break; case nefes::Folk::Kaya: Stone(Folk, C, Near, Dt); break; default: Wind(Folk, C, Near, Dt, T.Town.season()); }
		}
	}
	for (FMany& M : Many) if (M.M && (M.At.Num() || M.M->GetInstanceCount())) NefesMesh::Set(M.M, M.At, M.Numbers);
}
