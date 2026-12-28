#include "Life/NefesGoods.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "Game/NefesTown.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Life/NefesGlow.h"
#include "Life/NefesHouses.h"
#include "Life/NefesMesh.h"
#include "Life/NefesSparks.h"
#include "World/NefesPlants.h"

static FLinearColor Dye(uint32 C) { return FLinearColor(FColor(C >> 16 & 255, C >> 8 & 255, C & 255)); }
static const FLinearColor Wood = FLinearColor(FColor(104, 70, 42)), Dark_ = FLinearColor(FColor(58, 44, 40));

/** Which of the shapes below a blueprint has, and how it is shown. Unknown ones are a small chest. */
struct FWear { const char* Blueprint; const TCHAR* Shape; enum EHow { Stands, Hangs, Flies } How; };
static const FWear Wears[] = {
	{ "fener", TEXT("fener"), FWear::Hangs }, { "ruzgar_cani", TEXT("can"), FWear::Hangs }, { "yel_dili", TEXT("can"), FWear::Hangs }, { "ucurtma", TEXT("ucurtma"), FWear::Flies },
	{ "kaftan", TEXT("bez"), FWear::Hangs }, { "hali", TEXT("bez"), FWear::Hangs }, { "yelken", TEXT("bez"), FWear::Hangs }, { "semsiye", TEXT("semsiye"), FWear::Stands },
	{ "davul", TEXT("davul"), FWear::Stands }, { "caydanlik", TEXT("caydanlik"), FWear::Stands }, { "cay", TEXT("caydanlik"), FWear::Stands }, { "cay_takimi", TEXT("caydanlik"), FWear::Stands },
	{ "kup", TEXT("kup"), FWear::Stands }, { "corba", TEXT("canak"), FWear::Stands }, { "serbet", TEXT("canak"), FWear::Stands }, { "somun", TEXT("canak"), FWear::Stands }, { "merhem", TEXT("canak"), FWear::Stands }, { "dort_nefes_canagi", TEXT("canak"), FWear::Stands },
	{ "tutsu_cubugu", TEXT("buhurdan"), FWear::Stands }, { "buhurdan", TEXT("buhurdan"), FWear::Stands }, { "ayna", TEXT("levha"), FWear::Stands }, { "karo", TEXT("levha"), FWear::Stands }, { "tas_oyunu", TEXT("levha"), FWear::Stands }, { "maske", TEXT("levha"), FWear::Stands }, { "kolye", TEXT("levha"), FWear::Stands },
	{ "kayik_maketi", TEXT("kayik"), FWear::Stands }, { "kaval", TEXT("saz"), FWear::Stands }, { "saz", TEXT("saz"), FWear::Stands },
	{ "kor_yuregi", TEXT("yurek"), FWear::Stands }, { "gelgit_incisi", TEXT("yurek"), FWear::Stands }, { "kok_tasi", TEXT("yurek"), FWear::Stands }, { "sifa_tasi", TEXT("yurek"), FWear::Stands } };

