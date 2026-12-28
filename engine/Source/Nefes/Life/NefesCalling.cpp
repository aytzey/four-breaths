#include "Life/NefesCalling.h"
#include "Algo/BinarySearch.h"
#include "Algo/Reverse.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Game/NefesTown.h"
#include "GameFramework/Actor.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Life/NefesGlow.h"
#include "Life/NefesHouses.h"
#include "Life/NefesMesh.h"
#include "Life/NefesSparks.h"
#include "Materials/MaterialParameterCollection.h"
#include "World/NefesGround.h"

using nefes::Land;
static float Soft(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
static float Frac(float X) { return FMath::Frac(X); }
static const FVector Up(0, 0, 1);
static const FColor Spring[] = { FColor(238, 170, 184), FColor(246, 226, 222), FColor(150, 168, 84), FColor(226, 178, 80) }, Straws[] = { FColor(226, 196, 120), FColor(206, 168, 88), FColor(158, 170, 90), FColor(240, 230, 206) }, Seeds[] = { FColor(250, 246, 236), FColor(238, 206, 214), FColor(250, 246, 236), FColor(196, 190, 120) };

// ---------------------------------------------------------------- the way
FVector FNefesCalling::FWay::At(float Far) const
{
	if (P.Num() < 2) return P.Num() ? P[0] : FVector::ZeroVector;
	const int32 I = FMath::Clamp(Algo::UpperBound(S, Far) - 1, 0, P.Num() - 2);
	return FMath::Lerp(P[I], P[I + 1], FMath::Clamp((Far - S[I]) / FMath::Max(S[I + 1] - S[I], .1f), 0.f, 1.f));
}
FVector FNefesCalling::FWay::Go(float Far) const { const FVector G = At(Far + 60) - At(Far - 60); return FVector(G.X, G.Y, 0).GetSafeNormal(1e-4, FVector(1, 0, 0)); }
FVector FNefesCalling::Floor(float X, float Y) const
{
	// On the ground as it is drawn, on the water, on a deck, or on the stones of the hearth and the planks of the Round Floor (Town::feet).
	float H = FMath::Max(Ground ? Ground->Height(X, Y) : 0.f, 0.f);
	if (const int32 I = FMath::FloorToInt(X), J = FMath::FloorToInt(Y); Now && Land::inside(I, J))
	{
		const size_t K = Land::at(I, J);
		if (Now->Town.taken[K] >= 0) { if (const nefes::Building* B = Now->Town.building(Now->Town.taken[K])) H = FMath::Max(H, B->height + (Now->Town.def(*B).id == "ocak" ? .49f : 0)); }
		else if (Now->Town.path[K] == 3) H = FMath::Max(H, .5f);
	}
	return UNefesTown::Place(X, Y, H);
}
FVector FNefesCalling::Floor(const FVector& At) const { const FVector2f T = UNefesTown::Tiles(At); return Floor(T.X, T.Y); }
/** Corners become bends, and a point comes every 70 cm or, on a long way, a little more seldom. */
void FNefesCalling::Lay(FWay& W, const std::vector<nefes::Spot>& Way) const
{
	W.P.Reset(); W.S.Reset();
	TArray<FVector2f> Q; for (const nefes::Spot& A : Way) if (Q.IsEmpty() || FVector2f::Distance(Q.Last(), FVector2f(A.x, A.y)) > .05f) Q.Add(FVector2f(A.x, A.y));
	for (int32 Round_ = 0; Round_ < 3 && Q.Num() > 2; ++Round_)
	{
		TArray<FVector2f> New = { Q[0] };
		for (int32 I = 0; I + 1 < Q.Num(); ++I) New.Add(FMath::Lerp(Q[I], Q[I + 1], .25f)), New.Add(FMath::Lerp(Q[I], Q[I + 1], .75f));
		New.Add(Q.Last()); Q = MoveTemp(New);
	}
	float Long = 0; for (int32 I = 0; I + 1 < Q.Num(); ++I) Long += FVector2f::Distance(Q[I], Q[I + 1]) * UNefesTown::Tile;
	const float Step = FMath::Max(70.f, Long / 70);
	float Left = 0, Far = 0;
	for (int32 I = 0; I < Q.Num(); ++I)
	{
		if (I == 0) { W.P.Add(Floor(Q[0].X, Q[0].Y)); W.S.Add(0); continue; }
		const float D = FVector2f::Distance(Q[I - 1], Q[I]) * UNefesTown::Tile;
		for (float A = Step - Left; A <= D; A += Step) { const FVector2f B = FMath::Lerp(Q[I - 1], Q[I], A / D); W.P.Add(Floor(B.X, B.Y)); W.S.Add(Far + A); }
		Far += D; Left = FMath::Fmod(Left + D, Step);
	}
	if (Q.Num() > 1 && Far - W.S.Last() > 5) W.P.Add(Floor(Q.Last().X, Q.Last().Y)), W.S.Add(Far);
}

// ---------------------------------------------------------------- what is put there
void FNefesCalling::Begin(AActor* InOwner, FNefesSparks* InSparks, FNefesGlow* InGlow)
{
	using V = FVector3f; using P = FVector2f; const FColor W = FColor::White, Red(186, 48, 40, 0), Straw(222, 190, 124, 0);
	Owner = InOwner; Sparks = InSparks; Glow = InGlow;
	World = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Paint/World"));
	auto Of = [&](EMany K, FNefesShape& S, const TCHAR* Paint, float Around, int32 Numbers, bool bShadow = true) { Many[K].M = NefesMesh::Many(Owner, S.Done(Paint, Around), Numbers); Many[K].M->SetCastShadow(bShadow); };
	// A strip of twelve (glass: 24) by four: x along it, 0 to 100, y across, -50 to 50. The shader lays it along its curve.
	for (EMany K : { Glass, Brook, Frost })
	{
		FNefesShape S;
		const int32 N = K == Glass ? 24 : 12; for (int32 I = 0; I < N; ++I) for (int32 J = 0; J < 4; ++J) { const float X = I * 100.f / N, X1 = (I + 1) * 100.f / N, Y = J * 25 - 50.f; S.Face({ V(X, Y, 0), V(X1, Y, 0), V(X1, Y + 25, 0), V(X, Y + 25, 0) }, W); }
		Of(K, S, K == Glass ? TEXT("Glass") : K == Brook ? TEXT("Brook") : TEXT("Frost"), 260, 18, false);
	}
	{	// A slab stands on its long lower edge: x is its thickness, y how wide, z how high. No corner is like another. A colour with alpha 1 takes its picture from its own place, 0 from the corners of the face.
		FNefesShape S; const P Line[] = { P(-44, 0), P(43, 0), P(47, 34), P(44, 82), P(33, 99), P(-28, 102), P(-46, 88), P(-48, 40) }; constexpr int32 N = 8;
		TArray<V> Front, Back; for (const P& Q : Line) Front.Add(V(9, Q.X * .93f, 50 + (Q.Y - 50) * .94f)), Back.Add(V(-9, Q.X * .93f, 50 + (Q.Y - 50) * .94f));
		S.Face(Front, W); Algo::Reverse(Back); S.Face(Back, W);
		for (int32 I = 0; I < N; ++I)
		{
			const P A = Line[I], B = Line[(I + 1) % N]; auto In = [](P Q, float X) { return V(X, Q.X * .93f, 50 + (Q.Y - 50) * .94f); }; auto Out = [](P Q, float X) { return V(X, Q.X, Q.Y); };
			S.Face({ Out(A, 5.5f), Out(B, 5.5f), In(B, 9), In(A, 9) }, FColor(255, 255, 255, 0)); S.Face({ Out(A, -6), Out(B, -6), Out(B, 5.5f), Out(A, 5.5f) }, FColor(255, 255, 255, 0)); S.Face({ In(A, -9), In(B, -9), Out(B, -6), Out(A, -6) }, FColor(255, 255, 255, 0));
		}
		Of(Slab, S, TEXT("Slab"), 0, 5);
	}
	if (UStaticMesh* Mesh = NefesMesh::Find(TEXT("doga_kaya1"))) Many[Boulder].M = NefesMesh::Many(Owner, Mesh, 2);
	{	// A leaf, folded along its vein and a little bent.
		FNefesShape S; const V A(-16, 0, 2), B(-4, 0, -2), C(8, 0, -2), D(17, 0, 3);
		for (float K : { -1.f, 1.f }) S.Face({ A, B, V(-5, 6.5f * K, 1) }, W), S.Face({ B, C, V(6, 5.5f * K, 1), V(-5, 6.5f * K, 1) }, W), S.Face({ C, D, V(6, 5.5f * K, 1) }, W);
		Of(Leaf, S, TEXT("Thing"), 0, 5, false);
	}
	{ FNefesShape S; S.Wheel({ P(38, 0), P(20, 10), P(17, 11), P(12, 24), P(0, 27) }, 12, Straw); S.Wheel({ P(18.5f, 10), P(17, 15) }, 12, Red); Of(Hat, S, TEXT("Thing"), 0, 5); }
	{	// Cloth that hangs by its upper edge and flies out from it; a shirt has arms.
		// Two thirds of a metre high, two metres long, with a dyed stripe at its end and a fringe; it narrows a little where it was gathered.
		FNefesShape S; auto On = [](int32 I, float Z) { return V(-I * 14.f, 0, Z * (24 + 9 * FMath::Min(1.f, I / 5.f)) + 3 * FMath::Sin(I * 1.1f)); };
		for (int32 I = 0; I < 14; ++I) for (int32 J = 0; J < 2; ++J) { const FColor D = I == 11 || I == 9 ? FColor(214, 196, 160, 0) : W; S.Face({ On(I, 1 - J), On(I, -J), On(I + 1, -J), On(I + 1, 1 - J) }, D); }
		for (int32 I = 0; I < 7; ++I) { const float Z = 28 - I * 9.f; S.Face({ V(-196, 0, Z + 3), V(-196, 0, Z - 3), V(-212, 0, Z) }, FColor(214, 196, 160, 0)); }
		Of(Cloth, S, TEXT("Thing"), 60, 5);
	}
}
void FNefesCalling::Put(EMany Kind, const FTransform& At, TConstArrayView<float> Numbers)
{
	if (!Many[Kind].M) return;
	Many[Kind].At.Add(At); Many[Kind].Numbers.Append(Numbers.GetData(), Numbers.Num());
}
void FNefesCalling::Strip(EMany Kind, const FWay& W, float Tail, float Head, float Wide, float Luck, float More)
{
	const int32 N = W.P.Num(); auto Wet = [&](const FVector& Q) { const FVector2f At = UNefesTown::Tiles(Q); return Ground && Ground->Height(At.X, At.Y) < .02f; };
	for (int32 I = 0; I + 1 < N; ++I)
	{
		if (W.S[I + 1] <= Tail || W.S[I] >= Head) continue;
		if (Kind == Frost && !Wet(W.P[I]) && !Wet(W.P[I + 1])) continue;
		const FVector P0 = W.P[I], P3 = W.P[I + 1], G0 = P3 - W.P[FMath::Max(I - 1, 0)], G3 = W.P[FMath::Min(I + 2, N - 1)] - P0;
		const float Third = (W.S[I + 1] - W.S[I]) / 3; const FVector3f C(P3 - P0), A(G0.GetSafeNormal() * Third), B = C - FVector3f(G3.GetSafeNormal() * Third);
		const float Y0 = FMath::Atan2(G0.Y, G0.X), Y3 = Y0 + FMath::FindDeltaAngleRadians(Y0, float(FMath::Atan2(G3.Y, G3.X)));
		Put(Kind, FTransform(P0), { A.X, A.Y, A.Z, B.X, B.Y, B.Z, C.X, C.Y, C.Z, W.S[I], W.S[I + 1], Tail, Head, Y0, Y3, Wide, Luck, More });
	}
}
void FNefesCalling::Lump(const FVector& From, const FVector& Hang, float Wide, float Luck, float Dt)
{
	if (Wide < 1) return;
	const float L = FMath::Max(float(Hang.Size()), Wide * 3.1f); const FVector3f C(Hang.GetSafeNormal() * L), Sway(FMath::Sin(Clock * 1.3f + Luck * 9) * Wide * .25f, FMath::Cos(Clock * 1.1f + Luck * 7) * Wide * .25f, 0), A = C * .33f - Sway, B = C * .7f + Sway * .5f;
	Put(Glass, FTransform(From), { A.X, A.Y, A.Z, B.X, B.Y, B.Z, C.X, C.Y, C.Z, 0, L, 0, L, 0, 0, Wide, Luck, 1 });
	const FVector Heart = From + FVector(C) * .8f;
	if (Glow->bOpen && Dark > 0) Glow->Add(Heart, 6 + Wide * .06f, FLinearColor(1, .42f, .10f) * Dark * 1.2f);
	// A crumb falls now and then.
	if (FMath::FRand() < Dt * 1.6f) { FSpark S; S.At = Heart + FMath::VRand() * Wide * .6f; S.Go = FVector3f(FMath::FRandRange(-12.f, 12.f), FMath::FRandRange(-12.f, 12.f), 20); S.Fall = 60; S.Life = 1.5f; S.From = 9; S.To = 3; S.Dye = FColor(255, 140, 50); Sparks->Throw(S); }
}
void FNefesCalling::Puff(const FVector& At, float Wide, int32 Count, FColor Dye, float Life)
{
	for (int32 I = 0; I < Count; ++I) { FSpark D; const FVector G = FMath::VRand(); D.Kind = ESpark::Smoke; D.At = At + FVector(G.X, G.Y, 0) * Wide * .4f + Up * 5; D.Go = FVector3f(G.X * Wide, G.Y * Wide, 22); D.Life = Life * FMath::FRandRange(.8f, 1.2f); D.From = 14; D.To = Wide * .9f; D.Dye = Dye; Sparks->Throw(D); }
}
int32 FNefesCalling::Waddle(const FWay& W, float Gone, float Wide, FTransform& At) const
{
	// It stands on one lower corner and swings the other one forward: the corner it stands on does not slide. So many whole steps that it ends where it should.
	const float Most = .46f, All = W.Long(), Step = FMath::Max(All, 1.f) / FMath::Max(1, FMath::RoundToInt(All / (Wide * FMath::Sin(Most)))), Far = FMath::Clamp(Gone, 0.f, FMath::Max(All, 1.f) - .01f) / Step;
	const int32 N = FMath::FloorToInt(Far); const float K = Soft(.08f, .92f, Far - N), Side = N & 1 ? 1 : -1, Turn = -Most * FMath::Cos(UE_PI * K);
	const float S = Step * (N + .5f + .5f * FMath::Sin(Turn) / FMath::Sin(Most));
	const FVector Go = W.Go(S), Right(-Go.Y, Go.X, 0);
	const FQuat Yaw(Up, FMath::Atan2(Go.Y, Go.X) + Side * Turn), Lean(FVector(1, 0, 0), -Side * .13f * FMath::Sin(UE_PI * K));
	const FVector Foot(0, Side * Wide / 2, 0), Middle = Floor(W.At(S)) - Right * Side * Wide / 2 * (FMath::Cos(Turn) - FMath::Cos(Most));
	At = FTransform(-Foot) * FTransform(Lean) * FTransform(Foot) * FTransform(Yaw, Middle);
	return N;
}
/** Leaves, petals, seeds: each has its own place in the crowd. They lie where it begins, get up when it reaches them, and come to rest where it ends. */
void FNefesCalling::Flock(const FWay& W, float Head, float Spread, int32 Count, float Low, float High, TConstArrayView<FColor> Dyes, float Luck, float Size)
{
	const float Long = W.Long();
	for (int32 I = 0; I < Count; ++I)
	{
		const float A = Frac(I * .618034f + Luck), B = Frac(I * .7548777f + Luck * 3), C = Frac(I * .5698403f + Luck * 7), S = Head - Spread * A, Over = FMath::Max(0.f, S - Long);
		const float Rise = Soft(-120, 260, S) * (1 - Soft(0, 900, Over)), Fade = 1 - Soft(1300, 1700, Over); if (Fade <= 0 || S < -600) continue;
		const float Along = FMath::Clamp(S, 0.f, Long), Beyond = 330 * (1 - FMath::Exp(-Over / 330)), T = Clock + I * 1.7f;
		const FVector Go = W.Go(Along), Right(-Go.Y, Go.X, 0);
		FVector P = W.At(Along) + Go * (Beyond + FMath::Min(S, 0.f) * .1f) + Right * ((B - .5f) * 330 + 70 * FMath::Sin(T * .9f + C * 6) * Rise);
		P = Floor(P) + Up * (3 + Rise * (Low + (High - Low) * C + 45 * FMath::Sin(T * 1.3f + B * 6)));
		const FRotator Turn(FMath::Sin(T * 2.1f) * 55 * Rise, FMath::RadiansToDegrees(FMath::Atan2(Go.Y, Go.X)) + 60 * FMath::Sin(T * 1.1f) + (1 - Rise) * 360 * C, (T * 150 * (.6f + B)) * FMath::Min(1.f, Rise * 3) * (Over > 0 ? 0 : 1) + 40 * Rise * FMath::Sin(T * 1.9f));
		const FLinearColor D(Dyes[I % Dyes.Num()]);
		Put(Leaf, FTransform(Turn, P, FVector(Size * (.75f + .6f * B) * Fade)), { D.R, D.G, D.B, .06f, 0 });
	}
}
void FNefesCalling::Splash(const FVector& At, float Wide, int32 Count)
{
	for (int32 I = 0; I < Count; ++I)
	{
		const float A = 2 * UE_PI * (I + FMath::FRand() * .6f) / Count, V = Wide * FMath::FRandRange(.5f, 1.2f);
		FSpark S; S.Kind = ESpark::Drop; S.At = At + FVector(FMath::Cos(A), FMath::Sin(A), 0) * Wide * .3f + Up * 6; S.Go = FVector3f(FMath::Cos(A) * V, FMath::Sin(A) * V, Wide * FMath::FRandRange(1.1f, 2.1f)); S.Fall = 620; S.Life = FMath::FRandRange(.45f, .8f); S.From = FMath::FRandRange(12.f, 24.f); S.To = 9; S.Dye = FColor(196, 226, 232); Sparks->Throw(S);
	}
}
/** The grass and the leaves of the trees bow here; the two strongest are seen. */
void FNefesCalling::Gust(const FVector& At, const FVector& Go, float Much)
{
	const FVector4f G(At.X, At.Y, Go.X * Much, Go.Y * Much); auto Power = [](const FVector4f& B) { return B.Z * B.Z + B.W * B.W; };
	const int32 I = Power(Blows[0]) <= Power(Blows[1]) ? 0 : 1;
	if (Much * Much > Power(Blows[I])) Blows[I] = G;
}

// ---------------------------------------------------------------- the hour of each calling
static const std::string& IdOf(const UNefesTown& T, int32 Calling) { static const std::string None; return size_t(Calling) < T.Defs.callings.size() ? T.Defs.callings[size_t(Calling)].id : None; }
void FNefesCalling::Start(UNefesTown& T, FShow& S)
{
	const std::string& Id = IdOf(T, S.C.calling);
	S.Wicks.Reset();
	if (Id == "uzak_islik" && S.Way.P.Num())
	{
		// Out over the edge of the land, to whoever may be there.
		const FVector From = S.Way.P[0], G = FVector(From.X, From.Y, 0).GetSafeNormal(1e-4, FVector(-1, 0, 0)), Side(-G.Y, G.X, 0); TArray<FVector> P;
		for (int32 K = 0; K < 14; ++K) P.Add(From + G * K * 330 + Side * 160 * FMath::Sin(K * .8f) + Up * K * 40);
		S.Way.P = P; S.Way.S.Reset(); for (int32 K = 0; K < 14; ++K) S.Way.S.Add(K ? S.Way.S.Last() + float(FVector::Dist(P[K], P[K - 1])) : 0.f);
	}
	if (Id == "tutustur" && S.Way.P.Num() > 1)
	{
		// Every lamp near the line is a perch, in the order in which one passes them; where there is none for a while it sits down on the way.
		TArray<TPair<float, FVector>> All; const float Reach = T.Defs.callings[S.C.calling].reach * UNefesTown::Tile;
		for (const nefes::Building& B : T.Town.buildings)
		{
			const nefes::BuildingDef& D = T.Town.def(B); const FTransform At = FNefesHouses::Spot(D, B.x, B.y, B.turn, B.height);
			for (const nefes::Json& L : T.Defs.file("nokta")[D.mesh]["lamps"].list)
			{
				const FVector P = At.TransformPosition(FVector(L[0].num(), L[1].num(), L[2].num()) * 100); float Best = Reach, Far = 0;
				for (int32 I = 0; I < S.Way.P.Num(); ++I) if (const float R = FVector::Dist2D(P, S.Way.P[I]); R < Best) Best = R, Far = S.Way.S[I];
				if (Best < Reach) All.Emplace(Far, P);
			}
		}
		All.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
		S.Wicks.Add(S.Way.P[0] + Up * 60); float Last = 0;
		for (const auto& [Far, P] : All) { if (S.Wicks.Num() > 1 && FVector::Dist(P, S.Wicks.Last()) < 130) continue; while (Far - Last > 700) Last += 500, S.Wicks.Add(S.Way.At(Last) + Up * 45); S.Wicks.Add(P); Last = Far; }
		while (S.Way.Long() - Last > 500) Last += 450, S.Wicks.Add(S.Way.At(Last) + Up * 45);
	}
	if (Id == "tas_kaldir" && S.Way.P.Num())
	{
		// It looks like the boulder that lay there.
		const FVector2f At = UNefesTown::Tiles(S.Way.P[0]); float Best = 6; const nefes::Plant* Of = nullptr;
		for (const nefes::Plant& P : T.Town.land.plants) if (P.mesh.find("kaya") != std::string::npos || P.mesh.find("bazalt") != std::string::npos || P.mesh.find("asi") != std::string::npos || P.mesh.find("solgun") != std::string::npos)
			if (const float D = FVector2f::DistSquared(At, FVector2f(P.x, P.y)); D < Best) Best = D, Of = &P;
		if (UStaticMesh* Mesh = Of ? NefesMesh::Find(UNefesTown::Say(Of->mesh)) : nullptr; Mesh && Many[Boulder].M) { Many[Boulder].M->SetStaticMesh(Mesh); S.Next = Of->size; S.Turn0 = S.Turn1 = Of->turn; }
		else S.Next = .7f;
		// The core has laid it there already; the land shows it when it has arrived.
		if (const std::vector<nefes::Plant>& All = T.Town.land.plants; S.C.id >= 0 && !S.C.way.empty() && !All.empty() && FMath::Abs(All.back().x - S.C.way.back().x) + FMath::Abs(All.back().y - S.C.way.back().y) < .1f) S.Turn1 = All.back().turn;
	}
	S.bLand = S.C.id >= 0 && S.C.person < 0 && S.Age < 8 && (Id == "tas_kaldir" || Id == "yerlestir" || Id == "adim_tasi" || Id == "tohum_tasi" || Id == "kucuk_pinar");
	if (S.bLand) T.LandWaits = T.Town.version;
}
void FNefesCalling::Tick(UNefesTown& T, float Dt)
{
	Now = &T; Dt = T.bPaused ? 0 : FMath::Min(Dt * T.Speed, .2f); Clock += Dt; ++Round; bool bWaits = false; Dark = FNefesHouses::Dark(T.Town.hour());
	if (!Ground) for (TActorIterator<ANefesGround> It(Owner->GetWorld()); It; ++It) Ground = *It;
	for (FMany& M : Many) M.At.Reset(), M.Numbers.Reset();
	Blows[0] = Blows[1] = FVector4f(0, 0, 0, 0); Warm = FVector4f(0, 0, 0, 0);
	const double Day = T.Town.day;
	const bool bHand = T.Hand == ENefesHand::Call && size_t(T.HandCalling) < T.Defs.callings.size();
	if (bHand && !T.Drawn.empty())
	{
		// The breath is there while the stroke still grows.
		FShow* S = Shows.Find(-1);
		if (!S || S->Gone >= 0) { S = &Shows.Add(-1); S->C.id = -1; S->C.calling = T.HandCalling; S->C.folk = T.Defs.callings[T.HandCalling].folk; S->Luck = FMath::FRand(); }
		S->C.shown = S->C.until = Day + 1; S->Round = Round;
		if (S->Points != int32(T.Drawn.size())) { S->Points = int32(T.Drawn.size()); S->C.way = T.Drawn; Lay(S->Way, T.Drawn); Start(T, *S); }
	}
	for (const nefes::Called& C : T.Town.called)
	{
		// Everyday callers of the town wait until the town needs them; the design for it is not decided.
		if (C.calling < 0) continue;
		FShow* S = Shows.Find(C.id);
		if (!S && Day > C.shown + 1. / 360 && Day > C.until) continue;
		if (!S)
		{
			// What the hand has drawn goes on without a break when the core takes it.
			FShow New; New.Luck = Frac(C.id * .618034f); New.Age = FMath::Max(0., (Day - C.from) * 360);
			if (const FShow* Was = Shows.Find(-1); Was && C.person < 0 && Was->C.calling == C.calling) New = *Was, Shows.Remove(-1);
			New.C = C; Lay(New.Way, C.way); Start(T, New); S = &Shows.Add(C.id, MoveTemp(New));
		}
		S->C.shown = C.shown; S->C.until = C.until; S->C.unity = C.unity; S->Round = Round;
	}
	for (auto It = Shows.CreateIterator(); It; ++It)
	{
		FShow& S = It->Value;
		S.Age += Dt;
		if (S.Gone < 0 && (S.Round != Round || Day > S.C.shown)) S.Gone = 0;
		if (S.Gone >= 0) S.Gone += Dt;
		if (S.Gone > 4 && (S.Round != Round || Day > S.C.until)) { It.RemoveCurrent(); continue; }
		if (S.bLand && S.Age > 20) S.bLand = false;
		switch (S.C.folk) { case nefes::Folk::Kor: Fire(T, S, Dt); break; case nefes::Folk::Akar: Water(T, S, Dt); break; case nefes::Folk::Kaya: Stone(T, S, Dt); break; default: Wind(T, S, Dt); }
		bWaits |= S.bLand;
	}
	if (!bWaits) T.LandWaits = -1;
	if (bHand && T.Drawn.empty() && T.Under.X >= 0) Hold(T, Dt); else HeldFor = 0;
	for (FMany& M : Many) if (M.M) NefesMesh::Set(M.M, M.At, M.Numbers);
	auto Tell = [&](const TCHAR* Name, const FVector4f& V) { UKismetMaterialLibrary::SetVectorParameterValue(Owner, World, Name, FLinearColor(V.X, V.Y, V.Z, V.W)); };
	Tell(TEXT("Gust"), Blows[0]); Tell(TEXT("Gust2"), Blows[1]); Tell(TEXT("Warm"), Warm);
}

// ---------------------------------------------------------------- fire
void FNefesCalling::Fire(UNefesTown& T, FShow& S, float Dt)
{
	const std::string& Id = IdOf(T, S.C.calling); const float Comes = Soft(0, 1.1f, S.Age), Goes = S.Gone < 0 ? 1 : 1 - Soft(0, 1.6f, S.Gone), Long = S.Way.Long();
	if (Id == "kor_yagmuru")
	{
		const float Reach = T.Defs.callings[S.C.calling].reach * UNefesTown::Tile; if (S.Way.P.IsEmpty()) return;
		if (Glow->bOpen && Dark > 0) Glow->Add(S.Way.P[0], Reach / 100, FLinearColor(1, .45f, .14f) * Dark * .35f * Comes * Goes);
		for (S.Next -= Dt; S.Next < 0 && S.Gone < 0; S.Next += 1 / 18.f)
		{
			const float A = FMath::FRand() * 2 * UE_PI, R = Reach * FMath::Sqrt(FMath::FRand());
			FSpark E; E.At = Floor(S.Way.P[0] + FVector(FMath::Cos(A) * R, FMath::Sin(A) * R, 0)) + Up * FMath::FRandRange(700.f, 1100.f); E.Go = FVector3f(18, -14, -FMath::FRandRange(75.f, 120.f)); E.Fall = 9; E.Life = 7; E.From = FMath::FRandRange(16.f, 34.f); E.To = 8; E.Dye = FMath::RandBool() ? FColor(255, 128, 44) : FColor(255, 176, 84); Sparks->Throw(E);
		}
		return;
	}
	if (Id == "tutustur" && S.Wicks.Num() > 1)
	{
		// From wick to wick like a small bird: up, a bow, and it sits a moment.
		if (S.Step < 0) S.Step = 0, S.Head = 0;
		if (S.Step + 1 < S.Wicks.Num())
		{
			const float Far = FVector::Dist(S.Wicks[S.Step], S.Wicks[S.Step + 1]); S.Head += Dt / (.40f + Far / 900);
			if (S.Head >= 1)
			{
				S.Head = 0; ++S.Step;
				FSpark F; F.Kind = ESpark::Flame; F.At = S.Wicks[S.Step] - Up * 6; F.Life = 5; F.From = 34; F.To = 12; Sparks->Throw(F); Sparks->Burst(S.Wicks[S.Step], FColor(255, 150, 60), 5, 70, ESpark::Ember);
			}
		}
		const FVector A = S.Wicks[S.Step], B = S.Wicks[FMath::Min(S.Step + 1, S.Wicks.Num() - 1)]; const float K = Soft(.22f, 1, S.Head);
		const FVector At = FMath::Lerp(A, B, K) + Up * (34 + FMath::Min(170.f, float(FVector::Dist(A, B)) * .32f) * FMath::Sin(UE_PI * K));
		Lump(At, FVector(0, 0, -44) - (B - A).GetSafeNormal() * 16 * FMath::Sin(UE_PI * K), 15 * Comes * Goes, S.Luck, Dt);
		for (int32 I = 0; Glow->bOpen && Dark > 0 && I <= S.Step; ++I) Glow->Add(S.Wicks[I], 7, FLinearColor(1, .5f, .16f) * Dark * .6f);
		// What was woken burns until evening: every perch in its turn.
		if (S.Step > 0 && (S.Next -= Dt) < 0) { S.Next = 4.6f / (S.Step + 1); S.Points = (S.Points + 1) % (S.Step + 1); FSpark F; F.Kind = ESpark::Flame; F.At = S.Wicks[S.Points] - Up * 6; F.Life = 5; F.From = 26; F.To = 20; Sparks->Throw(F); }
		return;
	}
	if (S.Way.P.IsEmpty()) return;
	// Warm Hands: it hangs over the land and follows, a hand's breadth higher here and lower there; where it goes the snow gives way.
	S.Head = FMath::FInterpTo(S.Head, Long, Dt, 1.8f);
	const FVector Here = Floor(S.Way.At(S.Head)), Go = S.Way.Go(S.Head); const float Rush = FMath::Clamp((Long - S.Head) / 300, 0.f, 1.f);
	Lump(Here + Up * (175 + 12 * FMath::Sin(Clock * 1.7f)) - Go * 34 * Rush, FVector(0, 0, -62) + Go * 26 * Rush, 27 * Comes * Goes, S.Luck, Dt);
	const float Much = Comes * FMath::Clamp(float(S.C.until - T.Town.day) * 60, 0.f, 1.f);
	if (Much > Warm.W) Warm = FVector4f(Here.X, Here.Y, 620, Much);
	if (S.Gone < 0 && T.Town.season() == 3 && (S.Next -= Dt) < 0) { S.Next = .22f; FSpark V; V.Kind = ESpark::Smoke; V.At = Here + FVector(FMath::FRandRange(-200.f, 200.f), FMath::FRandRange(-200.f, 200.f), 15); V.Go = FVector3f(0, 0, 45); V.Life = 2.6f; V.From = 24; V.To = 110; V.Dye = FColor(214, 206, 204); Sparks->Throw(V); }
}

// ---------------------------------------------------------------- water
void FNefesCalling::Water(UNefesTown& T, FShow& S, float Dt)
{
	const std::string& Id = IdOf(T, S.C.calling); const float Long = S.Way.Long();
	if (Id == "durgun_su")
	{
		// It sets quietly from the shore and is given back from there.
		const bool bLasts = T.Town.day < S.C.until && S.Round == Round;
		S.Head = FMath::Min(Long, S.Head + Dt * 260); if (!bLasts) S.Tail = FMath::Min(Long, S.Tail + Dt * 420); else if (S.Gone >= 0) S.Gone = FMath::Min(S.Gone, 1.f);
		if (S.Tail < S.Head) Strip(Frost, S.Way, S.Tail, S.Head, 105, S.Luck);
		return;
	}
	const float Comes = Soft(0, 1.4f, S.Age);
	if (S.Way.P.Num() < 2)
	{
		// A spring: the ground gets restless, then the water is there.
		if (S.Way.P.IsEmpty() || S.Gone >= 0) return;
		const FVector At = S.Way.P[0];
		if (S.Age < 2.4f && (S.Next -= Dt) < 0) S.Next = .26f - .06f * S.Age, Splash(At + FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), 0), 30 + 22 * S.Age, 3);
		if (S.Age >= 2.4f && S.Step < 0) S.Step = 0, S.bLand = false, Splash(At, 190, 34), Puff(At, 130, 5, FColor(214, 226, 232), 1.6f);
		return;
	}
	// A brook finds its bed: quick at first, then as fast as the hand; when it is done, its end runs after it.
	const float Before = S.Head; S.Head = FMath::Min(Long, S.Head + Dt * (420 + FMath::Max(0.f, Long - S.Head) * .9f)); if (S.Gone >= 0) S.Tail = FMath::Min(Long, S.Tail + Dt * FMath::Max(500.f, Long / 1.8f));
	if (S.Tail < S.Head) Strip(Brook, S.Way, S.Tail, S.Head, 38 * Comes, S.Luck);
	const FVector Nose = S.Way.At(S.Head) + Up * 10;
	if ((S.Head > Before || S.Head >= Long) && S.Tail < Long && (S.Next -= Dt) < 0) { S.Next = S.Head < Long ? .10f : .34f; const FVector G = S.Way.Go(S.Head); FSpark D; D.Kind = ESpark::Drop; D.At = Nose; D.Go = FVector3f(G * 90) + FVector3f(FMath::FRandRange(-70.f, 70.f), FMath::FRandRange(-70.f, 70.f), FMath::FRandRange(130.f, 220.f)); D.Fall = 620; D.Life = .6f; D.From = FMath::FRandRange(11.f, 19.f); D.To = 8; D.Dye = FColor(196, 226, 232); Sparks->Throw(D); }
	if (S.Head >= Long && Before < Long) Splash(Nose, 170, 26);
}

