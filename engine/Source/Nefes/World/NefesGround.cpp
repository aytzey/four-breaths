#include "World/NefesGround.h"
#include "Async/ParallelFor.h"
#include "Engine/Texture2D.h"
#include "Game/NefesTown.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "RenderingThread.h"
#include "World/NefesWater.h"

using namespace nefes;
namespace
{
constexpr int32 N = MapSize, Out = 32, DeepSide = (N + 2 * Out) * 4, FarSide = 256;
constexpr float FarFrom = -192, FarWide = 512;
enum { Yosun, Bazalt, Asi, Solgun, Buz, Kum, Tas, Yol, Kinds, Orman = Tas };      // after grass, as in NefesGround (Valley.ush); beyond the map nobody lays stones, there it is wood
enum { WKaya, WBazalt, WBuz, WAsi, WSolgun, Walls };
using FMix = TStaticArray<float, Kinds>;

float Soft(float From, float To, float X) { return FMath::SmoothStep(0.f, 1.f, FMath::Clamp((X - From) / (To - From), 0.f, 1.f)); }

FMix MixOf(nefes::Ground G, Folk F)
{
	FMix M(InPlace, 0.f);
	switch (G)
	{
	case Ground::Kum: M[Kum] = 1; break;
	case Ground::Bazalt: M[Bazalt] = .7f; M[Yosun] = .3f; break;
	case Ground::Lav: M[Bazalt] = 1; break;
	case Ground::Buz: M[Buz] = 1; break;
	case Ground::Asi: M[Asi] = 1; break;
	case Ground::Solgun: M[Solgun] = .8f; break;
	case Ground::Kaya: M[F == Folk::Kor ? Bazalt : F == Folk::Akar ? Buz : F == Folk::Kaya ? Asi : F == Folk::Esin ? Solgun : Yosun] = F == Folk::Ortak ? .2f : .7f; break;
	default: if (F == Folk::Kor) M[Yosun] = .8f; else if (F == Folk::Esin) M[Solgun] = .35f; else if (F == Folk::Akar) M[Buz] = .3f; break;
	}
	return M;
}
/** How bare the volcano is here, 0 to 1. */
float AshAt(Point Mountain, float X, float Y, float Rough) { return Soft(27, 17, FVector2f(X - Mountain[0], Y - Mountain[1]).Size() + Rough * 3); }
struct FPart
{
	TArray<FVector> V, Up; TArray<int32> I; TArray<FColor> C; TArray<FVector2D> U; TMap<int32, int32> Known;
};
void Put(UProceduralMeshComponent* M, int32 Section, const FPart& P, UMaterialInterface* Paint)
{
	if (P.I.IsEmpty()) { M->ClearMeshSection(Section); return; }
	M->CreateMeshSection(Section, P.V, P.I, P.Up, P.U, P.C, TArray<FProcMeshTangent>(), false);
	M->SetMaterial(Section, Paint);
}
/** Soft patches of lighter, darker, warmer and cooler ground, some metres wide; .5 changes nothing. */
FColor Tint(float X, float Y, float Open)
{
	const float V = .5f + noise(X / 9, Y / 9, 201) * .12f + noise(X / 3.3f, Y / 3.3f, 202) * .05f, W = noise(X / 14, Y / 14, 203) * .12f;
	auto Byte = [](float F) { return uint8(FMath::Clamp(F, 0.f, 1.f) * 255); };
	return FColor(Byte(V * (1 + W)), Byte(V), Byte(V * (1 - W)), Byte(Open));
}
}

ANefesGround::ANefesGround()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
}
UTexture2D* ANefesGround::NewTexture(int32 Size, EPixelFormat Format)
{
	UTexture2D* T = UTexture2D::CreateTransient(Size, Size, Format);
	T->SRGB = false; T->Filter = TF_Bilinear; T->AddressX = T->AddressY = TA_Clamp; T->NeverStream = true;
	T->UpdateResource();
	return T;
}
template <class T> void ANefesGround::Send(UTexture2D* Texture, const FIntRect& Part, const TArray<T>& All, int32 Size)
{
	const int32 W = Part.Width(), H = Part.Height();
	if (W <= 0 || H <= 0) return;
	T* Copy = new T[size_t(W) * H];
	for (int32 Y = 0; Y < H; ++Y) FMemory::Memcpy(Copy + Y * W, &All[(Part.Min.Y + Y) * Size + Part.Min.X], W * sizeof(T));
	FUpdateTextureRegion2D* R = new FUpdateTextureRegion2D(Part.Min.X, Part.Min.Y, 0, 0, W, H);
	Texture->UpdateTextureRegions(0, 1, R, W * sizeof(T), sizeof(T), reinterpret_cast<uint8*>(Copy), [](uint8* Data, const FUpdateTextureRegion2D* Regions) { delete[] reinterpret_cast<T*>(Data); delete Regions; });
}
float ANefesGround::Height(float X, float Y) const
{
	const float U = FMath::Clamp(X * Fine, 0.f, Side - 1.001f), V = FMath::Clamp(Y * Fine, 0.f, Side - 1.001f);
	const int32 I = int32(U), J = int32(V);
	return FMath::BiLerp(At(I, J), At(I + 1, J), At(I, J + 1), At(I + 1, J + 1), U - I, V - J);
}
UMaterialInterface* ANefesGround::RockPaint(int32 Of) const { return Rock[Of]; }
/** Of a square around a place, `Half` to its sides. */
int32 ANefesGround::WallOf(float X, float Y, float Half) const
{
	const Land& L = UNefesTown::Get(this)->Town.land;
	if (L.glacier(X, Y) > -1.2f - Half * 1.5f) return WBuz;
	if (L.drawn(Folk::Ortak, X, Y)[1] < -5 && L.river(X, Y) < 13) return WKaya;
	static const int32 Of[] = { WBazalt, WBuz, WAsi, WSolgun, WKaya };
	return Of[int32(L.whose(X, Y))];
}
UMaterialInstanceDynamic* ANefesGround::Paint(const TCHAR* Name, int32 Wall, bool bFar)
{
	static const TCHAR* Files[] = { TEXT("duvar_kaya"), TEXT("duvar_bazalt"), TEXT("duvar_buz"), TEXT("duvar_asi"), TEXT("duvar_solgun") };
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Paint/%s"), Name)), this);
	M->SetTextureParameterValue("A", bFar ? FarA : A); M->SetTextureParameterValue("B", bFar ? FarB : B); M->SetTextureParameterValue("Field", Field); M->SetTextureParameterValue("Tone", Tone); M->SetTextureParameterValue("Signs", Signs);
	M->SetVectorParameterValue("Window", bFar ? FLinearColor(FarFrom, FarFrom, 1 / FarWide, .22f) : FLinearColor(0, 0, 1.f / N, 1));
	if (Wall == WBuz) M->SetScalarParameterValue("Snow", 1.1f);
	if (Wall >= 0) M->SetTextureParameterValue("Wall", LoadObject<UTexture>(nullptr, *FString::Printf(TEXT("/Game/Paint/%s"), Files[Wall])));
	return M;
}