/** In cm, larger than in life: they have to be known from above. White takes the colour of the thing, alpha 0 stays. */
static FNefesShape Shape(const FString& Name)
{
	FNefesShape S;
	using P = FVector2f; using V = FVector3f;
	const FColor W = FColor::White, Woody(104, 70, 42, 0), Black(52, 40, 38, 0), Gold(214, 150, 60, 0), Paper(238, 222, 190, 0), Red(178, 44, 34, 0);
	if (Name == TEXT("fener"))
	{
		S.Wheel({ P(0, -86), P(19, -84), P(33, -70), P(38, -50), P(33, -30), P(19, -16) }, 10, W);
		S.Wheel({ P(21, -17), P(16, -8), P(0, -6) }, 10, Black); S.Wheel({ P(0, -92), P(16, -92), P(20, -84) }, 10, Black);
		S.Wheel({ P(0, -124), P(6, -122), P(3, -100), P(1, -92) }, 6, Red); S.Box(V(0, 0, -3), V(2, 2, 8), Black);
	}
	else if (Name == TEXT("can"))
	{
		S.Wheel({ P(24, -44), P(20, -36), P(17, -16), P(9, -6), P(0, -4) }, 12, W);
		for (int32 I = 0; I < 5; ++I) { const float A = I * 1.2566f; S.Box(V(FMath::Cos(A) * 17, FMath::Sin(A) * 17, -64 - (I * 7 % 5) * 5), V(4.5f, 4.5f, 40 + (I * 7 % 5) * 10), W); }
		S.Box(V(0, 0, -76), V(1.5f, 1.5f, 70), Black); S.Box(V(0, 0, -124), V(2, 20, 30), Paper);
	}
	else if (Name == TEXT("ucurtma"))
	{
		// It leans against the wind; the string holds it at 0.
		S.Face({ V(-10, 0, 60), V(0, -78, 6), V(26, 0, -96) }, W); S.Face({ V(-10, 0, 60), V(26, 0, -96), V(0, 78, 6) }, W);
		S.Face({ V(-13, 0, 40), V(-9, -30, 8), V(4, 0, -30) }, Paper); S.Face({ V(-13, 0, 40), V(4, 0, -30), V(-9, 30, 8) }, Paper);
		for (int32 I = 0; I < 7; ++I) S.Box(V(30, 0, -116 - I * 26), V(2, 22 - I, 12), I & 1 ? Paper : Red);
	}
	else if (Name == TEXT("bez"))
	{
		S.Box(V(0, 0, -2), V(6, 118, 6), Woody); S.Box(V(0, 0, -64), V(3, 100, 118), W); S.Box(V(0, 0, -116), V(3.6f, 101, 14), Paper); S.Box(V(0, 0, -14), V(3.6f, 101, 10), Gold);
	}
	else if (Name == TEXT("camasir")) S.Box(V(0, 0, -44), V(3, 74, 88), W);
	else if (Name == TEXT("semsiye"))
	{
		S.Box(V(0, 0, 70), V(5, 5, 150), Woody); S.Wheel({ P(84, 104), P(50, 126), P(0, 146) }, 10, W); S.Wheel({ P(0, 138), P(50, 120), P(84, 102) }, 10, Paper); S.Wheel({ P(85, 101), P(86, 106), P(82, 107) }, 10, Red);
	}
	else if (Name == TEXT("davul"))
	{
		S.Wheel({ P(28, 6), P(39, 20), P(42, 38), P(39, 56), P(28, 70) }, 14, W); S.Wheel({ P(29, 68), P(30, 74), P(0, 75) }, 14, Paper);
		S.Wheel({ P(31, 5), P(33, 12), P(30, 14) }, 14, Black); S.Wheel({ P(33, 62), P(33, 69), P(29, 70) }, 14, Black); S.Box(V(-6, 0, 78), V(6, 52, 5), Woody);
	}
	else if (Name == TEXT("caydanlik"))
	{
		S.Wheel({ P(18, 0), P(34, 12), P(36, 26), P(26, 42), P(15, 46) }, 12, W); S.Wheel({ P(16, 45), P(12, 52), P(0, 54) }, 12, W); S.Wheel({ P(3, 53), P(6, 58), P(0, 62) }, 8, Gold);
		S.Face({ V(-6, 28, 16), V(6, 28, 16), V(4, 62, 44), V(-4, 62, 44) }, W); S.Face({ V(-4, 62, 44), V(4, 62, 44), V(6, 26, 34), V(-6, 26, 34) }, W); S.Face({ V(6, 28, 16), V(6, 26, 34), V(4, 62, 44) }, W); S.Face({ V(-6, 28, 16), V(-4, 62, 44), V(-6, 26, 34) }, W);
		S.Box(V(0, -26, 60), V(5, 5, 32), Woody); S.Box(V(0, 26, 60), V(5, 5, 32), Woody); S.Box(V(0, 0, 77), V(6, 58, 6), Woody);
	}
	else if (Name == TEXT("kup")) S.Wheel({ P(18, 0), P(38, 26), P(42, 50), P(32, 76), P(20, 86), P(25, 94), P(19, 95), P(14, 84), P(0, 82) }, 14, W);
	else if (Name == TEXT("canak")) { S.Wheel({ P(16, 0), P(17, 6), P(36, 22), P(40, 34), P(36, 34), P(31, 26) }, 14, W); S.Wheel({ P(33, 28), P(0, 31) }, 14, Gold); }
	else if (Name == TEXT("buhurdan"))
	{
		S.Wheel({ P(10, 12), P(28, 20), P(32, 34), P(27, 44), P(23, 44), P(20, 38), P(0, 38) }, 12, W);
		for (int32 I = 0; I < 3; ++I) { const float A = I * 2.094f; S.Box(V(FMath::Cos(A) * 18, FMath::Sin(A) * 18, 8), V(8, 8, 18), W); S.Box(V(FMath::Cos(A) * 5, FMath::Sin(A) * 5, 58), V(2.4f, 2.4f, 44), Red); }
	}
	else if (Name == TEXT("levha"))
	{
		// A disc on a small easel, turned to the south.
		for (int32 I = 0; I < 16; ++I) { const float A = I * UE_PI / 8, B = (I + 1) * UE_PI / 8; auto On = [](float W_, float R, float X) { return V(X, FMath::Cos(W_) * R, 52 + FMath::Sin(W_) * R); };
			S.Face({ On(A, 0, -9), On(B, 34, -9), On(A, 34, -9) }, W); S.Face({ On(A, 34, -10), On(B, 34, -10), On(B, 42, -8), On(A, 42, -8) }, Gold); S.Face({ On(A, 42, -8), On(B, 42, -8), On(B, 42, 0), On(A, 42, 0) }, Woody); S.Face({ On(A, 0, 0), On(A, 42, 0), On(B, 42, 0) }, Woody); }
		S.Box(V(6, -24, 24), V(6, 6, 50), Woody); S.Box(V(6, 24, 24), V(6, 6, 50), Woody);
	}
	else if (Name == TEXT("kayik"))
	{
		const V Bow(0, 70, 34), Stern(0, -66, 32), L(-24, 0, 24), R(24, 0, 24), K(0, 0, 2);
		S.Face({ L, K, Bow }, W); S.Face({ L, Stern, K }, W); S.Face({ R, Bow, K }, W); S.Face({ R, K, Stern }, W); S.Face({ L, Bow, R, Stern }, Woody);
		S.Box(V(0, 0, 60), V(4, 4, 84), Woody); S.Face({ V(2, 4, 34), V(12, 46, 40), V(2, 4, 98) }, Paper); S.Face({ V(-2, -4, 34), V(-2, -4, 90), V(12, -36, 40) }, Paper);
	}
	else if (Name == TEXT("saz"))
	{
		S.Wheel({ P(0, 0), P(22, 8), P(28, 24), P(20, 42), P(7, 58), P(0, 60) }, 10, W); S.Box(V(0, 0, 92), V(6, 8, 74), Woody); S.Box(V(0, 0, 130), V(5, 22, 10), Black); S.Box(V(-27, 0, 26), V(2, 12, 26), Paper);
	}
	else if (Name == TEXT("yurek"))
	{
		S.Wheel({ P(0, 22), P(22, 28), P(34, 46), P(34, 60), P(22, 78), P(0, 86) }, 7, W); S.Wheel({ P(26, 0), P(30, 8), P(18, 20), P(28, 34), P(24, 34), P(14, 22), P(0, 20) }, 7, Gold);
	}
	else if (Name == TEXT("sandik")) { S.Box(V(0, 0, 18), V(44, 62, 36), W); S.Box(V(0, 0, 40), V(48, 66, 9), W); S.Box(V(-24, 0, 32), V(3, 12, 14), Gold); }
	// What they stand on or hang from, and what a garland is made of.
	else if (Name == TEXT("masa")) { S.Box(V(0, 0, 40), V(64, 74, 8), Woody); S.Box(V(0, 0, 18), V(48, 56, 36), Black); }
	else if (Name == TEXT("aski")) { S.Box(V(0, 0, 106), V(9, 9, 212), Black); S.Box(V(-34, 0, 206), V(86, 8, 8), Black); S.Box(V(-14, 0, 186), V(6, 6, 40), Black); S.Box(V(0, 0, 4), V(34, 34, 10), FColor(110, 104, 100, 0)); }
	else if (Name == TEXT("lamba")) { S.Wheel({ P(0, -34), P(11, -32), P(17, -21), P(11, -10), P(0, -8) }, 7, W); S.Box(V(0, 0, -5), V(9, 9, 5), Black); S.Box(V(0, 0, -42), V(2, 2, 16), Red); }
	else S.Box(V(0, 0, .5f), V(1, 1, 1), W);                                                    // "cubuk": a stick or a string of any length
	return S;
}