// ---------------------------------------------------------------- stone
void FNefesCalling::Stone(UNefesTown& T, FShow& S, float Dt)
{
	const std::string& Id = IdOf(T, S.C.calling); const float Long = S.Way.Long();
	auto Tint = [&](int32 I) { return .86f + .28f * Frac(I * .618f + S.Luck); };
	if (Id == "adim_tasi")
	{
		// Slabs turn over in the grass, one after the other, as sleepers do.
		const int32 N = FMath::Max(1, FMath::RoundToInt(Long / 100)); S.Head = FMath::Min(Long + 900, S.Head + Dt * 480);
		for (int32 I = 0; I < N; ++I)
		{
			const float Far = (I + .5f) * Long / N, K = FMath::Clamp((S.Head - Far) / 620, 0.f, 1.f), Last = K - Dt * 480 / 620, Sink = S.Gone < 0 ? 0 : Soft(.5f, 2.5f, S.Gone); if (K <= 0) continue;
			const FVector Go = S.Way.Go(Far), Right(-Go.Y, Go.X, 0), Side = I & 1 ? Right : -Right, Middle = Floor(S.Way.At(Far));
			// Its lower edge is the hinge: it lay on its back outside of the way and comes to lie on its face in it.
			const float Fall = FMath::Lerp(-.52f, .5f, Soft(0, 1, K)) * UE_PI + .05f * FMath::Sin(K * 40) * Soft(.80f, .86f, K) * (1 - Soft(.86f, 1, K));
			const FQuat Turn = FQuat(Up, FMath::Atan2(-Side.Y, -Side.X)) * FQuat(FVector(0, 1, 0), Fall);
			Put(Slab, FTransform(Turn, Middle + Side * 82 + Up * (9 - 22 * Sink - 14 * (1 - Soft(0, .3f, K))), FVector(1, .98f, 1.62f + .1f * Frac(I * .755f))), { Tint(I), Tint(I), Tint(I), 0, Frac(I * .37f) });
			if (K > .82f && Last <= .82f) Puff(Middle, 90, 4);
		}
		if (S.Head > Long + 600) S.bLand = false;
		return;
	}
	if (Id == "tas_kaldir" && S.Way.P.Num())
	{
		UStaticMesh* Mesh = Many[Boulder].M ? Many[Boulder].M->GetStaticMesh() : nullptr; if (!Mesh) return;
		const float Size = S.Next, Wide = Mesh->GetBoundingBox().GetSize().Y * Size * .7f; FTransform At, A, B;
		// As long as the stroke grows the boulder of the land still lies there: it only stretches, and dust runs ahead.
		if (S.C.id < 0) { if (S.Gone < 0 && FMath::FRand() < Dt * 9) Puff(S.Way.P[0], Wide * .7f, 2), Puff(S.Way.At(FMath::FRand() * Long), 45, 1); return; }
		S.Head = FMath::Min(Long, S.Head + Dt * FMath::Clamp(Wide * 1.1f + (Long - S.Head) * .22f, 90.f, 420.f) * Soft(0, .8f, S.Age));
		const int32 N = Waddle(S.Way, S.Head, Wide, At); if (N != S.Step) { S.Step = N; Puff(At.GetLocation(), Wide * .8f, 5); }
		// It begins as it lay and ends as it will lie.
		Waddle(S.Way, 0, Wide, A); Waddle(S.Way, Long, Wide, B); const float E0 = FMath::FindDeltaAngleDegrees(float(A.Rotator().Yaw), S.Turn0), E1 = E0 + FMath::FindDeltaAngleDegrees(E0, S.Turn1 - float(B.Rotator().Yaw));
		if (S.Head >= Long) S.bLand = false; else if (S.Gone >= 0) S.Gone = 0;
		At = FTransform(FRotator(0, FMath::Lerp(E0, E1, S.Head / FMath::Max(Long, 1.f)), 0), FVector::ZeroVector, FVector(Size)) * At; if (S.Gone < .15f) Put(Boulder, At, { 0, .5f });
		return;
	}
	if (Id == "yerlestir")
	{
		S.Head = FMath::Min(Long, S.Head + Dt * 520); if (S.Head >= Long * .6f) S.bLand = false;
		if (S.Gone < 0 && S.Way.P.Num() && (S.Next -= Dt) < 0) { S.Next = .09f; const float Far = FMath::Max(0.f, S.Head - FMath::FRand() * 500); const FVector G = S.Way.Go(Far); Puff(Floor(S.Way.At(Far) + FVector(-G.Y, G.X, 0) * FMath::FRandRange(-330.f, 330.f)), 70, 2); }
	}
}

