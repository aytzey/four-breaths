#include "World/ValleyShape.h"
#include "Core/Land.h"
#include "Engine/StaticMesh.h"
#include "Life/NefesMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

void FValleyShape::Tri(const FVector3f (&V)[3], const FVector3f (&Up)[3], const FLinearColor (&Dye)[3], const FVector2f (&Uv)[3])
{
	for (int32 K = 0; K < 3; ++K) { P.Add(V[K]); N.Add(Up[K]); C.Add(FVector4f(Dye[K])); U.Add(Uv[K]); }
}
void FValleyShape::Flat(FVector3f A, FVector3f B, FVector3f D, FLinearColor Dye)
{
	const FVector3f Up = ((D - A) ^ (B - A)).GetSafeNormal();
	Tri({ A, B, D }, { Up, Up, Up }, { Dye, Dye, Dye }, { FVector2f(0, 0), FVector2f(1, 0), FVector2f(0, 1) });
}
void FValleyShape::Leaf(FVector3f At, FLinearColor Dye)
{
	const FVector2f Uv[4] = { { -1, -1 }, { -1, 1 }, { 1, -1 }, { 1, 1 } };
	const FVector3f Up(0, 0, 1);
	auto V = [&](int32 K) { return At + FVector3f(Uv[K].X, Uv[K].Y, 0) * .1f; };       // not all in one point, or the builder throws it away
	Tri({ V(0), V(1), V(2) }, { Up, Up, Up }, { Dye, Dye, Dye }, { Uv[0], Uv[1], Uv[2] }); Tri({ V(2), V(1), V(3) }, { Up, Up, Up }, { Dye, Dye, Dye }, { Uv[2], Uv[1], Uv[3] });
}
void FValleyShape::Box(FVector3f M, FVector3f H, FLinearColor Dye)
{
	for (int32 F = 0; F < 6; ++F)
	{
		const int32 X = F % 3, Y = (X + 1) % 3, Z = (X + 2) % 3;
		const float S = F < 3 ? 1 : -1;
		FVector3f V[4];
		for (int32 K = 0; K < 4; ++K) { V[K] = M; V[K][X] += S * H[X]; V[K][Y] += (K == 1 || K == 2 ? 1 : -1) * H[Y] * S; V[K][Z] += (K >= 2 ? 1 : -1) * H[Z]; }
		Flat(V[0], V[2], V[1], Dye); Flat(V[0], V[3], V[2], Dye);
	}
}
void FValleyShape::Stone(FVector3f Mid, FVector3f Half, FLinearColor Low, FLinearColor High, int32 Seed)
{
	auto On = [&](FVector3f D)
	{
		D.Normalize();
		const float Bump = 1 + .16f * (FMath::Sin(D.X * 5.1f + Seed) * FMath::Cos(D.Y * 4.7f + Seed * 1.7f) + .6f * FMath::Sin(D.Z * 7.3f + D.X * 3 + Seed * .6f));
		return Mid + D * Half * Bump;
	};
	auto Dye = [&](const FVector3f& V) { return FMath::Lerp(Low, High, FMath::SmoothStep(-.7f, .9f, (V.Z - Mid.Z) / Half.Z)); };
	TArray<FVector3f> T;
	const FVector3f E[6] = { { 1, 0, 0 }, { 0, 1, 0 }, { -1, 0, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
	for (int32 K = 0; K < 4; ++K) { T.Append({ E[K], E[4], E[(K + 1) & 3] }); T.Append({ E[(K + 1) & 3], E[5], E[K] }); }
	TArray<FVector3f> Q;
	for (int32 K = 0; K < T.Num(); K += 3) { const FVector3f A = T[K], B = T[K + 1], D = T[K + 2], X = (A + B).GetSafeNormal(), Y = (B + D).GetSafeNormal(), Z = (D + A).GetSafeNormal(); Q.Append({ A, X, Z, X, B, Y, Z, Y, D, X, Y, Z }); }
	for (int32 K = 0; K < Q.Num(); K += 3)
	{
		const FVector3f A = On(Q[K]), B = On(Q[K + 1]), D = On(Q[K + 2]);
		Flat(A, B, D, Dye((A + B + D) / 3));
	}
}
UStaticMesh* FValleyShape::Build(UMaterialInterface* Paint, float Room) const
{
	FMeshDescription D;
	FStaticMeshAttributes A(D);
	A.Register();
	const FPolygonGroupID G = D.CreatePolygonGroup();
	A.GetPolygonGroupMaterialSlotNames()[G] = "Paint";
	for (int32 K = 0; K < P.Num(); K += 3)
	{
		FVertexInstanceID V[3];
		for (int32 E = 0; E < 3; ++E)
		{
			const FVertexID O = D.CreateVertex();
			A.GetVertexPositions()[O] = P[K + E];
			V[E] = D.CreateVertexInstance(O);
			A.GetVertexInstanceNormals()[V[E]] = N[K + E].GetSafeNormal(); A.GetVertexInstanceColors()[V[E]] = C[K + E]; A.GetVertexInstanceUVs()[V[E]] = U[K + E];
		}
		D.CreatePolygon(G, { V[0], V[1], V[2] });
	}
	UStaticMesh* M = NewObject<UStaticMesh>();
	M->GetStaticMaterials().Add(FStaticMaterial(Paint, "Paint"));
	UStaticMesh::FBuildMeshDescriptionsParams Q;
	Q.bFastBuild = true; Q.bBuildSimpleCollision = false;
	M->BuildFromMeshDescriptions({ &D }, Q);
	if (Room > 0) { FBoxSphereBounds B = M->GetBounds(); M->SetExtendedBounds(B.ExpandBy(Room)); }
	return M;
}
UStaticMesh* FValleyShape::Crag(UMaterialInterface* Paint, int32 Seed)
{
	constexpr int32 Sides = 26, Rings = 13;
	auto Noise = [Seed](float A, float Z, float Often, uint32 Salt) { return nefes::noise(FMath::Cos(A) * Often + Z * 1.9f, FMath::Sin(A) * Often - Z * 1.3f, uint32(Seed) * 17 + Salt); };
	// Long clefts that go down from the top, and one shoulder that ends lower than the rest.
	auto Cleft = [&](float A, float Z) { return FMath::Pow(FMath::Max(0.f, FMath::Cos(A * (2 + Seed % 2) + Seed * 1.3f + Noise(A, Z, 1, 1) * 1.1f)), 9.f) * FMath::SmoothStep(.0f, .35f, Z); };
	auto On = [&](float A, float Z)
	{
		const float Shoulder = FMath::SmoothStep(.1f, .6f, FMath::Cos(A - Seed * 2.1f)) * FMath::SmoothStep(.56f, .63f, Z + Noise(A, 0, 1.6f, 2) * .06f) + .55f * FMath::SmoothStep(.2f, .6f, FMath::Cos(A - Seed * 2.1f - 2.6f)) * FMath::SmoothStep(.76f, .82f, Z + Noise(A, 0, 1.6f, 7) * .05f);
		const float R = (FMath::Lerp(1.22f, .94f, FMath::SmoothStep(0.f, .4f, Z)) - .10f * Z + Noise(A, Z * .5f, 1.5f, 3) * .26f + Noise(A, Z * 1.5f, 3.4f, 4) * .11f) * (1 - .30f * Cleft(A, Z)) * (1 - .34f * Shoulder);
		const float Rim = FMath::SmoothStep(.93f, 1.f, Z);
		return FVector3f(FMath::Cos(A) * R * (1 - .18f * Rim), FMath::Sin(A) * R * (1 - .18f * Rim), Z - Rim * .02f * (1 + Noise(A, 0, 1.2f, 5))) * 100;
	};
	FValleyShape S;
	const FVector2f O(0, 0);
	auto Dye = [&](float A, float Z) { return FLinearColor(.218f, .218f, .218f, (1 - .45f * Cleft(A, Z)) * FMath::Lerp(.75f, 1.f, Z)); };
	auto Up = [&](float A, float Z) { return ((On(A + .06f, Z) - On(A - .06f, Z)) ^ (On(A, Z + .02f) - On(A, Z - .02f))).GetSafeNormal(); };
	for (int32 J = 0; J < Rings; ++J)
		for (int32 I = 0; I < Sides; ++I)
		{
			const float A = 2 * PI * I / Sides, B = 2 * PI * (I + 1) / Sides, Lo = J / float(Rings), Hi = (J + 1) / float(Rings);
			S.Tri({ On(A, Lo), On(A, Hi), On(B, Lo) }, { Up(A, Lo), Up(A, Hi), Up(B, Lo) }, { Dye(A, Lo), Dye(A, Hi), Dye(B, Lo) }, { O, O, O });
			S.Tri({ On(B, Lo), On(A, Hi), On(B, Hi) }, { Up(B, Lo), Up(A, Hi), Up(B, Hi) }, { Dye(B, Lo), Dye(A, Hi), Dye(B, Hi) }, { O, O, O });
			if (J + 1 == Rings) S.Tri({ On(A, 1), FVector3f(0, 0, 100.5f), On(B, 1) }, { FVector3f(0, 0, 1), FVector3f(0, 0, 1), FVector3f(0, 0, 1) }, { Dye(0, 1), Dye(0, 1), Dye(0, 1) }, { O, O, O });
		}
	return S.Build(Paint);
}
UStaticMesh* FValleyShape::Plant(const FString& Name)
{
	if (UStaticMesh* M = NefesMesh::Find(Name)) return M;
	// What has no model yet borrows its brother's: the other stone of its kind, the bush for the fern.
	const bool bOne = Name.EndsWith(TEXT("1")), bTwo = Name.EndsWith(TEXT("2"));
	if (UStaticMesh* M = NefesMesh::Find(Name == TEXT("doga_egrelti") ? FString(TEXT("doga_cali")) : bOne ? Name.LeftChop(1) + TEXT("2") : Name.LeftChop(1) + TEXT("1"))) return M;
	FValleyShape S;
	if (bOne || bTwo)
	{
		const FLinearColor Of = Name.Contains(TEXT("_buz")) ? FLinearColor(.40f, .72f, .88f) : FLinearColor(.50f, .20f, .08f);
		S.Stone(FVector3f(0, 0, bOne ? 70 : 25), bOne ? FVector3f(95, 85, 120) : FVector3f(105, 80, 60), Of * .6f, Of * 1.15f, 3);
		S.Stone(FVector3f(90, 60, 10), FVector3f(60, 55, 45), Of * .6f, Of * 1.1f, 8);
	}
	else
	{
		const FLinearColor Low(.13f, .26f, .035f), Top = Name == TEXT("doga_cicek") ? FLinearColor(.95f, .85f, .55f) : FLinearColor(.36f, .50f, .08f);
		for (int32 K = 0; K < 9; ++K)
		{
			const float A = K * 2.4f, R = 12 + K * 6, H = 62 * (1 - K * .04f);
			const FVector3f O(FMath::Cos(A) * R, FMath::Sin(A) * R, -5), W(-FMath::Sin(A) * 9, FMath::Cos(A) * 9, 0), T = O * 1.7f + FVector3f(0, 0, H), Up(0, 0, 1);
			S.Tri({ O - W, T, O + W }, { Up, Up, Up }, { Low, Top, Low }, { FVector2f(0, 0), FVector2f(0, 1), FVector2f(0, 0) }); S.Tri({ O + W, T, O - W }, { Up, Up, Up }, { Low, Top, Low }, { FVector2f(0, 0), FVector2f(0, 1), FVector2f(0, 0) });
		}
	}
	return S.Build(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Plant")));
}