void FNefesGoods::Begin(AActor* InOwner, FNefesSparks* InSparks, FNefesGlow* InGlow) { Owner = InOwner; Sparks = InSparks; Glow = InGlow; }
void FNefesGoods::Put(const TCHAR* Name, const FTransform& At, FLinearColor C, float Bright, float Hang)
{
	FThings& S = Into->FindOrAdd(Name);
	if (!S.M) S.M = NefesMesh::Many(Owner, Shape(Name).Done(TEXT("Thing"), 40), 5);
	S.At.Add(At);
	S.Numbers.Append({ C.R, C.G, C.B, Bright, Hang });
}
void FNefesGoods::Rope(const FVector& From, const FVector& To, float Thick, FLinearColor C)
{
	Put(TEXT("cubuk"), FTransform(FRotationMatrix::MakeFromZ(To - From).ToQuat(), From, FVector(Thick, Thick, FVector::Distance(From, To))), C, 0);
}
void FNefesGoods::Show(UNefesTown& T, const nefes::Building& B, const nefes::Item& I, float Dark)
{
	const nefes::BuildingDef& D = T.Town.def(B);
	const std::string& Id = T.Craft.blueprints[I.blueprint].id;
	const FWear* W = Algo::FindByPredicate(Wears, [&](const FWear& E) { return Id == E.Blueprint; });
	const TCHAR* Name = W ? W->Shape : TEXT("sandik");
	const FWear::EHow How = W ? W->How : FWear::Stands;
	// In front of it, at the corner; the great thing of a monument in the middle of its front, and larger.
	const bool bGreat = D.kind == "anit", bSmall = D.w == 1 && D.d == 1;
	const float Size = bGreat ? 1.9f : 1;
	const FVector Local = bGreat ? FVector(-D.d * 100 + 60, 0, 0) : bSmall ? FVector(-62, 62, 0) : FVector(-D.d * 100 + 40, D.w * 100 - 40, 0);
	const FTransform Spot(FRotator(0, B.turn * 90, 0), FNefesHouses::Spot(D, B.x, B.y, B.turn, B.height).TransformPosition(Local), FVector(Size));
	const FLinearColor C = Dye(I.color);
	const float Shine = I.light / 10 * (.12f + 2.4f * Dark);
	FVector Middle = Spot.TransformPosition(FVector(0, 0, 90));
	if (How == FWear::Hangs)
	{
		Put(TEXT("aski"), Spot, Wood, 0);
		Middle = Spot.TransformPosition(FVector(-58, 0, 202));
		Put(Name, FTransform(Spot.GetRotation(), Middle, FVector(Size)), C, Shine, 1);
		Middle.Z -= 50 * Size;
	}
	else if (How == FWear::Flies)
	{
		// High in the wind that comes from the north-west, on a string from the post.
		const float Now = Owner->GetWorld()->GetTimeSeconds() * .23f + B.id;
		const FVector Foot = Spot.TransformPosition(FVector(0, 0, 90)), Up = Foot + FVector(-420 + 130 * FMath::Sin(Now), 520 + 160 * FMath::Sin(Now * .7f + 1), 1250 + 110 * FMath::Sin(Now * 1.3f));
		Rope(Spot.GetLocation(), Foot, 7, Wood); Rope(Foot, Up, 1.6f, FLinearColor(.75f, .7f, .6f));
		Put(Name, FTransform(FRotator(0, 128, 0), Up, FVector(1.5f)), C, Shine, 2);
		Middle = Up;
	}
	else
	{
		Put(TEXT("masa"), Spot, Wood, 0);
		Put(Name, FTransform(Spot.GetRotation(), Spot.TransformPosition(FVector(0, 0, 44)), FVector(Size)), C, Shine);
	}
	if (Glow->bOpen && Shine > .05f) Glow->Add(Middle, 5 + I.light, FMath::Lerp(C, FLinearColor(1, .45f, .12f), .4f) * Shine * .8f);
	if (NextScent > 0) return;
	// What it gives off: scent as thin smoke, sound as a note now and then, a glint when it is a masterpiece.
	FSpark S; S.At = Middle + FVector(0, 0, 12 * Size);
	if (I.scent > 3 || Name == FString(TEXT("buhurdan"))) { S.Kind = ESpark::Smoke; S.Dye = FColor(226, 222, 232); S.Go = FVector3f(-6, 9, 42); S.Life = 4.2f; S.From = 9; S.To = 74; Sparks->Throw(S); }
	if (I.sound > 3 && FMath::FRand() < .16f) { S.Kind = ESpark::Note; S.Dye = FColor(255, 232, 170); S.Go = FVector3f(0, 0, 50); S.Life = 2.4f; S.From = 26; S.To = 38; Sparks->Throw(S); }
	if (I.quality >= 90 && FMath::FRand() < .3f) Sparks->Burst(Middle, FColor(255, 224, 150), 1, 40);
	if (I.light > 2) { S.Kind = ESpark::Lamp; S.At = Middle; S.Go = FVector3f(ForceInitToZero); S.Dye = FLinearColor(FMath::Lerp(C, FLinearColor(1, .45f, .12f), .5f)).ToFColor(true); S.Life = 1.4f; S.From = S.To = 90 + 46 * I.light; Sparks->Throw(S); }
}
/** A ring of poles around the hearth, and ropes full of small lanterns from one to the next. */
void FNefesGoods::Garlands(UNefesTown& T, float Dark)
{
	static const FLinearColor Dyes[] = { Dye(0xE8502E), Dye(0x3F7FE0), Dye(0x8CC63F), Dye(0xFFC94A) };
	const FVector2f Hearth(T.Town.land.hearthX + 2.5f, T.Town.land.hearthY + 2.5f);
	constexpr int32 Poles = 12;
	FVector Heads[Poles];
	for (int32 K = 0; K < Poles; ++K)
	{
		const float W = (K + .5f) * 2 * UE_PI / Poles;
		const FVector2f P = Hearth + FVector2f(FMath::Cos(W), FMath::Sin(W)) * 5.6f;
		Heads[K] = FVector::ZeroVector;
		if (T.Town.taken[nefes::Land::at(int32(P.X), int32(P.Y))] >= 0) continue;
		const FVector Foot = T.OnGround(P.X, P.Y);
		Heads[K] = Foot + FVector(0, 0, 400);
		Rope(Foot, Heads[K] + FVector(0, 0, 25), 13, Dye(0xB23A2A));
	}
	for (int32 K = 0; K < Poles; ++K)
	{
		const FVector From = Heads[K], To = Heads[(K + 1) % Poles];
		if (From.IsZero() || To.IsZero()) continue;
		FVector Last = From;
		for (int32 I = 1; I <= 7; ++I)
		{
			const float A = I / 7.f; const FVector Q = FMath::Lerp(From, To, A) - FVector(0, 0, 110 * 4 * A * (1 - A));
			Rope(Last, Q, 2.2f, Dark_); Last = Q;
			if (I < 7) Put(TEXT("lamba"), FTransform(FQuat::Identity, Q, FVector(1.4f)), Dyes[(I + K) % 4], .25f + 2.2f * Dark, 1);
			if (Glow->bOpen && I == 3) Glow->Add(Q, 9, Dyes[K % 4] * Dark * .55f);
		}
	}
}
/** Beside every second home that somebody lives in and that has two free tiles at its side hangs the washing, in the colours of its people; when it rains only the line is left. */
void FNefesGoods::Laundry(UNefesTown& T)
{
	const bool bWet = T.Rain > .4f || T.Snow > .4f;
	const int32 Now = T.Town.version * 2 + bWet;
	if (Washed == Now) return;
	Washed = Now;
	static const FLinearColor Dyes[5][2] = { { Dye(0x8E2A26), Dye(0xD9B27A) }, { Dye(0x34436E), Dye(0x9FB4D2) }, { Dye(0x5E7A3E), Dye(0xC79A52) }, { Dye(0xE0A040), Dye(0xB8543A) }, { Dye(0x7A8C84), Dye(0xB98F6A) } };
	static const FLinearColor Linen = Dye(0xE9E2D2);
	auto Free = [&](int32 X, int32 Y) { if (!nefes::Land::inside(X, Y)) return false; const size_t I = nefes::Land::at(X, Y); return T.Town.taken[I] < 0 && !T.Town.path[I] && !T.Town.land.wet(X, Y) && T.Town.land.steep(X, Y) < .5f; };
	for (auto& [Name, S] : Hung) S.At.Reset(), S.Numbers.Reset();
	Into = &Hung;
	TSet<FIntPoint> Used;
	Lanterns.Reset();
	const nefes::Json& Book = T.Defs.file("nokta");
	for (const nefes::Building& B : T.Town.buildings)
	{
		const nefes::BuildingDef& D = T.Town.def(B);
		if (B.built < 1) continue;
		for (const nefes::Json& J : Book[D.mesh]["stands"].list)
		{
			const FTransform Spot(FRotator(0, B.turn * 90, 0), FNefesHouses::Spot(D, B.x, B.y, B.turn, B.height).TransformPosition(FVector(J[0].num(), J[1].num(), J[2].num()) * 100));
			Put(TEXT("aski"), Spot, Wood, 0); Lanterns.Add(FTransform(Spot.GetRotation(), Spot.TransformPosition(FVector(-58, 0, 202))));
		}
		if (D.homes <= 0 || B.id % 2) continue;
		const int32 W = nefes::Town::width(D, B.turn), E = nefes::Town::depth(D, B.turn);
		for (int32 K = 0; K < 4; ++K)
		{
			// East, west, north, south of the house: the line runs along its wall, a tile away from it.
			const FIntPoint One = K == 0 ? FIntPoint(B.x + W, B.y) : K == 1 ? FIntPoint(B.x - 1, B.y) : K == 2 ? FIntPoint(B.x, B.y - 1) : FIntPoint(B.x, B.y + E), Two = One + (K < 2 ? FIntPoint(0, 1) : FIntPoint(1, 0));
			if (!Free(One.X, One.Y) || !Free(Two.X, Two.Y) || Used.Contains(One) || Used.Contains(Two)) continue;
			Used.Add(One); Used.Add(Two);
			const FVector2f A(One.X + .5f - (K < 2 ? 0 : .35f), One.Y + .5f - (K < 2 ? .35f : 0)), C = A + (K < 2 ? FVector2f(0, 1.7f) : FVector2f(1.7f, 0));
			const FVector Fa = T.OnGround(A.X, A.Y), Fc = T.OnGround(C.X, C.Y), Ha = Fa + FVector(0, 0, 215), Hc = Fc + FVector(0, 0, 215);
			Rope(Fa, Ha + FVector(0, 0, 8), 8, Wood); Rope(Fc, Hc + FVector(0, 0, 8), 8, Wood); Rope(Ha, Hc, 2, FLinearColor(.7f, .64f, .52f));
			const FQuat Along = FRotationMatrix::MakeFromYZ(Hc - Ha, FVector::UpVector).ToQuat();
			for (int32 I = 0; I < 4 && !bWet; ++I) { const int32 L = B.id * 7 + I * 3; if (L % 5) Put(TEXT("camasir"), FTransform(Along, FMath::Lerp(Ha, Hc, (I + .5f) / 4), FVector(1, .82f + .1f * (L % 4), .7f + .16f * (L % 3))), L % 3 ? Dyes[int32(D.folk)][L % 2] : Linen, 0, 1); }
			break;
		}
	}
	Into = &Shapes;
	for (auto& [Name, S] : Hung) NefesMesh::Set(S.M, S.At, S.Numbers);
}
/** Each land has its own air: embers over basalt, glitter over ice, pollen over the terraces, seeds in the wind, petals below camellias, leaves in autumn. Only where the eye is. */
void FNefesGoods::Air(UNefesTown& T)
{
	const APlayerController* C = Owner->GetWorld()->GetFirstPlayerController();
	if (!C || !C->PlayerCameraManager) return;
	const FVector Eye = C->PlayerCameraManager->GetCameraLocation(), Look = C->PlayerCameraManager->GetCameraRotation().Vector();
	const float Reach = Look.Z < -.1f ? FMath::Min(FMath::Max(Eye.Z, 100) / -Look.Z, 9000.) : 6000;
	const FVector2f Seen = UNefesTown::Tiles(Eye + Look * Reach);
	const float Wide = FMath::Clamp(Reach / 260, 5.f, 26.f);
	const nefes::Land& L = T.Town.land;
	const int32 Season = T.Town.season();
	auto Fall = [&](const FVector& At, ESpark Kind, FColor Dye) { FSpark S; S.Kind = Kind; S.At = At; S.Dye = Dye; S.Go = FVector3f(FMath::FRandRange(-70.f, -20.f), FMath::FRandRange(20.f, 80.f), FMath::FRandRange(-75.f, -45.f)); S.Life = FMath::Clamp((At.Z - 0) / 60, 3.f, 6.5f); S.From = S.To = FMath::FRandRange(15.f, 24.f); Sparks->Throw(S); };
	for (int32 Try = 0, Left = 3; Try < 40 && Left > 0 && L.plants.size(); ++Try)
	{
		const nefes::Plant& P = L.plants[FMath::RandHelper(L.plants.size())];
		if (P.gone || FMath::Abs(P.x - Seen.X) > Wide || FMath::Abs(P.y - Seen.Y) > Wide) continue;
		const FVector Crown = T.OnGround(P.x, P.y) + FVector(FMath::FRandRange(-160.f, 160.f), FMath::FRandRange(-160.f, 160.f), 330) * P.size;
		if (P.mesh == "doga_kamelya" && Season != 3) { Fall(Crown, ESpark::Petal, FColor(236, 96, 120)); --Left; }
		else if (Season == 0 && ANefesPlants::Blossoms(P)) { Fall(Crown, ESpark::Petal, FColor(250, 226, 232)); --Left; }
		else if (P.mesh == "doga_ginkgo") { Fall(Crown, ESpark::Leaf, FColor(246, 196, 50)); --Left; }
		else if (Season == 2 && (P.mesh == "doga_mese" || P.mesh == "doga_hus")) { Fall(Crown, ESpark::Leaf, FMath::RandBool() ? FColor(214, 108, 36) : FColor(232, 170, 48)); --Left; }
	}
	for (int32 I = 0; I < 3; ++I)
	{
		const FVector2f P = Seen + FVector2f(FMath::FRandRange(-Wide, Wide), FMath::FRandRange(-Wide, Wide));
		if (!nefes::Land::inside(P.X, P.Y)) continue;
		const size_t At = nefes::Land::at(P.X, P.Y);
		FSpark S; S.At = T.OnGround(P.X, P.Y) + FVector(0, 0, FMath::FRandRange(30.f, 260.f));
		if (L.ground[At] == nefes::Ground::Bazalt || L.ground[At] == nefes::Ground::Lav) { S.Kind = ESpark::Ember; S.Dye = FColor(255, 120, 44); S.Go = FVector3f(-14, 22, 90); S.Life = 4; S.From = 13; S.To = 4; }
		else if (L.ground[At] == nefes::Ground::Buz) { S.Kind = ESpark::Star; S.Dye = FColor(190, 226, 255); S.Life = 1.3f; S.From = 12; S.To = 17; S.Go = FVector3f(0, 0, -12); }
		else if (L.region[At] == nefes::Folk::Esin && Season != 3) { S.Kind = ESpark::Petal; S.Dye = FColor(250, 248, 238); S.Go = FVector3f(-60, 90, 12); S.Life = 6; S.From = S.To = 9; }
		else if (L.region[At] == nefes::Folk::Kaya && Season != 3) { S.Kind = ESpark::Ember; S.Dye = FColor(150, 140, 70); S.Go = FVector3f(-10, 14, 16); S.Life = 5; S.From = S.To = 6; }
		else continue;
		Sparks->Throw(S);
	}
}
void FNefesGoods::Tick(UNefesTown& T, float Dt)
{
	const float Dark = FNefesHouses::Dark(T.Town.hour());
	NextScent -= Dt;
	for (auto& [Name, S] : Shapes) S.At.Reset(), S.Numbers.Reset();
	for (const nefes::Building& B : T.Town.buildings) if (const nefes::Item* I = B.show >= 0 ? T.Town.item(B.show) : nullptr) Show(T, B, *I, Dark);
	if (NextScent <= 0) NextScent = .9f;
	if (!T.Town.festival.empty()) Garlands(T, Dark);
	Laundry(T);
	for (const FTransform& L : Lanterns) Put(TEXT("lamba"), L, FLinearColor(1, .54f, .10f), .1f + .8f * Dark, 1);
	for (auto& [Name, S] : Shapes) if (S.At.Num() || S.M->GetInstanceCount()) NefesMesh::Set(S.M, S.At, S.Numbers);
	if ((NextAir -= Dt) < 0) { NextAir = .3f; Air(T); }
	if (!T.Town.festival.empty() && Dark > .5f && (NextFire -= Dt) < 0)
	{
		NextFire = FMath::FRandRange(.5f, 2.2f);
		static const FColor Dyes[] = { FColor(255, 90, 50), FColor(80, 160, 255), FColor(150, 230, 90), FColor(255, 214, 90), FColor(255, 130, 190) };
		const float W = FMath::FRand() * 2 * UE_PI;
		Sparks->Firework(T.OnGround(T.Town.land.hearthX + 2.5f + FMath::Cos(W) * 13, T.Town.land.hearthY + 2.5f + FMath::Sin(W) * 13), Dyes[FMath::RandHelper(5)]);
	}
}