// ---------------------------------------------------------------- wind
void FNefesCalling::Wind(UNefesTown& T, FShow& S, float Dt)
{
	// A crowd of leaves goes along the stroke, and where it is the grass bows.
	const bool bSeeds = IdOf(T, S.C.calling) == "tohum_tasi"; const float Long = S.Way.Long(), Comes = Soft(0, 1.2f, S.Age); if (S.Way.P.Num() < 2) return;
	S.Head += Dt * 560 * Soft(0, 1, S.Age);
	if (bSeeds && S.Head > Long + 250) S.bLand = false;
	if (!bSeeds && S.Gone < 0 && S.Head > Long + 2300) S.Head = -300, S.Luck = Frac(S.Luck + .37f);      // as long as it blows, the next crowd comes
	const bool bWarmYear = T.Town.season() == 0;
	Flock(S.Way, S.Head, FMath::Min(900.f, 300 + Long * .3f), 90, 50, 420, bSeeds ? Seeds : bWarmYear ? Spring : Straws, S.Luck, bSeeds ? 1.35f : 1.9f);
	if (!bSeeds)
	{
		// Somebody's washing and somebody's hat are always among it.
		for (int32 I = 0; I < 4; ++I)
		{
			const float Mine = S.Head - 160 - I * 210, Far = FMath::Clamp(Mine, 0.f, Long), Over = FMath::Max(0.f, Mine - Long), Air = Soft(-80, 420, Mine) * (1 - Soft(100, 900, Over)), Fade = Soft(-80, 60, Mine) * (1 - Soft(1300, 1700, Over)), A = Clock * 1.9f + I * 2; if (Fade <= 0) continue;
			const FVector Go = S.Way.Go(Far), Side(-Go.Y, Go.X, 0), At = Floor(S.Way.At(Far) + Go * 300 * (1 - FMath::Exp(-Over / 300)) + Side * (I * 83 % 260 - 110 + 60 * FMath::Sin(A * .5f))) + Up * (12 + Air * (200 + 70 * FMath::Sin(A * .7f) + 55 * I)); const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(Go.Y, Go.X));
			if (I == 1) Put(Hat, FTransform(FRotator(70 * Air * FMath::Sin(A), A * 60 * Air, 90 * Air * FMath::Sin(A * .8f)), At, FVector(Fade)), { 1, 1, 1, 0, 0 });
			else { static const FLinearColor Dyes[] = { FLinearColor(.56f, .50f, .38f), FLinearColor(1, 1, 1), FLinearColor(.12f, .20f, .30f), FLinearColor(.48f, .13f, .07f) }; const FLinearColor& D = Dyes[I]; Put(Cloth, FTransform(FRotator(-10 + 22 * Air * FMath::Sin(A) - 70 * (1 - Air), Yaw + 25 * FMath::Sin(A * .6f), 35 * FMath::Sin(A * .8f)), At, FVector(Fade * .95f)), { D.R, D.G, D.B, .04f, 3 }); }
		}
	}
	const float At = FMath::Clamp(S.Head - 150, 0.f, Long); Gust(S.Way.At(At), S.Way.Go(At), 1.5f * Comes * (1 - Soft(Long, Long + 900, S.Head)));
	{ const float Back = FMath::Clamp(S.Head - 800, 0.f, Long); Gust(S.Way.At(Back), S.Way.Go(Back), 1.1f * Comes * (1 - Soft(Long, Long + 900, S.Head - 650))); }
}