/** Heights of the fine points of some tiles: the corners as the town has them, and between them the shape of the valley where nobody touched it. */
void ANefesGround::Level(const FIntRect& T)
{
	const Land& L = UNefesTown::Get(this)->Town.land;
	auto Touched = [&](int32 X, int32 Y) { return FMath::Abs(L.corner(X, Y) - WildCorner[Y * (N + 1) + X]) > .02f ? 0.f : 1.f; };
	for (int32 Y = T.Min.Y; Y < T.Max.Y; ++Y)
		for (int32 X = T.Min.X; X < T.Max.X; ++X)
		{
			const float A0 = L.corner(X, Y), B0 = L.corner(X + 1, Y), C0 = L.corner(X, Y + 1), D0 = L.corner(X + 1, Y + 1);
			const float *W = &WildCorner[Y * (N + 1) + X], A1 = W[0], B1 = W[1], C1 = W[N + 1], D1 = W[N + 2];
			const float A2 = Touched(X, Y), B2 = Touched(X + 1, Y), C2 = Touched(X, Y + 1), D2 = Touched(X + 1, Y + 1);
			float Off = 0;
			for (int32 J = 0; J <= Fine; ++J)
				for (int32 I = 0; I <= Fine; ++I)
				{
					const float U = float(I) / Fine, V = float(J) / Fine;
					const int32 K = (Y * Fine + J) * Side + X * Fine + I;
					const float Rest = (Wild[K] - FMath::BiLerp(A1, B1, C1, D1, U, V)) * FMath::BiLerp(A2, B2, C2, D2, U, V);
					Now[K] = FMath::BiLerp(A0, B0, C0, D0, U, V) + Rest;
					// What a flat fan over the tile would miss.
					const float Fan = FMath::Lerp((A0 + B0 + C0 + D0) / 4, FMath::BiLerp(A0, B0, C0, D0, U, V), FMath::Max(FMath::Abs(U - .5f), FMath::Abs(V - .5f)) * 2);
					Off = FMath::Max(Off, FMath::Abs(Now[K] - Fan));
				}
			bRough[Y * N + X] = Off > .07f;
		}
	// Where the lot next door lies higher, the corners between them are its corners: the ground must climb to them outside of the lower house and not through its floor.
	// The line between both lots sinks as well if the other house has a foot that reaches down there; only those of Akar have one.
	const Town& W = UNefesTown::Get(this)->Town;
	auto House = [&](int32 X, int32 Y) { return Land::inside(X, Y) && W.taken[Land::at(X, Y)] >= 0 ? W.building(W.taken[Land::at(X, Y)]) : nullptr; };
	for (int32 Y = FMath::Max(T.Min.Y - 1, 0); Y < FMath::Min(T.Max.Y + 1, N); ++Y)
		for (int32 X = FMath::Max(T.Min.X - 1, 0); X < FMath::Min(T.Max.X + 1, N); ++X)
		{
			const Building* Mine = House(X, Y);
			if (!Mine) continue;
			auto Stands = [&](int32 Dx, int32 Dy) { const Building* O = House(X + Dx, Y + Dy); return O && O != Mine && W.def(*O).folk != Folk::Akar; };
			bool bCut = false;
			for (int32 J = 0; J <= Fine; ++J)
				for (int32 I = 0; I <= Fine; ++I)
				{
					const int32 Dx = I == 0 ? -1 : I == Fine ? 1 : 0, Dy = J == 0 ? -1 : J == Fine ? 1 : 0;
					if ((Dx || Dy) && (Stands(Dx, 0) || Stands(0, Dy) || Stands(Dx, Dy))) continue;
					float& H = Now[(Y * Fine + J) * Side + X * Fine + I];
					if (H > Mine->height + .04f) H = Mine->height, bCut = true;
				}
			if (bCut) for (int32 K = 0; K < 9; ++K) { const int32 Px = X + K % 3 - 1, Py = Y + K / 3 - 1; if (Land::inside(Px, Py)) bRough[Py * N + Px] = true; }
		}
}
void ANefesGround::Shape(int32 Index)
{
	const int32 X0 = Index % Pieces * Piece, Y0 = Index / Pieces * Piece;
	FPart Parts[1 + Walls];
	auto Point = [&](FPart& P, int32 I, int32 J)
	{
		int32& K = P.Known.FindOrAdd(J * Side + I, -1);
		if (K >= 0) return K;
		const float H = At(I, J), X = float(I) / Fine, Y = float(J) / Fine;
		const float Dx = At(I + 1, J) - At(I - 1, J), Dy = At(I, J + 1) - At(I, J - 1);
		// How much of the sky is hidden by what stands higher around it.
		float Hidden = 0;
		for (int32 R = 0; R < 2; ++R)
			for (int32 D = 0; D < 8; ++D)
			{
				static const int32 Go[8][2] = { { 1, 0 }, { 1, 1 }, { 0, 1 }, { -1, 1 }, { -1, 0 }, { -1, -1 }, { 0, -1 }, { 1, -1 } };
				const int32 Q = R ? 7 : 2;
				Hidden += FMath::Clamp((At(I + Go[D][0] * Q, J + Go[D][1] * Q) - H) / (Q * (D & 1 ? .7f : .5f)) - .12f, 0.f, 1.3f);
			}
		K = P.V.Num();
		P.V.Add(UNefesTown::Place(X, Y, H)); P.Up.Add(FVector(Dy, -Dx, 1).GetSafeNormal()); P.C.Add(Tint(X, Y, 1 - .62f * FMath::Min(Hidden / 9, 1.f))); P.U.Add(FVector2D(X, Y));
		return K;
	};
	auto Tri = [&](FPart& P, FIntPoint S, FIntPoint Q, FIntPoint R) { P.I.Append({ Point(P, S.X, S.Y), Point(P, R.X, R.Y), Point(P, Q.X, Q.Y) }); };
	for (int32 Y = Y0; Y < Y0 + Piece; ++Y)
		for (int32 X = X0; X < X0 + Piece; ++X)
		{
			const int32 I = X * Fine, J = Y * Fine;
			if (At(I, J) < -7 && At(I + Fine, J + Fine) < -7 && At(I + Fine, J) < -7 && At(I, J + Fine) < -7) continue;       // deep under the clouds
			const float Steep = FMath::Max3(At(I, J), At(I + Fine, J), FMath::Max(At(I, J + Fine), At(I + Fine, J + Fine))) - FMath::Min3(At(I, J), At(I + Fine, J), FMath::Min(At(I, J + Fine), At(I + Fine, J + Fine)));
			FPart& P = Parts[Steep > (Rough(X, Y) ? .9f : 1.2f) ? 1 + WallOf(X + .5f, Y + .5f, .5f) : 0];
			if (Rough(X, Y))
			{
				for (int32 B1 = 0; B1 < Fine; ++B1)
					for (int32 A1 = 0; A1 < Fine; ++A1)
					{
						const FIntPoint S(I + A1, J + B1), E = S + FIntPoint(1, 0), U = S + FIntPoint(0, 1), D = S + FIntPoint(1, 1);
						// The shorter of the two ridges folds along the cliff, not across it.
						if (FMath::Abs(At(S.X, S.Y) - At(D.X, D.Y)) < FMath::Abs(At(E.X, E.Y) - At(U.X, U.Y))) { Tri(P, S, E, D); Tri(P, S, D, U); } else { Tri(P, S, E, U); Tri(P, E, D, U); }
					}
				continue;
			}
			// A fan whose edges are as fine as the neighbour's.
			const FIntPoint Mid(I + Fine / 2, J + Fine / 2), C[5] = { { I, J }, { I + Fine, J }, { I + Fine, J + Fine }, { I, J + Fine }, { I, J } };
			static const FIntPoint Next[4] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
			for (int32 E = 0; E < 4; ++E)
			{
				const int32 Nx = X + Next[E].X, Ny = Y + Next[E].Y, Steps = Land::inside(Nx, Ny) && Rough(Nx, Ny) ? Fine : 1;
				for (int32 S = 0; S < Steps; ++S) Tri(P, Mid, C[E] + (C[E + 1] - C[E]) * S / Steps, C[E] + (C[E + 1] - C[E]) * (S + 1) / Steps);
			}
		}
	for (int32 K = 0; K <= Walls; ++K) Put(Meshes[Index], K, Parts[K], Paints[K == 0 ? (bHandPaint ? 1 : 0) : K + 1]);
}

