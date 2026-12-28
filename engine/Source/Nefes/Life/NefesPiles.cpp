#include "Life/NefesPiles.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Game/NefesTown.h"
#include "HAL/IConsoleManager.h"
#include "Life/NefesHouses.h"
#include "Life/NefesMesh.h"
#include "World/ValleyShape.h"

static TAutoConsoleVariable<FString> Show(TEXT("nefes.Show"), TEXT(""), TEXT("<x> <y> <n> <model> ...: a heap of so many of each model of art/mesh beside each other, for looking at them; 1 is the bare model."));

FNefesPiles::FKind& FNefesPiles::Kind(const FString& Model)
{
	if (FKind* K = Kinds.Find(Model)) return *K;
	FKind& K = Kinds.Add(Model); K.M = NefesMesh::Many(Owner, Model, nefes::Folk::Ortak, K.Half * .02f);
	if (const UStaticMesh* Mesh = NefesMesh::Find(Model)) K.Half = Mesh->GetBoundingBox().GetExtent();
	return K;
}
/** So deep, metres, lies the snow that one sees there (NefesGround.cpp, Sign, and NefesSigns in Valley.ush, without its frayed edges). */
static float Deep(const nefes::Town& T, FVector2f At)
{
	auto Root = [&](int32 X, int32 Y) { const size_t I = nefes::Land::at(FMath::Clamp(X, 0, nefes::MapSize - 1), FMath::Clamp(Y, 0, nefes::MapSize - 1)); return I >= T.fields.snow.size() || T.taken[I] >= 0 ? 0.f : FMath::Sqrt(FMath::Clamp(T.fields.snow[I], 0.f, 1.f)); };
	const int32 X = FMath::FloorToInt(At.X - .5f), Y = FMath::FloorToInt(At.Y - .5f); return FMath::Square(FMath::BiLerp(Root(X, Y), Root(X + 1, Y), Root(X, Y + 1), Root(X + 1, Y + 1), At.X - .5f - X, At.Y - .5f - Y));
}
/** What lies outside never vanishes in the snow: it is lifted so far that the upper half of one of these shows; with a third white salt was lost in white snow. */
FTransform FNefesPiles::Lies(const UNefesTown& T, const FString& Model, FVector2f At, float Yaw)
{
	Snow = Deep(T.Town, At); return FTransform(FRotator(0, Yaw, 0), T.OnGround(At.X, At.Y) + FVector(0, 0, FMath::Max(0.f, Snow * 100 - Kind(Model).Half.Z)));
}
FVector2D FNefesPiles::Heap(const FString& Model, float N, const FTransform& At, float Lit)
{
	FKind& K = Kind(Model); const FVector H = K.Half; FVector2D Wide(H.X, H.Y);
	// shortcut: from eight on one piece stands for three, and forty-five are the most; a heap that has to tell more needs a model of a full stack.
	const int32 Pieces = N <= 0 ? 0 : FMath::Min(N <= 8 ? FMath::CeilToInt(N) : 8 + FMath::CeilToInt((N - 8) / 3), 45);
	auto Put = [&](float X, float Y, float Z, float Yaw, int32 I)
	{
		const float Luck = FMath::Frac(I * .618f + At.GetLocation().X * .0137f) - .5f;
		K.At.Add(FTransform(FRotator(0, Yaw + Luck * 9, 0), FVector(X, Y + Luck * 6, Z)) * At); K.Numbers.Append({ Lit, Luck + .5f, 0, 0, FMath::SmoothStep(0.f, .22f, Snow) }); Wide = FVector2D::Max(Wide, FVector2D(FMath::Abs(X) + H.X, FMath::Abs(Y) + H.Y));
	};
	const bool bRows = Model.EndsWith(TEXT("odun")) || Model.EndsWith(TEXT("tomruk")), bCross = Model.EndsWith(TEXT("tahta")) || Model.EndsWith(TEXT("tas")) || Model.EndsWith(TEXT("kil")) || Model.EndsWith(TEXT("celik")), bSacks = Model.EndsWith(TEXT("arpa")) || Model.EndsWith(TEXT("tohum")) || Model.EndsWith(TEXT("komur"));
	if (bRows)
	{	// Each layer lies in the hollows of the one below and is one shorter. Five beside each other are as wide as a tile: what is more lies in a second and a third row behind the first.
		const int32 Deep = FMath::Clamp(FMath::DivideAndRoundUp(Pieces, 15), 1, H.Y > 50 ? 2 : 3);
		for (int32 D = 0, I = 0; D < Deep; ++D)
		{
			const int32 Mine = (Pieces - I) / (Deep - D); int32 Low = 1; while (Low * (Low + 1) / 2 < Mine) ++Low;
			for (int32 J = 0, Layer = 0, In = 0; J < Mine; ++J, ++I)
			{
				const int32 Here = FMath::Max(Low - Layer, 1); Put((In - (Here - 1) * .5f) * H.X * 1.96f, (D - (Deep - 1) * .5f) * H.Y * 2.04f, Layer * H.Z * 1.72f, 0, I);
				if (++In == Here) In = 0, ++Layer;
			}
		}
	}
	else if (bCross)
	{	// Side by side as many as make a square, the next layer across.
		const int32 Side = FMath::Max(1, FMath::RoundToInt(H.Y / H.X));
		const int32 Beside = Side > 1 ? Side : 2, Stacks = FMath::Clamp(FMath::DivideAndRoundUp(Pieces, Beside * 4), 1, 3); const float Apart = FMath::Max(H.X * 2.03f * Beside, H.Y * 2) + 6;
		for (int32 I = 0; I < Pieces; ++I)
		{	// every stack gets its piece in turn, so that they grow together
			const int32 J = I / Stacks, Layer = J / Beside; const float X = (J % Beside - (Beside - 1) * .5f) * H.X * 2.03f, Off = (I % Stacks - (Stacks - 1) * .5f) * Apart;
			if (Layer & 1) Put(Off, X, Layer * H.Z * 1.96f, 90, I); else Put(X + Off, 0, Layer * H.Z * 1.96f, 0, I);
		}
	}
	else
	{	// Close together in the order of a honeycomb; sacks lie in a second layer from the eighth on.
		const float Step = FMath::Max(H.X, H.Y) * 2.02f; const int32 First = bSacks && Pieces > 9 ? FMath::DivideAndRoundUp(Pieces * 2, 3) : Pieces, Across = FMath::Max(1, FMath::CeilToInt(FMath::Sqrt(First * 1.3f)));
		for (int32 I = 0; I < Pieces; ++I)
		{
			const bool bUp = I >= First; const int32 J = bUp ? I - First : I, A = bUp ? FMath::Max(Across - 1, 1) : Across, Row = J / A, Lines = FMath::DivideAndRoundUp(bUp ? Pieces - First : First, A);
			Put((J % A - (A - 1) * .5f + (Row & 1 ? .25f : -.25f) * (First > 2)) * Step, (Row - (Lines - 1) * .5f) * Step * .87f, bUp ? H.Z * 1.55f : 0, I * 137.5f, I);
		}
	}
	return Wide;
}
/** One plant of a crop, a metre high when it is ripe, in shades of grey: its colour is the number of each copy. */
static UStaticMesh* Plant(const std::string& Crop)
{
	FValleyShape S; const FVector3f Up(0, 0, 1);
	auto Leaf = [&](FVector3f Foot, FVector3f Tip, float Wide, float Low, float High)
	{	// a leaf or a stalk of two bent triangles, seen from both sides
		const FVector3f D = (Tip - Foot).GetSafeNormal2D(), Q = FVector3f(-D.Y, D.X, 0) * Wide, M = Foot + (Tip - Foot) * FVector3f(.45f, .45f, .72f); const FLinearColor A(Low, Low, Low), B((Low + High) / 2, (Low + High) / 2, (Low + High) / 2), C(High, High, High); const FVector2f U0(0, 0), U1(0, .6f), U2(0, 1);
		S.Tri({ Foot, M + Q, M - Q }, { Up, Up, Up }, { A, B, B }, { U0, U1, U1 }); S.Tri({ Foot, M - Q, M + Q }, { Up, Up, Up }, { A, B, B }, { U0, U1, U1 }); S.Tri({ M - Q, M + Q, Tip }, { Up, Up, Up }, { B, B, C }, { U1, U1, U2 }); S.Tri({ M + Q, M - Q, Tip }, { Up, Up, Up }, { B, B, C }, { U1, U1, U2 });
	};
	const bool bGrain = Crop == "arpa", bBean = Crop == "fasulye"; const int32 N = bGrain ? 8 : bBean ? 7 : 6;
	for (int32 K = 0; K < N; ++K)
	{
		const float A = K * 2.4f, F = FMath::Frac(K * .618f); const FVector3f D(FMath::Cos(A), FMath::Sin(A), 0);
		if (bGrain) { const FVector3f Ear = D * (9 + 9 * F) + FVector3f(0, 0, 76 + 12 * F); Leaf(D * 6, Ear, 1.6f, .45f, .85f); Leaf(Ear - FVector3f(0, 0, 5), Ear + D * 9 + FVector3f(0, 0, 14), 3.4f, .95f, 1.25f); }      // the ear hangs over
		else if (bBean) Leaf(D * 3 + FVector3f(0, 0, 14 * F), D * (22 + 10 * F) + FVector3f(0, 0, 30 + 38 * F), 11, .5f, 1.05f);
		else Leaf(D * 2, D * (24 + 8 * F) + FVector3f(0, 0, 26 + 16 * F), 7, .5f, 1);
	}
	return S.Build(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Tuft")), 20);
}
void FNefesPiles::Grow(UNefesTown& T)
{
	const std::vector<nefes::Sown>& All = T.Town.sown; uint32 Mark = GetTypeHash(T.Town.seed);
	auto Step = [](float V, int32 N) { return FMath::RoundToInt(FMath::Clamp(V, 0.f, 1.f) * N); };
	for (size_t K = 0; K < All.size(); ++K) if (All[K].crop >= 0) Mark = HashCombine(Mark, uint32(K) * 1024 + uint32(All[K].crop * 256 + Step(All[K].grown, 20) * 8 + Step(All[K].tended, 4)));
	if (Mark == SeenRows) return;
	SeenRows = Mark;
	TArray<TArray<FTransform>> At; TArray<TArray<float>> Dye; At.SetNum(T.Town.crops.size()); Dye.SetNum(At.Num());
	for (size_t K = 0; K < All.size(); ++K)
	{
		const nefes::Sown& S = All[K]; if (!At.IsValidIndex(S.crop) || S.grown <= .02f) continue;
		const float X0 = float(K % nefes::MapSize), Y0 = float(K / nefes::MapSize), Big = FMath::Clamp(S.grown, 0.f, 1.f), Care = FMath::Clamp(.35f + S.tended, 0.f, 1.f); const bool bGrain = T.Town.crops[S.crop].id == "arpa";
		const FLinearColor Green = bGrain ? FLinearColor(.17f, .27f, .065f) : FLinearColor(.085f, .20f, .055f), Ripe = bGrain ? FLinearColor(.52f, .36f, .10f) : FLinearColor(.17f, .19f, .06f), Poor(.23f, .20f, .12f);
		for (int32 I = 0; I < 8; ++I)
		{
			// Two rows to a tile that go on into the next one and bend a little, so that a field has furrows and no squares.
			const float Luck = FMath::Frac((K * 8 + I) * .61803f), Other = FMath::Frac((K * 8 + I) * .75488f), Y = Y0 + (I / 2 + .5f + (Luck - .5f) * .5f) / 4, X = X0 + (I & 1) * .5f + .25f + .22f * FMath::Sin(Y * .42f) + (Other - .5f) * .10f;
			At[S.crop].Add(FTransform(FRotator(0, Luck * 360, 0), T.OnGround(X, Y) - FVector(0, 0, 2), FVector(.45f + .55f * Big, .45f + .55f * Big, (.12f + .88f * Big) * (.65f + .35f * Care)) * (.85f + .3f * Other)));
			const FLinearColor C = FMath::Lerp(FMath::Lerp(Green, Ripe, FMath::SmoothStep(.62f, .95f, Big + (Other - .5f) * .2f)), Poor, (1 - Care) * .8f) * (.85f + .3f * Luck); Dye[S.crop].Append({ C.R, C.G, C.B });
		}
	}
	for (int32 C = 0; C < At.Num(); ++C)
	{
		if (!Rows.IsValidIndex(C)) Rows.SetNumZeroed(C + 1);
		if (!Rows[C]) { if (At[C].IsEmpty()) continue; Rows[C] = NefesMesh::Many(Owner, Plant(T.Town.crops[C].id), 3); Rows[C]->SetCastShadow(false); }
		NefesMesh::Set(Rows[C], At[C], Dye[C]);
	}
}
void FNefesPiles::Fill(UNefesTown& T)
{
	const int32 Water = T.Defs.good("su"); const nefes::Json& Book = T.Defs.file("nokta"); TArray<FTransform> At; TArray<float> Numbers;
	for (const nefes::Building& B : T.Town.buildings)
	{
		const nefes::BuildingDef& D = T.Town.def(B); const nefes::Json& W = Book[D.mesh]["water"];      // half its width, the floor and the rim, in metres
		if (B.built < 1 || W.size() < 3 || D.room <= 0) continue;
		float N = 0; for (const nefes::Pile& Q : T.Town.piles) if (Q.building == B.id && Q.good == Water) N += Q.n;
		if (N < .1f) continue;
		At.Add(FTransform(FRotator::ZeroRotator, FVector(0, 0, FMath::Lerp(W[1].num(), W[2].num(), FMath::Min(N / D.room, 1.f)) * 100), FVector(W[0].num(), W[0].num(), 1)) * FNefesHouses::Spot(D, B.x, B.y, B.turn, B.height)); Numbers.Append({ 1, 1, 1, 0, 0 });
	}
	if (!Pools)
	{
		if (At.IsEmpty()) return;
		// A square of a metre to each side: dark water in soft patches, paler where it touches the stone.
		FValleyShape S; const FVector3f Up(0, 0, 1); const FVector2f U(0, 0); constexpr int32 Grid = 12;
		auto At_ = [](int32 X, int32 Y) { return FVector3f(X * 2.f / Grid - 1, Y * 2.f / Grid - 1, 0) * 100; };
		auto Dye = [](int32 X, int32 Y)
		{
			const bool bRim = X == 0 || Y == 0 || X == Grid || Y == Grid; const float Luck = .5f + .5f * FMath::Sin(X * .9f + 1.7f * FMath::Sin(Y * .8f));
			return bRim ? FLinearColor(.042f, .085f, .088f, 0) : FMath::Lerp(FLinearColor(.008f, .028f, .036f, 0), FLinearColor(.016f, .048f, .056f, 0), Luck);
		};
		for (int32 Y = 0; Y < Grid; ++Y) for (int32 X = 0; X < Grid; ++X)
		{
			S.Tri({ At_(X, Y), At_(X + 1, Y + 1), At_(X + 1, Y) }, { Up, Up, Up }, { Dye(X, Y), Dye(X + 1, Y + 1), Dye(X + 1, Y) }, { U, U, U });
			S.Tri({ At_(X, Y), At_(X, Y + 1), At_(X + 1, Y + 1) }, { Up, Up, Up }, { Dye(X, Y), Dye(X, Y + 1), Dye(X + 1, Y + 1) }, { U, U, U });
		}
		Pools = NefesMesh::Many(Owner, S.Build(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Thing"))), 5); Pools->SetCastShadow(false);
	}
	NefesMesh::Set(Pools, At, Numbers);
}
/** A good without a model of its own lies there in a sack, as it is carried. */
static FString Lying(const nefes::Good& G) { const FString Own = TEXT("esya_") + UNefesTown::Say(G.id); return NefesMesh::Find(Own) ? Own : FString(TEXT("esya_tohum")); }
static int32 Pot(const UNefesTown& T) { return T.Defs.good("kor_canagi"); }      // the one that glows
static bool Marked(const nefes::Yard& Y) { return (Y.kind == nefes::YardKind::Gather || Y.kind == nefes::YardKind::Fish) && !Y.tiles.empty(); }
void FNefesPiles::Marks(const UNefesTown& T)
{
	using nefes::Land; const nefes::Town& W = T.Town;
	auto Free = [&](FVector2f At, float Away)
	{
		const int32 X = FMath::FloorToInt(At.X), Y = FMath::FloorToInt(At.Y); if (!Land::inside(X, Y) || W.taken[Land::at(X, Y)] >= 0 || W.path[Land::at(X, Y)] || W.land.wet(X, Y)) return false;
		for (const nefes::Plant& P : W.land.plants) if (!P.gone && !P.away && FVector2f::DistSquared(At, FVector2f(P.x, P.y)) < Away * Away) return false;
		return true;
	};
	auto Put = [&](const TCHAR* Model, FVector2f At, float Yaw) { FKind& K = Kind(Model); K.At.Add(Lies(T, Model, At, Yaw)); K.Numbers.Append({ 0, FMath::Frac(At.X * .618f + At.Y * .377f), 0, 0, FMath::SmoothStep(0.f, .22f, Snow) }); };
	for (const nefes::Yard& Y : W.yards)
	{
		if (!Marked(Y)) continue;
		TSet<int32> In; FVector2f Middle(0, 0); TArray<FVector2f> All, Edge;
		for (const int I : Y.tiles) In.Add(I), All.Emplace(I % nefes::MapSize + .5f, I / nefes::MapSize + .5f), Middle += All.Last() / float(Y.tiles.size());
		for (const FVector2f& At : All)
		{
			FVector2f Out(0, 0); int32 Open = 0;
			for (int32 K = 0; K < 9; ++K) if (const int32 A = FMath::FloorToInt(At.X) + K % 3 - 1, B = FMath::FloorToInt(At.Y) + K / 3 - 1; !Land::inside(A, B) || !In.Contains(int32(Land::at(A, B)))) Out += FVector2f(K % 3 - 1, K / 3 - 1), ++Open;
			if (Open) Edge.Add(At + (Out.IsNearlyZero() ? FVector2f(.38f, .38f) : Out.GetSafeNormal() * .4f));
		}
		// Round the middle, one every four or five paces.
		Edge.Sort([&](const FVector2f& A, const FVector2f& B) { return FMath::Atan2(A.Y - Middle.Y, A.X - Middle.X) < FMath::Atan2(B.Y - Middle.Y, B.X - Middle.X); });
		TArray<FVector2f> Stand; for (const FVector2f& At : Edge) if (Free(At, .35f) && !Stand.ContainsByPredicate([&](const FVector2f& S) { return FVector2f::DistSquared(S, At) < FMath::Square(2.3f); })) Stand.Add(At), Put(TEXT("esya_kazik"), At, FMath::Frac(At.X * .37f + At.Y * .73f) * 360);
		All.Sort([&](const FVector2f& A, const FVector2f& B) { return FVector2f::DistSquared(A, Middle) < FVector2f::DistSquared(B, Middle); });
		const FVector2f* At = nullptr; for (const float Away : { 1.2f, .6f }) if (!At) At = All.FindByPredicate([&](const FVector2f& A) { return Free(A, Away); });
		if (!At) continue;
		FVector2f Front(0, 1); float Near = 26;      // to the nearest water, or to the south
		if (Y.kind == nefes::YardKind::Fish) for (int32 K = 0; K < 121; ++K) if (const FVector2f D(K % 11 - 5, K / 11 - 5); D.SizeSquared() < Near && Land::inside(FMath::FloorToInt(At->X + D.X), FMath::FloorToInt(At->Y + D.Y)) && W.land.wet(FMath::FloorToInt(At->X + D.X), FMath::FloorToInt(At->Y + D.Y))) Near = D.SizeSquared(), Front = D;
		Put(Y.kind == nefes::YardKind::Fish ? TEXT("esya_aglik") : TEXT("esya_sepetlik"), *At, FMath::RadiansToDegrees(FMath::Atan2(Front.X, -Front.Y)) - 90);
	}
}
void FNefesPiles::Tick(UNefesTown& T)
{
	// A few times a second is enough, and only when a heap looks different: by whole loads up to eight, by three above (Heap).
	const double Clock = FPlatformTime::Seconds(); if (Clock < Next) return;
	Next = Clock + .3; Grow(T); Fill(T);
	const FString Now = Show.GetValueOnGameThread(); uint32 Mark = GetTypeHash(Now);
	auto Site = [&](const nefes::Pile& Q) { const nefes::Building* B = Q.building < 0 ? nullptr : T.Town.building(Q.building); return B && B->built < 1 ? B : nullptr; };
	for (const nefes::Pile& Q : T.Town.piles)
		if (Q.n > 0 && Q.good >= 0 && (Q.building < 0 || Site(Q))) Mark = HashCombine(Mark, HashCombine(GetTypeHash(Q.id * 128 + (Q.n <= 8 ? FMath::CeilToInt(Q.n) : 8 + FMath::CeilToInt((Q.n - 8) / 3))), HashCombine(GetTypeHash(FVector2f(Q.x, Q.y)), GetTypeHash(FMath::RoundToInt(Deep(T.Town, { Q.x, Q.y }) * 100)))));      // the snow by the centimetre, so that nothing jumps
	// What there is to burn at a fire, in loads of dry wood.
	TMap<int32, float> Fuel; for (const nefes::FireAt& F : T.Town.fires) if (F.building >= 0) Fuel.Add(F.building, 0);
	for (const nefes::Pile& Q : T.Town.piles) if (float* N = Q.good >= 0 && !Site(Q) ? Fuel.Find(Q.building) : nullptr) *N += Q.n * T.Defs.goods[size_t(Q.good)].burns;
	for (const auto& [Id, N] : Fuel) Mark = HashCombine(Mark, GetTypeHash(Id * 128 + FMath::RoundToInt(N)));
	for (const nefes::Yard& Y : T.Town.yards) if (Marked(Y)) for (const int I : Y.tiles) Mark = HashCombine(Mark, GetTypeHash(I * 8 + int32(Y.kind) + (FMath::RoundToInt(Deep(T.Town, { I % nefes::MapSize + .5f, I / nefes::MapSize + .5f }) * 50) << 18)));
	if (Mark == Seen) return;
	Seen = Mark; Heaps.Reset(); for (auto& [Model, K] : Kinds) K.At.Reset(), K.Numbers.Reset();
	TMap<int32, int32> Beside;                 // how many heaps lie at an unfinished house already
	for (const nefes::Pile& Q : T.Town.piles)
	{
		const nefes::Building* B = Site(Q);
		if (Q.n <= 0 || Q.good < 0 || (Q.building >= 0 && !B)) continue;      // what is stored in a finished house is not seen
		FVector2f At(Q.x, Q.y); float Yaw = FMath::Frac(Q.id * .618f) * 360;
		if (B)
		{	// What a house is built of waits along its long sides, outside of the poles.
			const nefes::BuildingDef& D = T.Town.def(*B); const float W = nefes::Town::width(D, B->turn), E = nefes::Town::depth(D, B->turn); const int32 K = Beside.FindOrAdd(B->id)++, Row = K / 2;
			const float Along = FMath::Min(.8f + Row * 1.1f, FMath::Max(W, E) - .5f), Off = .55f; Yaw = W >= E ? 0 : 90;
			At = FVector2f(B->x, B->y) + (W >= E ? FVector2f(Along, K & 1 ? -Off : E + Off) : FVector2f(K & 1 ? -Off : W + Off, Along));
		}
		const FString Model = Lying(T.Defs.goods[size_t(Q.good)]); const FTransform Lain = Lies(T, Model, At, Yaw);
		const FVector2D Wide = Heap(Model, Q.n, Lain, Q.good == Pot(T) ? 1 : 0);
		Heaps.Add({ Q.id, Lain.GetLocation(), FVector2D(FMath::Max(Wide.X, Wide.Y)) });
	}
	// It lies beside the fire where one sees it from above: at the Common Hearth on the paving, at a house along its long side. Nothing there: nobody brings any, and the fire will not last.
	for (const auto& [Id, N] : Fuel)
	{
		const nefes::Building* B = T.Town.building(Id); if (!B || N < .5f) continue;
		const nefes::BuildingDef& D = T.Town.def(*B); const nefes::Json& P = T.Defs.file("nokta")[D.mesh]["wood"]; const float W = nefes::Town::width(D, B->turn), E = nefes::Town::depth(D, B->turn);
		if (P.list.empty()) { Heap(TEXT("esya_odun"), FMath::RoundToFloat(N), Lies(T, TEXT("esya_odun"), FVector2f(B->x, B->y) + (W >= E ? FVector2f(W * .5f, E + .55f) : FVector2f(W + .55f, E * .5f)), W >= E ? 0 : 90), 0); continue; }
		Snow = 0; for (const nefes::Json& J : P.list) Heap(TEXT("esya_odun"), FMath::RoundToFloat(N / P.list.size()), FTransform(FRotator(0, J[3].num(), 0), FVector(J[0].num(), J[1].num(), J[2].num()) * 100) * FNefesHouses::Spot(D, B->x, B->y, B->turn, B->height), 0);
	}
	Marks(T);
	TArray<FString> W; Now.ParseIntoArrayWS(W);
	if (W.Num() > 3)
	{
		const float X0 = FCString::Atof(*W[0]), Y0 = FCString::Atof(*W[1]), N = FCString::Atof(*W[2]), Lit = FNefesHouses::Dark(T.Town.hour()); float X = X0, Y = Y0, Deep = 0;
		for (int32 I = 3; I < W.Num(); ++I)
		{
			// Twice: the first tells how much room it needs.
			FKind& K = Kind(W[I]); const int32 Have = K.At.Num(); const FVector2D Wide = Heap(W[I], N, FTransform::Identity, 0) / 200; K.At.SetNum(Have); K.Numbers.SetNum(Have * 5);
			if (X > X0 && X + Wide.X * 2 > X0 + 14) X = X0, Y += Deep + .4f, Deep = 0;
			Heap(W[I], N, Lies(T, W[I], FVector2f(X + Wide.X, Y + Wide.Y), 0), W[I] == TEXT("esya_kor_canagi") ? 1 : Lit); X += Wide.X * 2 + .4f; Deep = FMath::Max(Deep, Wide.Y * 2);
		}
	}
	for (auto& [Model, K] : Kinds) if (K.M) NefesMesh::Set(K.M, K.At, K.Numbers);
}