// ---------------------------------------------------------------- in the hand
void FNefesCalling::Hold(UNefesTown& T, float Dt)
{
	const FVector Goal = Floor(T.UnderExact.X, T.UnderExact.Y); const float Real = Owner->GetWorld()->GetDeltaSeconds(); FVector Was = HeldAt;
	HeldAt = HeldFor <= 0 || FVector::Dist2D(HeldAt, Goal) > 3000 ? Goal : FMath::VInterpTo(HeldAt, Goal, Real, 6); HeldFor += Real; if (HeldFor <= Real) Was = HeldAt;
	const float In = Soft(0, .5f, HeldFor), A = Clock; const FVector Lag = (Goal - HeldAt).GetClampedToMaxSize(120);
	switch (T.Defs.callings[T.HandCalling].folk)
	{
	case nefes::Folk::Kor: Lump(Floor(HeldAt) + Up * (190 + 8 * FMath::Sin(A * 1.7f)) + Lag * .35f, FVector(0, 0, -58) - Lag * .3f, 21 * In, .3f, Dt); break;
	case nefes::Folk::Akar:
	{	// a puddle of a brook that turns round itself like a dog before it lies down
		FWay W; for (int32 I = 0; I < 8; ++I) { const float K = I / 7.f, B = A * .9f + K * 4.2f; const FVector Q = Floor(HeldAt + FVector(FMath::Cos(B), FMath::Sin(B), 0) * (62 + 26 * K) - Lag * (1 - K)); W.S.Add(W.P.Num() ? W.S.Last() + float(FVector::Dist(Q, W.P.Last())) : 0.f); W.P.Add(Q); }
		Strip(Brook, W, W.Long() * (1 - In), W.Long(), 18, .3f); break;
	}
	case nefes::Folk::Kaya:
	{	// a small slab that shifts from one foot to the other
		const FVector Go = Lag.Size2D() > 8 ? Lag.GetSafeNormal2D() : FVector(-1, 0, 0); const float Tilt = .10f * FMath::Sin(A * (Lag.Size2D() > 8 ? 7 : 2)), Side = Tilt > 0 ? 1 : -1; const FVector Foot(0, -Side * 40, 0);
		Put(Slab, FTransform(-Foot) * FTransform(FQuat(FVector(1, 0, 0), Tilt)) * FTransform(Foot) * FTransform(FQuat(Up, FMath::Atan2(Go.Y, Go.X) + Tilt * 1.5f), Floor(HeldAt), FVector(.62f * In)), { 1, 1, 1, 0, .4f }); break;
	}
	default:
		for (int32 I = 0; I < 9; ++I)
		{
			const float K = I * .7f, B = A * (.7f + .1f * (I % 3)) + K * 2.4f; const FLinearColor D(Spring[I % 4]);
			Put(Leaf, FTransform(FRotator(50 * FMath::Sin(A * 2 + K), A * 80 + I * 40, 70 * FMath::Sin(A * 1.7f + K * 3)), Floor(HeldAt) + FVector(FMath::Sin(B) * 105 + 30 * FMath::Sin(A * 1.9f + I), FMath::Cos(B * .83f + I) * 105, 70 + 65 * FMath::Sin(A * .9f + K * 2)) - Lag * Frac(I * .618f), FVector(1.05f * In)), { D.R, D.G, D.B, .06f, 0 });
		}
		Gust(HeldAt, FVector(FMath::Cos(A * .5f), FMath::Sin(A * .5f), 0), .7f * In);
	}
}
