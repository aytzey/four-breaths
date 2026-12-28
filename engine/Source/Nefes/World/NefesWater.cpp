#include "World/NefesWater.h"
#include "Engine/Texture2D.h"
#include "Game/NefesTown.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "World/NefesGround.h"

using namespace nefes;

ANefesWater::ANefesWater()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
	for (TObjectPtr<UProceduralMeshComponent>* M : { &Mesh, &Soft })
	{
		*M = CreateDefaultSubobject<UProceduralMeshComponent>(M == &Mesh ? "Mesh" : "Soft");
		(*M)->SetupAttachment(RootComponent);
		(*M)->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		(*M)->SetCastShadow(false);
	}
	Soft->TranslucencySortPriority = -1;       // steam and rain are in front of the clouds
}
void ANefesWater::Quad(FPart& P, float X0, float Y0, float X1, float Y1, float Z, TFunctionRef<FColor(float, float)> Dye)
{
	const int32 B = P.V.Num();
	for (int32 K = 0; K < 4; ++K) { const float X = K & 1 ? X1 : X0, Y = K >> 1 ? Y1 : Y0; P.V.Add(UNefesTown::Place(X, Y, Z)); P.Up.Add(FVector::UpVector); P.C.Add(Dye(X, Y)); P.U.Add(FVector2D(X, Y)); }
	P.I.Append({ B, B + 2, B + 1, B + 1, B + 2, B + 3 });
}
void ANefesWater::Disc(FPart& P, float X, float Y, float R, float Z, FColor Dye, float Bank)
{
	const int32 B = P.V.Num(); const Land& L = UNefesTown::Get(this)->Town.land;
	for (int32 K = 0; K <= 20; ++K)
	{
		const float A = K * 2 * PI / 20, C = FMath::Cos(A), S = FMath::Sin(A); float Out = R;
		for (float Q = R - Bank, Top = -1000; Q < R + .01f; Q += .1f) if (const float H = L.heightAt(X + C * Q, Y + S * Q); H > Top) Top = H, Out = Q;      // no edge in the air where the land falls away behind the bank
		const float U = K ? X + C * Out : X, V = K ? Y + S * Out : Y;
		P.V.Add(UNefesTown::Place(U, V, Z)); P.Up.Add(FVector::UpVector); P.C.Add(Dye); P.U.Add(FVector2D(U, V));
		if (K) P.I.Append({ B, B + K % 20 + 1, B + K });
	}
}
void ANefesWater::Band(FPart& P, const std::vector<std::array<float, 2>>& Line, float Half, float Lift, FColor Dye, TFunctionRef<float(float, float)> Height)
{
	TArray<FVector2f> S;
	for (size_t K = 0; K + 1 < Line.size(); ++K)
	{
		const FVector2f A(Line[K][0], Line[K][1]), B(Line[K + 1][0], Line[K + 1][1]);
		const int32 N = FMath::Max(1, FMath::CeilToInt((B - A).Size() * 4));
		for (int32 E = 0; E < N; ++E) S.Add(FMath::Lerp(A, B, float(E) / N));
	}
	float Long = 0, Before = 0;
	for (int32 K = 0; K < S.Num(); ++K)
	{
		const FVector2f D = (S[FMath::Min(K + 1, S.Num() - 1)] - S[FMath::Max(K - 1, 0)]).GetSafeNormal(), Side(-D.Y, D.X), Q = S[K] - D * .4f;
		const float Z = FMath::Max3(Height(Q.X, Q.Y), Height(Q.X + Side.X * Half * .6f, Q.Y + Side.Y * Half * .6f), Height(Q.X - Side.X * Half * .6f, Q.Y - Side.Y * Half * .6f)) + Lift;
		const float Step = K ? FVector2f(.5f, Before - Z).Size() : 0, Fall = K ? FMath::Clamp((Before - Z - .15f) * 1.6f, 0.f, 1.f) : 0;
		Long += Step; Before = Z;
		const int32 B = P.V.Num();
		// It ends and begins softly.
		const float Ends = FMath::Min(1.f, FMath::Min(K, S.Num() - 1 - K) / 5.f);
		for (int32 E = -1; E <= 1; E += 2)
		{
			P.V.Add(UNefesTown::Place(S[K].X + Side.X * Half * E, S[K].Y + Side.Y * Half * E, Z)); P.Up.Add(FVector::UpVector);
			P.C.Add(FColor(Dye.R, Dye.G, uint8(Ends * 255), uint8(Fall * 255))); P.U.Add(FVector2D(E * .5f + .5f, Long));
		}
		if (K) P.I.Append({ B - 2, B - 1, B, B - 1, B + 1, B, B - 2, B, B - 1, B - 1, B, B + 1 });
	}
}
void ANefesWater::Put(int32 Section, const FPart& P, const TCHAR* Paint)
{
	UProceduralMeshComponent* M = Section == 0 || Section == 4 ? Mesh : Soft;
	if (P.I.IsEmpty()) { M->ClearMeshSection(Section); return; }
	M->CreateMeshSection(Section, P.V, P.I, P.Up, P.U, P.C, TArray<FProcMeshTangent>(), false);
	UMaterialInstanceDynamic* I = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Paint/%s"), Paint)), this);
	I->SetTextureParameterValue("Height", Floor->Heights); I->SetTextureParameterValue("Signs", Floor->Signs);
	M->SetMaterial(Section, I);
}
void ANefesWater::Make(const ANefesGround& Ground)
{
	Floor = &Ground;
	const Land& L = UNefesTown::Get(this)->Town.land;
	auto Wild = [&](float X, float Y) { return L.natural(X, Y); };
	FPart Water, Cloud, Lava;
	constexpr int32 From = -192, To = 320;
	// Around Akar the water is dark.
	auto Sea = [&](float X, float Y) { const Point D = L.drawn(Folk::Akar, X, Y); return FColor(0, uint8(255 * FMath::SmoothStep(10.f, 46.f, D[1] - D[0]) * FMath::SmoothStep(64.f, 80.f, D[1])), 0, 255); };
	for (int32 Y = From; Y < To; Y += 8)
		for (int32 X = From; X < To; X += 8)
		{
			bool bSea = false;
			for (int32 K = 0; K < 25 && !bSea; ++K) { const float A = X + K % 5 * 2, B = Y + K / 5 * 2; bSea = L.natural(A, B) < .3f && L.abyss(A, B) < 0; }
			if (bSea) Quad(Water, X, Y, X + 8, Y + 8, 0, Sea);
		}
	// To the horizon in the south and in the east of the drawing.
	auto Wide = [&](float X0, float Y0, float X1, float Y1) { const Point P = L.out(Folk::Ortak, X0, Y0), Q = L.out(Folk::Ortak, X1, Y1); Quad(Water, FMath::Min(P[0], Q[0]), FMath::Min(P[1], Q[1]), FMath::Max(P[0], Q[0]), FMath::Max(P[1], Q[1]), 0, Sea); };
	for (int32 X = -1000; X < 1100; X += 60) for (int32 Y = To; Y < 1200; Y += Y < To + 120 ? 60 : 760) Wide(X, Y, X + 60, Y < To + 120 ? Y + 60 : 1200);
	Wide(To, 76, 1100, To);
	for (const Pool& P : L.pools) Disc(Water, P.x, P.y, P.r + .9f, P.z, FColor(P.folk == Folk::Kor ? 255 : 0, P.folk == Folk::Akar ? 255 : 0, 0, 255), .7f);
	Put(0, Water, TEXT("Water")); Mesh->ClearMeshSection(4);

	const Point A0 = L.out(Folk::Esin, 84, From), A1 = L.out(Folk::Esin, To, 76);
	for (float Y = FMath::Min(A0[1], A1[1]); Y < FMath::Max(A0[1], A1[1]); Y += 4)
		for (float X = FMath::Min(A0[0], A1[0]); X < FMath::Max(A0[0], A1[0]); X += 4)
			if (FMath::Max(FMath::Max3(L.abyss(X, Y), L.abyss(X + 4, Y), L.abyss(X, Y + 4)), FMath::Max(L.abyss(X + 4, Y + 4), L.abyss(X + 2, Y + 2))) > -1) Quad(Cloud, X, Y, X + 4, Y + 4, Clouds, [](float, float) { return FColor::White; });
	Put(1, Cloud, TEXT("Clouds"));

	// The lake in the crater, and one thin thread that runs out where the rim is open.
	const Terraces& Kor = L.plan.terraces[0];
	const Point Mountain = L.mountain();
	const float Vx = Mountain[0], Vy = Mountain[1];
	float Bowl = L.natural(Vx, Vy);
	for (float A = 0; A < 6.28f; A += .2f) Bowl = FMath::Min(Bowl, L.natural(Vx + FMath::Cos(A) * 4.4f, Vy + FMath::Sin(A) * 4.4f));
	Disc(Lava, Vx, Vy, 4.4f, Bowl + .4f, FColor::White);
	std::vector<std::array<float, 2>> Way;
	for (float R = 3; R < 21; R += .5f) { const float A = L.plan.rim + .10f * FMath::Sin(R * .55f) * FMath::Min(1.f, R / 12); Way.push_back(L.out(Folk::Kor, Kor.x + FMath::Cos(A) * R, Kor.y + FMath::Sin(A) * R)); }
	// It fills up what lies below a ledge, so that it falls and does not climb down stairs.
	Band(Lava, Way, .42f, .5f, FColor(255, 0, 0), [&](float X, float Y)
	{
		const FVector2f Down = FVector2f(X - Vx, Y - Vy).GetSafeNormal();
		float Mean = 0;
		for (int32 K = -3; K <= 3; ++K) Mean += Wild(X + Down.X * K * .5f, Y + Down.Y * K * .5f) / 7;
		return FMath::Max(Mean, Wild(X, Y));
	});
	Put(2, Lava, TEXT("Lava"));
	Streams();
}
void ANefesWater::Springs(size_t From)
{
	FPart Water; const std::vector<Pool>& All = UNefesTown::Get(this)->Town.land.pools;
	for (size_t K = From; K < All.size(); ++K) Disc(Water, All[K].x, All[K].y, All[K].r + .9f, All[K].z, FColor(0, 255, 0, 255), .7f);
	Put(4, Water, TEXT("Water"));
}
void ANefesWater::Streams()
{
	const Town& W = UNefesTown::Get(this)->Town;
	Awake = W.source;
	FPart P;
	// The river comes over the edge.
	std::vector<Point> Fall;
	for (float Y : { -60.f, -30.f, -12.f, -9.4f, -8.4f, -5.f, -2.5f }) Fall.push_back(W.land.course(Y));
	Band(P, Fall, 2.1f * W.land.plan.wide, .3f, FColor(0, 0, 0), [&](float X, float Y) { return FMath::Max(W.land.natural(X, Y), 0.f); });
	for (const Stream& S : W.land.streams) if (Awake[size_t(S.folk)]) Band(P, S.line, S.width, .1f, FColor(S.folk == Folk::Kor ? 255 : 0, 0, 0), [&](float X, float Y) { return Floor->Height(X, Y); });
	Put(3, P, TEXT("Stream"));
}
void ANefesWater::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Floor && Awake != UNefesTown::Get(this)->Town.source) Streams();
}