/** Which kind of ground lies where, in small texels: borders are pushed about by noise so that no tile shows. */
void ANefesGround::Colour(FIntRect Part)
{
	const Town& W = UNefesTown::Get(this)->Town;
	Part.Clip(FIntRect(0, 0, Texels, Texels));
	const Point Mountain = W.land.mountain();
	auto Tile = [](int32 X, int32 Y) { return Land::at(FMath::Clamp(X, 0, N - 1), FMath::Clamp(Y, 0, N - 1)); };
	ParallelFor(Part.Height(), [&](int32 Row)
	{
		const int32 J = Part.Min.Y + Row;
		for (int32 I = Part.Min.X; I < Part.Max.X; ++I)
		{
			const float X = (I + .5f) / 8, Y = (J + .5f) / 8;
			auto Around = [&](float U, float V, auto&& Take) { U -= .5f; V -= .5f; const int32 A0 = FMath::FloorToInt(U), B0 = FMath::FloorToInt(V); const float F = Soft(0, 1, U - A0), G = Soft(0, 1, V - B0); Take(Tile(A0, B0), (1 - F) * (1 - G)); Take(Tile(A0 + 1, B0), F * (1 - G)); Take(Tile(A0, B0 + 1), (1 - F) * G); Take(Tile(A0 + 1, B0 + 1), F * G); };
			const float N1 = noise(X * 1.3f, Y * 1.3f, 211), N2 = noise(X * 1.3f, Y * 1.3f, 212), N3 = noise(X * 3.7f, Y * 3.7f, 213), N4 = noise(X * 3.7f, Y * 3.7f, 214);
			FMix M(InPlace, 0.f);
			Around(X + N1 * .8f + N3 * .3f, Y + N2 * .8f + N4 * .3f, [&](size_t T, float K) { const FMix Q = MixOf(W.land.ground[T], W.land.region[T]); for (int32 E = 0; E < Kinds; ++E) M[E] += Q[E] * K; });
			// Basalt shows its stones here and its moss there.
			const float Moss = Soft(-.25f, .35f, noise(X / 2.6f, Y / 2.6f, 215) + N3 * .2f), Dark = M[Bazalt] + M[Yosun];
			M[Yosun] = Dark * FMath::Lerp(M[Yosun] / FMath::Max(Dark, .01f), Moss, .7f); M[Bazalt] = Dark - M[Yosun];
			// Bare ash on the mountain.
			const float Ash = AshAt(Mountain, X, Y, N1);
			for (int32 E = 0; E < Kinds; ++E) M[E] *= 1 - Ash;
			M[Bazalt] += Ash;
			M[Solgun] *= .5f + .5f * Soft(-.35f, .3f, noise(X / 8, Y / 8, 216) + N3 * .15f);
			// A meadow is no carpet: pale dry grass here and there, and thin ways of worn earth that nobody laid.
			float Grass = 1;
			for (int32 E = 0; E < Kinds; ++E) Grass -= M[E];
			const float Dry = Grass * Soft(.15f, .55f, noise(X / 7, Y / 7, 217) + N3 * .12f) * .40f, Worn = (Grass - Dry) * Soft(.055f, .015f, FMath::Abs(noise(X / 13, Y / 13, 218) + N1 * .02f)) * Soft(-.05f, .2f, noise(X / 15, Y / 15, 219) + N3 * .1f) * .7f;
			M[Solgun] += Dry; M[Yol] += Worn;
			const float H = Height(X, Y);
			if (W.land.region[Tile(int32(X), int32(Y))] != Folk::Esin)
			{
				const float Shore = Soft(.95f, .42f, H + N1 * .22f);
				for (int32 E = 0; E < Kinds; ++E) M[E] *= 1 - Shore;
				// The shores of Akar are snow with some gravel in it.
				const float Snow = W.land.region[Tile(int32(X), int32(Y))] == Folk::Akar ? Shore * Soft(-.45f, .15f, noise(X / 4, Y / 4, 220) + N3 * .2f) : 0;
				M[Buz] += Snow; M[Kum] += Shore - Snow;
				// On slopes of Akar lies snow, on this side of the seam between ground and wall as on the other (Ever in the paint of the walls).
				if (W.land.region[Tile(int32(X), int32(Y))] == Folk::Akar)
				{
					const float Slope = Soft(.25f, .65f, FVector2f(Height(X + .5f, Y) - Height(X - .5f, Y), Height(X, Y + .5f) - Height(X, Y - .5f)).Size() + N3 * .12f);
					for (int32 E = 0; E < Kinds; ++E) M[E] *= 1 - Slope;
					M[Buz] += Slope;
				}
			}
			// Paths: the walked stones in the middle, trodden earth at their rim, the same earth around houses.
			float Stone = 0, Earth = 0, House = 0;
			Around(X + N3 * .10f + N1 * .06f, Y + N4 * .10f + N2 * .06f, [&](size_t T, float K) { Stone += W.path[T] == 2 ? K : 0; Earth += W.path[T] == 1 || (T < W.sown.size() && W.sown[T].tilled) ? K : 0; House += W.taken[T] >= 0 ? K : 0; });
			const float Way = Stone + Earth, Core = Soft(.40f, .60f, Way + N3 * .05f), Rim = FMath::Max(Soft(.10f, .5f, Way + N1 * .16f), Soft(.16f, .5f, House + N1 * .1f) * FMath::Lerp(.30f, .85f, Soft(-.30f, .20f, noise(X / 2.2f, Y / 2.2f, 224) + N3 * .25f)));      // grass comes up to the walls here and there
			for (int32 E = 0; E < Kinds; ++E) M[E] *= 1 - FMath::Max(Core, Rim);
			const float Laid = Core * Stone / FMath::Max(Way, .01f);
			M[Tas] = Laid; M[Yol] += FMath::Max(Core, Rim) - Laid;
			auto Byte = [](float F) { return uint8(FMath::Clamp(F, 0.f, 1.f) * 255); };
			InkA[J * Texels + I] = FColor(Byte(M[0]), Byte(M[1]), Byte(M[2]), Byte(M[3]));
			InkB[J * Texels + I] = FColor(Byte(M[4]), Byte(M[5]), Byte(M[6]), Byte(M[7]));
		}
	});
	Send(A, Part, InkA, Texels); Send(B, Part, InkB, Texels);
}
void ANefesGround::Depths(FIntRect T)
{
	const Land& L = UNefesTown::Get(this)->Town.land;
	FIntRect P((T.Min + FIntPoint(Out, Out)) * 4, (T.Max + FIntPoint(Out, Out)) * 4);
	P.Clip(FIntRect(0, 0, DeepSide, DeepSide));
	ParallelFor(P.Height(), [&](int32 Row)
	{
		for (int32 I = P.Min.X; I < P.Max.X; ++I)
		{
			const float X = (I + .5f) / 4 - Out, Y = (P.Min.Y + Row + .5f) / 4 - Out;
			Deep[(P.Min.Y + Row) * DeepSide + I] = X > 0 && Y > 0 && X < N && Y < N ? Height(X, Y) : L.natural(X, Y);
		}
	});
	Send(Heights, P, Deep, DeepSide);
}

/** The land outside of the map: squares that grow with the distance, each a fan with every corner of its neighbours on its edge. */
void ANefesGround::Around()
{
	const Land& L = UNefesTown::Get(this)->Town.land;
	const Point Mountain = L.mountain();
	auto Away = [](float X, float Y) { return FMath::Max3(-X, X - N, FMath::Max3(-Y, Y - N, 0.f)); };
	// The square that holds a point.
	auto Find = [&](float X, float Y)
	{
		float Ax = FarFrom, Ay = FarFrom, S = FarWide;
		for (;;)
		{
			const float Near = FMath::Max3(FMath::Max(-Ax - S, Ax - N), FMath::Max(-Ay - S, Ay - N), 0.f);
			const bool bCuts = Ax < N && Ay < N && Ax + S > 0 && Ay + S > 0 && S > .5f;
			const bool bRim = S <= 1 && S > .5f && Near < 40 && FMath::Abs(L.abyss(Ax + S / 2, Ay + S / 2)) < 2.2f;       // cliffs over the clouds are seen against the light
			const Point E = L.drawn(Folk::Esin, Ax + S / 2, Ay + S / 2);          // finer where the needles stand
			const bool bLeaf = bRim ? false : bCuts ? (Ax >= 0 && Ay >= 0 && Ax + S <= N && Ay + S <= N) : S <= FMath::Clamp(Near * (E[0] > 84 && E[1] < 76 ? .035f : .11f), 1.f, 32.f);
			if (bLeaf) return FVector(Ax, Ay, S);
			S /= 2;
			if (X >= Ax + S) Ax += S;
			if (Y >= Ay + S) Ay += S;
		}
	};
	// In nine fields like the sides of a die, the map in the middle: what is behind the eye is not drawn.
	FPart Parts[Fields][Walls];
	auto Field3 = [](float V) { return V < 0 ? 0 : V < N ? 1 : 2; };
	auto Point = [&](FPart& P, float X, float Y)
	{
		int32& K = P.Known.FindOrAdd(int32((X - FarFrom) * 4) * 4096 + int32((Y - FarFrom) * 4), -1);
		if (K >= 0) return K;
		const float D = FMath::Clamp(Away(X, Y) * .03f, .4f, 4.f), H = L.natural(X, Y), Dx = (L.natural(X + D, Y) - L.natural(X - D, Y)) / (4 * D), Dy = (L.natural(X, Y + D) - L.natural(X, Y - D)) / (4 * D);
		K = P.V.Num();
		P.V.Add(UNefesTown::Place(X, Y, H)); P.Up.Add(FVector(Dy, -Dx, 1).GetSafeNormal()); P.C.Add(Tint(X, Y, 1)); P.U.Add(FVector2D(X, Y));
		return K;
	};
	TArray<FVector> Open{ FVector(FarFrom, FarFrom, 0) };
	for (float Y = FarFrom; Y < FarFrom + FarWide;)
	{
		// Walk the squares in rows of the smallest: a square is taken when its own corner comes by.
		float Low = .5f;
		for (float X = FarFrom; X < FarFrom + FarWide;)
		{
			const FVector Q = Find(X, Y);
			const float S = Q.Z;
			X = Q.X + S;
			if (Q.Y != Y || (Q.X >= 0 && Q.Y >= 0 && Q.X < N && Q.Y < N)) continue;
			if (FMath::Max(FMath::Max3(L.natural(Q.X, Q.Y), L.natural(Q.X + S, Q.Y), L.natural(Q.X, Q.Y + S)), FMath::Max(L.natural(Q.X + S, Q.Y + S), L.natural(Q.X + S / 2, Q.Y + S / 2))) < -4.5f) continue;                                                                     // nobody sees the bottom of the sea
			FPart& P = Parts[Field3(Q.Y + S / 2) * 3 + Field3(Q.X + S / 2)][WallOf(Q.X + S / 2, Q.Y + S / 2, S / 2)];
			const int32 Mid = Point(P, Q.X + S / 2, Q.Y + S / 2);
			for (int32 E = 0; E < 4; ++E)
			{
				static const FVector2f From[4] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } }, Go[4] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } }, Side1[4] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
				FVector2f C(Q.X + From[E].X * S, Q.Y + From[E].Y * S);
				for (float Done = 0; Done < S;)
				{
					const FVector2f Probe = C + Go[E] * .01f + Side1[E] * .01f;
					float Step = S - Done;
					if (Probe.X > 0 && Probe.Y > 0 && Probe.X < N && Probe.Y < N) Step = Rough(int32(Probe.X), int32(Probe.Y)) ? 1.f / Fine : 1.f;
					else if (Probe.X > FarFrom && Probe.Y > FarFrom && Probe.X < FarFrom + FarWide && Probe.Y < FarFrom + FarWide) Step = FMath::Min(Step, float(Find(Probe.X, Probe.Y).Z));
					const FVector2f D = C + Go[E] * Step;
					P.I.Append({ Mid, Point(P, D.X, D.Y), Point(P, C.X, C.Y) });
					C = D; Done += Step;
				}
			}
		}
		Y += Low;
	}
	for (int32 K = 0; K < Walls; ++K)
	{
		UMaterialInterface* M = Paint(TEXT("Wall"), K, true);
		for (int32 F = 0; F < Fields; ++F) Put(Meshes[Pieces * Pieces + F], K, Parts[F][K], M);
	}

	TArray<float> Lie, Soft_; Lie.SetNum(FarSide * FarSide); Soft_.SetNum(FarSide * FarSide);
	TArray<FColor> Fa, Fb;
	Fa.SetNum(FarSide * FarSide); Fb.SetNum(FarSide * FarSide);
	for (int32 J = 0; J < FarSide; ++J)
		for (int32 I = 0; I < FarSide; ++I)
		{
			const float X = FarFrom + (I + .5f) * FarWide / FarSide, Y = FarFrom + (J + .5f) * FarWide / FarSide, H = L.natural(X, Y);
			Lie[J * FarSide + I] = FMath::Max(H, L.abyss(X, Y) > 0 ? ANefesWater::Clouds : 0.f);
			// At the edge of the map it goes on as it is inside.
			const float Beyond = Away(X, Y), Sway = FMath::Min(Beyond, 9.f);
			const Folk F = L.whose(X + noise(X / 9, Y / 9, 221) * Sway, Y + noise(X / 9, Y / 9, 222) * Sway);
			const float Bare = Soft(-.3f, .5f, noise(X / 12, Y / 12, 223));
			FMix Q = MixOf(Ground::Cimen, F);
			const FMix R = MixOf(F == Folk::Kor ? Ground::Bazalt : F == Folk::Kaya ? Ground::Asi : Ground::Solgun, F), Cold = MixOf(Ground::Buz, F);
			// Old woods cover the slopes and lie in patches at their feet; around the glacier there is snow.
			const float Rough = noise(X / 6, Y / 6, 227), Wood = F == Folk::Akar ? 0 : FMath::Max(Soft(15, 21, H + Rough * 5), Soft(.0f, .35f, noise(X / 17, Y / 17, 228) + Rough * .3f)) * (F == Folk::Kor ? .8f : 1) * Soft(3, 20, Beyond + Rough * 8);
			const float Snow = Soft(-20, 2, L.glacier(X, Y) + Rough * 6) * Soft(58, 74, L.drawn(Folk::Akar, X, Y)[1] + Rough * 6);
			for (int32 E = 0; E < Kinds; ++E) Q[E] = FMath::Lerp(FMath::Lerp(FMath::Lerp(Q[E], R[E], Bare), E == Orman ? 1.f : 0.f, Wood), Cold[E], Snow);
			// The first tiles outside mirror the last ones inside, so that no kind of ground ends in a straight line.
			if (Beyond < 14)
			{
				auto In = [](float V) { return FMath::Clamp(int32(V < 0 ? -V : V > N ? 2 * N - V : V), 0, N - 1); };
				const size_t T = Land::at(In(X + noise(X / 2, Y / 2, 229) * .8f), In(Y + noise(X / 2, Y / 2, 230) * .8f));
				if (L.ground[T] != Ground::Kum) { const FMix M = MixOf(L.ground[T], L.region[T]); const float K = Soft(12, 2, Beyond + Rough * 4); for (int32 E = 0; E < Kinds; ++E) Q[E] = FMath::Lerp(Q[E], M[E], K); }
			}
			const float Ash = F == Folk::Kor ? FMath::Max(AshAt(Mountain, X, Y, noise(X / 3, Y / 3, 225)), Soft(4, 16, H + noise(X / 8, Y / 8, 226) * 5) * .9f) : 0;
			for (int32 E = 0; E < Kinds; ++E) Q[E] = FMath::Lerp(Q[E], E == Bazalt ? 1.f : 0.f, Ash);
			if (H < .6f && F != Folk::Esin) { Q = FMix(InPlace, 0.f); Q[Kum] = 1; }
			if (const float Ice = Soft(-1.5f, 0, L.glacier(X, Y)); Ice > 0) for (int32 E = 0; E < Kinds; ++E) Q[E] = FMath::Lerp(Q[E], Cold[E], Ice);
			auto Byte = [](float V) { return uint8(FMath::Clamp(V, 0.f, 1.f) * 255); };
			Fa[J * FarSide + I] = FColor(Byte(Q[0]), Byte(Q[1]), Byte(Q[2]), Byte(Q[3])); Fb[J * FarSide + I] = FColor(Byte(Q[4]), Byte(Q[5]), Byte(Q[6]), Byte(Q[7]));
		}
	// Three soft rounds, each the mean of five by five.
	auto On = [](int32 K) { return FMath::Clamp(K, 0, FarSide - 1); };
	for (int32 Round = 0; Round < 3; ++Round)
	{
		for (int32 J = 0; J < FarSide; ++J) for (int32 I = 0; I < FarSide; ++I) { float S = 0; for (int32 K = 0; K < 25; ++K) S += Lie[On(J + K / 5 - 2) * FarSide + On(I + K % 5 - 2)]; Soft_[J * FarSide + I] = S / 25; }
		Swap(Lie, Soft_);
	}
	TArray<FFloat16> Mean; for (float V : Lie) Mean.Add(FFloat16(V));
	Send(Valley, FIntRect(0, 0, FarSide, FarSide), Mean, FarSide);
	Send(FarA, FIntRect(0, 0, FarSide, FarSide), Fa, FarSide); Send(FarB, FIntRect(0, 0, FarSide, FarSide), Fb, FarSide);
}

TArray<int32> ANefesGround::Refresh(bool bAll)
{
	const Town& W = UNefesTown::Get(this)->Town;
	const Land& L = W.land;
	TArray<int32> New;
	if (Meshes.IsEmpty())
	{
		A = NewTexture(Texels, PF_B8G8R8A8); B = NewTexture(Texels, PF_B8G8R8A8); FarA = NewTexture(FarSide, PF_B8G8R8A8); FarB = NewTexture(FarSide, PF_B8G8R8A8);
		Field = NewTexture(N, PF_B8G8R8A8); Heights = NewTexture(DeepSide, PF_R16F); Valley = NewTexture(FarSide, PF_R16F); Tone = NewTexture(N, PF_B8G8R8A8); Signs = NewTexture(N, PF_B8G8R8A8);
		InkA.SetNum(Texels * Texels); InkB.SetNum(Texels * Texels); Breaths.SetNum(N * N); Deep.SetNum(DeepSide * DeepSide);
		Wild.SetNum(Side * Side); Now.SetNum(Side * Side); WildCorner.SetNum((N + 1) * (N + 1)); bRough.SetNum(N * N);
		Paints.Add(Paint(TEXT("Ground"), -1, false)); Paints.Add(Paint(TEXT("GroundHand"), -1, false));
		for (int32 K = 0; K < Walls; ++K) Paints.Add(Paint(TEXT("Wall"), K, false));
		Rock = { Paint(TEXT("Wall"), WAsi, true), Paint(TEXT("Wall"), WSolgun, true) };
		for (int32 K = 0; K < Pieces * Pieces + Fields; ++K)
		{
			UProceduralMeshComponent* M = NewObject<UProceduralMeshComponent>(this);
			M->SetupAttachment(RootComponent);
			M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			M->RegisterComponent();
			Meshes.Add(M);
		}
		bAll = true;
	}
	if (bAll)
	{
		ParallelFor(Side, [&](int32 J) { for (int32 I = 0; I < Side; ++I) Wild[J * Side + I] = L.natural(float(I) / Fine, float(J) / Fine); });
		for (int32 Y = 0; Y <= N; ++Y) for (int32 X = 0; X <= N; ++X) WildCorner[Y * (N + 1) + X] = Wild[Y * Fine * Side + X * Fine];
		Level(FIntRect(0, 0, N, N));
		for (int32 K = 0; K < Pieces * Pieces; ++K) Shape(K), New.Add(K);
		Colour(FIntRect(0, 0, Texels, Texels));
		// Black slabs in Kor, pale ones in Akar and Esin, warm ones in Balkaya, grey ones in the middle: times a quarter of the two painted ways.
		static const FLinearColor Of[] = { FLinearColor(.40f, .44f, .66f), FLinearColor(.90f, 1.36f, 2.5f), FLinearColor(1.02f, .98f, .74f), FLinearColor(1.02f, 1.32f, 1.7f), FLinearColor(.90f, 1.02f, 1.16f) };
		TArray<FColor> Tones; for (int32 K = 0; K < N * N; ++K) Tones.Add((Of[int32(L.region[K])] / 4).QuantizeRound());
		Send(Tone, FIntRect(0, 0, N, N), Tones, N);
		Depths(FIntRect(-Out, -Out, N + Out, N + Out));
		Around();
	}
	else
	{
		TSet<int32> Bent, Dyed;
		FIntRect Wet(N, N, 0, 0);
		auto Mark = [](TSet<int32>& Set, int32 X, int32 Y, int32 R) { for (int32 J = FMath::Max(Y - R, 0) / Piece; J <= FMath::Min(Y + R, N - 1) / Piece; ++J) for (int32 I = FMath::Max(X - R, 0) / Piece; I <= FMath::Min(X + R, N - 1) / Piece; ++I) Set.Add(J * Pieces + I); };
		for (int32 Y = 0; Y <= N; ++Y) for (int32 X = 0; X <= N; ++X) if (L.corner(X, Y) != SeenHeight[Y * (N + 1) + X]) { Mark(Bent, X, Y, 3); Wet.Include(FIntPoint(X, Y)); }
		for (int32 K = 0; K < N * N; ++K) if (W.path[K] != SeenPath[K] || W.taken[K] != SeenTaken[K])
		{
			Mark(Dyed, K % N, K / N, 1);
			if (W.taken[K] != SeenTaken[K]) Mark(Bent, K % N, K / N, 1), Wet.Include(FIntPoint(K % N, K / N)), Wet.Include(FIntPoint(K % N + 1, K / N + 1));
		}
		if (!Bent.IsEmpty())
		{
			Level(FIntRect((Wet.Min - FIntPoint(1, 1)).ComponentMax(FIntPoint(0, 0)), (Wet.Max + FIntPoint(1, 1)).ComponentMin(FIntPoint(N, N))));
			for (int32 K : Bent) Shape(K);
			Depths(FIntRect(Wet.Min - FIntPoint(1, 1), Wet.Max + FIntPoint(1, 1)));
		}
		Dyed.Append(Bent);
		for (int32 K : Dyed) Colour(FIntRect(K % Pieces * Piece * 8, K / Pieces * Piece * 8, (K % Pieces + 1) * Piece * 8, (K / Pieces + 1) * Piece * 8)), New.Add(K);
	}
	// The mean of five by five tiles, so that no border of tiles shows.
	for (int32 K = 0; K < N * N; ++K)
	{
		float E[4] = {};
		for (int32 T = 0; T < 25; ++T) { const Breath& One = W.breath[Land::at(FMath::Clamp(K % N + T % 5 - 2, 0, N - 1), FMath::Clamp(K / N + T / 5 - 2, 0, N - 1))]; for (int32 C = 0; C < 4; ++C) E[C] += One[C] / 25; }
		auto Byte = [&](int32 C) { return uint8(FMath::Clamp(E[C] * 51, 0.f, 255.f)); };
		Breaths[K] = FColor(Byte(0), Byte(1), Byte(2), Byte(3));
	}
	Send(Field, FIntRect(0, 0, N, N), Breaths, N);
	SeenHeight = L.height; SeenPath = W.path; SeenTaken = W.taken;
	return New;
}
/** The fields of the core as one small picture, once a second. While the core lays no snow the season does (NefesSky). */
void ANefesGround::Sign()
{
	const Town& W = UNefesTown::Get(this)->Town; const nefes::Fields& F = W.fields; const size_t All = size_t(N) * N;
	if (F.damp.size() < All) return;
	const bool bLie = W.land.lie.strength.size() >= All;
	TArray<FVector4f> Own; Own.SetNumUninitialized(N * N);
	for (size_t K = 0; K < All; ++K)
	{
		const Ground G = W.land.ground[K];
		// Only what was taken from the soil shows, not that it was always poor; water never had any. Snow does not lie in houses.
		const float Had = G == Ground::Cimen || G == Ground::Solgun || G == Ground::Asi || G == Ground::Bazalt ? FMath::Min(.5f, bLie ? W.land.lie.strength[K] : .5f) : 0;
		Own[K] = FVector4f(F.damp[K], FMath::Max(F.foul[K], FMath::Clamp((Had - F.strength[K]) * 2.2f, 0.f, 1.f)), W.taken[K] >= 0 ? 0 : FMath::Sqrt(FMath::Clamp(F.snow[K], 0.f, 1.f)), F.smoke[K]);
	}
	TArray<FColor> Ink; Ink.SetNumUninitialized(N * N);
	for (int32 K = 0; K < N * N; ++K)
	{
		FVector4f E(0, 0, 0, 0);
		for (int32 T = 0; T < 9; ++T) E += Own[Land::at(FMath::Clamp(K % N + T % 3 - 1, 0, N - 1), FMath::Clamp(K / N + T / 3 - 1, 0, N - 1))] / 9;
		auto Byte = [](float V) { return uint8(FMath::Clamp(V, 0.f, 1.f) * 255); };
		Ink[K] = FColor(Byte(E.X), Byte(E.Y), Byte(FMath::Min(E.Z, Own[K].Z * 1.5f)), Byte(E.W));
	}
	Send(Signs, FIntRect(0, 0, N, N), Ink, N);
	// Earth that was turned over, two pieces at a time.
	if (W.sown.size() < All) return;
	SeenTilled.resize(All); TSet<int32> Turned;
	for (size_t K = 0; K < All; ++K) if (SeenTilled[K] != uint8_t(W.sown[K].tilled))
	{
		const int32 X = int32(K) % N, Y = int32(K) / N, In = Y / Piece * Pieces + X / Piece;
		if (!Turned.Contains(In) && Turned.Num() > 1) continue;
		Turned.Add(In); SeenTilled[K] = W.sown[K].tilled;
	}
	for (int32 K : Turned) Colour(FIntRect(K % Pieces * Piece * 8 - 12, K / Pieces * Piece * 8 - 12, (K % Pieces + 1) * Piece * 8 + 12, (K / Pieces + 1) * Piece * 8 + 12));
}
void ANefesGround::Tick(float Dt)
{
	Super::Tick(Dt);
	if (const double Clock = FPlatformTime::Seconds(); Clock > NextSign && !Meshes.IsEmpty()) NextSign = Clock + 1, Sign();
	// The breath is in a paint of its own: nobody pays for it while it is not asked for.
	const UNefesTown* T = UNefesTown::Get(this);
	const bool bWant = T->bBreathView;
	if (bWant == bHandPaint || Meshes.IsEmpty()) return;
	bHandPaint = bWant;
	for (int32 K = 0; K < Pieces * Pieces; ++K) if (Meshes[K]->GetNumSections() > 0) Meshes[K]->SetMaterial(0, Paints[bWant ? 1 : 0]);
}
