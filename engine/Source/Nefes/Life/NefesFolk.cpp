#include "Life/NefesFolk.h"
#include "AssetCompilingManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Game/NefesTown.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/Yards.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Life/NefesMesh.h"
#include "Life/NefesSparks.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/Float16Color.h"
#include "StaticMeshResources.h"

static TAutoConsoleVariable<FString> ForcedMove(TEXT("nefes.Move"), TEXT(""), TEXT("Everybody who is to be seen does this (data/moves.json)."));
static TAutoConsoleVariable<FString> FormsOf(TEXT("nefes.Forms"), TEXT(""), TEXT("<breath 0-3> <x> <y> <from> <step> [1: many]: ten moments of a caller, so many seconds apart; <from> as a list, 6,12.3,13.2: one caller for each of these, <step> tiles apart, every second a little further back."));
static TAutoConsoleVariable<FString> StripOf(TEXT("nefes.Strip"), TEXT(""), TEXT("<move> <x> <y>: ten moments of this movement beside each other, one row for each people."));

/** What somebody at work does there. Until the core gives out single tasks (nefes::Do), the workplace says it. */
static const TCHAR* WorkAt(const std::string& Id, int32 Person, float Now)
{
	static const TMap<FString, TArray<const TCHAR*>> At = {
		{ TEXT("kor_komur"), { TEXT("split"), TEXT("dig") } }, { TEXT("kor_demirci"), { TEXT("strike"), TEXT("strike"), TEXT("hammer") } }, { TEXT("kor_camci"), { TEXT("bake"), TEXT("stir") } }, { TEXT("kor_kavurma"), { TEXT("stir"), TEXT("bake") } }, { TEXT("kor_lak"), { TEXT("stir") } },
		{ TEXT("akar_balikci"), { TEXT("draw") } }, { TEXT("akar_tekne"), { TEXT("hammer"), TEXT("split") } }, { TEXT("akar_dokuma"), { TEXT("draw"), TEXT("stir") } }, { TEXT("akar_tuz"), { TEXT("dig"), TEXT("stir") } }, { TEXT("akar_sera"), { TEXT("till"), TEXT("harvest") } }, { TEXT("akar_ilac"), { TEXT("stir") } },
		{ TEXT("kaya_tas"), { TEXT("strike"), TEXT("hammer") } }, { TEXT("kaya_comlek"), { TEXT("stir"), TEXT("bake") } }, { TEXT("kaya_teras"), { TEXT("till"), TEXT("sow"), TEXT("harvest") } }, { TEXT("kaya_cay"), { TEXT("harvest"), TEXT("stir") } }, { TEXT("kaya_maden"), { TEXT("dig"), TEXT("strike") } }, { TEXT("kaya_orman"), { TEXT("fell"), TEXT("split") } }, { TEXT("kaya_asevi"), { TEXT("stir"), TEXT("bake") } },
		{ TEXT("esin_degirmen"), { TEXT("stir"), TEXT("draw") } }, { TEXT("esin_kagit"), { TEXT("stir"), TEXT("draw") } }, { TEXT("esin_keci"), { TEXT("harvest"), TEXT("draw") } }, { TEXT("esin_tutsu"), { TEXT("stir") } }, { TEXT("esin_canci"), { TEXT("strike"), TEXT("hammer") } } };
	const TArray<const TCHAR*>* A = At.Find(UNefesTown::Say(Id)); static const TArray<const TCHAR*> Any = { TEXT("hammer"), TEXT("stir") }; if (!A) A = &Any;
	return (*A)[(Person + int32((Now + Person * 7) / 40)) % A->Num()];      // and after a while something else
}
/** The new game says itself which model somebody has. */
static int32 LookOf(const UNefesTown& T, const nefes::Person& P) { return T.Town.winter ? P.look : NefesMesh::LookOf(P); }
/** The new game: what somebody who stands somewhere does there (Life.h, Do). */
static const TCHAR* Does(const UNefesTown& T, const nefes::Person& P, float Now)
{
	using nefes::Do; using nefes::Ill; const auto& Ill_ = P.body.ill; const Do What = P.task.there ? P.task.what : Do::None;
	if (Ill_[size_t(Ill::Lung)] > .3f && What != Do::Sleep && FMath::Fmod(Now + P.id * 5.1f, 16.f) < 3) return TEXT("cough");
	switch (What)
	{
	case Do::Build: case Do::Repair: return TEXT("hammer");
	case Do::Work: { const nefes::Building* B = T.Town.building(P.task.place); return P.task.good >= 0 && T.Defs.goods[size_t(P.task.good)].id == "kizak" ? TEXT("hammer") : B ? WorkAt(T.Town.def(*B).id, P.id, Now) : TEXT("harvest"); }
	case Do::Till: return TEXT("till"); case Do::Sow: case Do::Quench: return TEXT("sow"); case Do::Tend: return P.carries >= 0 ? TEXT("sow") : TEXT("harvest"); case Do::Harvest: return TEXT("harvest");
	case Do::Gather: { const std::string Of = P.task.good >= 0 ? T.Defs.goods[size_t(P.task.good)].id : ""; return Of == "tas" || Of == "kil" || Of == "kum" || Of == "tuz" ? TEXT("dig") : TEXT("pick"); }
	case Do::Fell: return TEXT("fell"); case Do::Split: return P.task.place >= 0 ? TEXT("saw") : TEXT("split");      // two and a saw at the wood yard, one and an axe beside the logs
	case Do::Fish: return nefes::netter(T.Town, P) ? TEXT("haul") : TEXT("cast"); case Do::Draw: return TEXT("draw"); case Do::Bake: return TEXT("bake");
	case Do::Light: case Do::WarmUp: return TEXT("warm"); case Do::Watch: return TEXT("watch"); case Do::Nurse: return TEXT("stir"); case Do::Mourn: return TEXT("mourn"); case Do::Bury: case Do::Shovel: return TEXT("dig");
	case Do::Call: return TEXT("wave"); case Do::Eat: case Do::Drink: return TEXT("eat"); case Do::Sleep: return TEXT("sleep"); case Do::Talk: return TEXT("talk"); case Do::Play: return TEXT("dance"); case Do::Carry: return P.carries >= 0 ? TEXT("carry") : TEXT("stand");
	default: return P.body.warm < .35f || Ill_[size_t(Ill::Cold)] > .35f ? TEXT("warm") : Ill_[size_t(Ill::Grief)] > .6f ? TEXT("mourn") : TEXT("stand");
	}
}
/** How high the water stands beside somebody, metres: that of a pool, or the sea and the river. */
static float WaterBy(const nefes::Town& T, float X, float Y) { for (const nefes::Pool& Q : T.land.pools) if (FMath::Square(Q.x - X) + FMath::Square(Q.y - Y) < FMath::Square(Q.r + 2.5f)) return Q.z; return 0; }
int32 FNefesFolk::MoveOf(const UNefesTown& T, const nefes::Person& P, bool bGoes, float Now) const
{
	using nefes::Doing;
	if (const FString Forced = ForcedMove.GetValueOnGameThread(); !Forced.IsEmpty()) return Id(*Forced);
	if (bGoes)
	{
		if (P.carries >= 0)
		{
			if (P.sledge) return Id(TEXT("sledge"));
			static const TSet<FString> Heavy = { TEXT("odun"), TEXT("tomruk"), TEXT("tahta"), TEXT("tas"), TEXT("kum"), TEXT("kil"), TEXT("ak_kil"), TEXT("komur"), TEXT("kul"), TEXT("bakir"), TEXT("demir"), TEXT("arpa"), TEXT("tohum"), TEXT("fasulye"), TEXT("pirinc"), TEXT("bambu") };
			const bool bHeavy = Heavy.Contains(UNefesTown::Say(T.Defs.goods[P.carries].id));
			const int32 Look = LookOf(T, P); const bool bDisc = P.folk == nefes::Folk::Esin && P.elder.empty() && (Look == 1 || Look == 2);      // these two wear the hat on the back
			return Id(bHeavy && !bDisc ? TEXT("carry_back") : TEXT("carry"));
		}
		if (T.Town.winter && P.body.ill[size_t(nefes::Ill::Wound)] > .35f) return Id(TEXT("limp"));
		if (T.Town.winter && P.body.strength < .45f) return Id(TEXT("weak"));
		return Id(P.speed > 1.35f ? TEXT("run") : TEXT("walk"));
	}
	if (T.Town.winter) return Id(Does(T, P, Now));
	const nefes::Building* B = P.at >= 0 ? T.Town.building(P.at) : nullptr;
	switch (P.doing)
	{
	case Doing::Isinde: return Id(P.carries >= 0 || !B ? TEXT("harvest") : WorkAt(T.Town.def(*B).id, P.id, Now));
	case Doing::Tasiyor: return Id(TEXT("carry"));
	case Doing::Oturuyor: return Id(P.at == -2 ? TEXT("bench") : P.errand == nefes::Person::Meal ? TEXT("eat") : P.id % 3 ? TEXT("sit") : TEXT("watch"));
	case Doing::Sohbette: return Id(TEXT("talk"));
	case Doing::Uyuyor: return Id(P.inside || P.speed <= 0 ? TEXT("sleep") : TEXT("stand"));
	case Doing::Senlikte: return Id(P.id % 4 ? TEXT("dance") : TEXT("wave"));
	case Doing::Geziyor: return Id(FMath::Fmod(Now + P.id * 7.3f, 46.f) < 12 ? TEXT("wave") : TEXT("stand"));      // now and then somebody greets
	default: return Id(TEXT("stand"));
	}
}
void FNefesFolk::Begin(AActor* InOwner, FNefesSparks* InSparks)
{
	Owner = InOwner; Sparks = InSparks;
	const std::string Wrong = Moves.read(UNefesTown::Get(Owner)->Defs.file("moves"));
	if (!Wrong.empty()) UE_LOG(LogTemp, Error, TEXT("Nefes: data/moves.json: %s"), *UNefesTown::Say(Wrong));
	// A tied sack: takes the colour of what is in it.
	FNefesShape S;
	S.Wheel({ FVector2f(0, 0), FVector2f(17, 1), FVector2f(23, 12), FVector2f(20, 25), FVector2f(8, 34) }, 9, FColor::White);
	S.Wheel({ FVector2f(8, 34), FVector2f(5, 37), FVector2f(11, 44), FVector2f(0, 45) }, 9, FColor(120, 84, 48, 0));
	Bundles = NefesMesh::Many(Owner, S.Done(TEXT("Thing")), 5);
	// Tools: the shaft lies along X, seen from the hand that leads it; the blade looks down.
	const FColor Wood(134, 96, 58, 0), Iron(70, 72, 78, 0), Edge(150, 152, 156, 0), Clay(150, 88, 58, 0);
	auto Tool = [&](const TCHAR* Id, int32 Hands, TFunctionRef<void(FNefesShape&)> Make) {
		FTool& N = Tools.AddDefaulted_GetRef(); N.Id = Id; N.Hands = Hands;
		// The painted one (art/mesh/elde_*.glb, the same grip), or the shape made here while there is none.
		static const TMap<FString, FString> Painted = { { TEXT("bucket"), TEXT("elde_kova") }, { TEXT("basket"), TEXT("elde_sepet") }, { TEXT("rod"), TEXT("elde_olta") }, { TEXT("net"), TEXT("elde_ag") }, { TEXT("net_out"), TEXT("elde_agsu") } };
		const FString* Of = Painted.Find(Id); UStaticMesh* Mesh = Of ? NefesMesh::Find(*Of) : nullptr;
		if (!Mesh) { FNefesShape Shape; Make(Shape); Mesh = Shape.Done(TEXT("Thing")); }
		N.M = NefesMesh::Many(Owner, Mesh, 5);
	};
	Tool(TEXT("hoe"), 2, [&](FNefesShape& H) { H.Box(FVector3f(16, 0, 0), FVector3f(132, 3, 3), Wood); H.Box(FVector3f(80, 0, -7), FVector3f(3, 15, 19), Iron); });
	Tool(TEXT("axe"), 2, [&](FNefesShape& H) { H.Box(FVector3f(12, 0, 0), FVector3f(82, 3, 4), Wood); H.Box(FVector3f(48, 0, -5), FVector3f(9, 3.5f, 14), Iron); H.Box(FVector3f(48, 0, -14), FVector3f(15, 1.5f, 6), Edge); });
	Tool(TEXT("saw"), 1, [&](FNefesShape& H) { H.Box(FVector3f(0, 0, 2), FVector3f(4, 3, 22), Wood); H.Box(FVector3f(56, 0, -4), FVector3f(108, 1.2f, 11), Edge); });
	Tool(TEXT("spade"), 2, [&](FNefesShape& H) { H.Box(FVector3f(2, 0, 0), FVector3f(104, 3, 3), Wood); H.Box(FVector3f(66, 0, 0), FVector3f(30, 20, 2), Iron); H.Box(FVector3f(-50, 0, 0), FVector3f(3, 14, 3), Wood); });
	Tool(TEXT("hammer"), 1, [&](FNefesShape& H) { H.Box(FVector3f(12, 0, 0), FVector3f(38, 3, 3), Wood); H.Box(FVector3f(31, 0, -2), FVector3f(8, 8, 18), Iron); });
	Tool(TEXT("sickle"), 1, [&](FNefesShape& H) { H.Box(FVector3f(3, 0, 0), FVector3f(16, 3, 3), Wood); H.Box(FVector3f(15, 0, -4), FVector3f(3, 1.2f, 12), Edge); H.Box(FVector3f(21, 0, -13), FVector3f(12, 1.2f, 3), Edge); H.Box(FVector3f(30, 0, -10), FVector3f(10, 1.2f, 2.5f), Edge); });
	Tool(TEXT("spoon"), 2, [&](FNefesShape& H) { H.Box(FVector3f(8, 0, 0), FVector3f(100, 3, 3), Wood); H.Box(FVector3f(62, 0, 0), FVector3f(14, 9, 3), Wood); });
	Tool(TEXT("peel"), 2, [&](FNefesShape& H) { H.Box(FVector3f(20, 0, 0), FVector3f(130, 3, 3), Wood); H.Box(FVector3f(98, 0, 0), FVector3f(34, 28, 1.6f), Wood); });
	Tool(TEXT("bowl"), 0, [&](FNefesShape& H) { H.Wheel({ FVector2f(0, 0), FVector2f(5, 0), FVector2f(9, 4), FVector2f(10, 8), FVector2f(8.5f, 7), FVector2f(0, 5) }, 8, Clay); });
	// What somebody takes along, empty, on the way to the work: it hangs from the hand and swings with it. Ahead is -X.
	const FColor Straw(172, 138, 82, 0);
	Tool(TEXT("bucket"), -1, [&](FNefesShape& H) { H.Wheel({ FVector2f(0, -40), FVector2f(11, -40), FVector2f(14, -16), FVector2f(12, -16), FVector2f(9.5f, -36), FVector2f(0, -36) }, 9, Wood); for (int32 Y : { -1, 1 }) H.Box(FVector3f(0, Y * 13, -9), FVector3f(3, 2, 18), Wood); H.Box(FVector3f(0, 0, 0), FVector3f(3, 28, 3), Wood); });
	Tool(TEXT("basket"), -1, [&](FNefesShape& H) { H.Wheel({ FVector2f(0, -30), FVector2f(13, -30), FVector2f(19, -13), FVector2f(17, -13), FVector2f(11, -27), FVector2f(0, -27) }, 9, Straw); for (int32 Y : { -1, 1 }) H.Box(FVector3f(0, Y * 17.5f, -7), FVector3f(2.5f, 2, 14), Straw); H.Box(FVector3f(0, 0, 0), FVector3f(2.5f, 36, 2.5f), Straw); });
	Tool(TEXT("rod"), -2, [&](FNefesShape& H) { H.Box(FVector3f(-10, 0, 0), FVector3f(80, 3, 3), Straw); H.Box(FVector3f(-105, 0, 0), FVector3f(110, 1.8f, 1.8f), Straw); });
	Tool(TEXT("net"), -1, [&](FNefesShape& H) { H.Box(FVector3f(0, 0, -21), FVector3f(9, 30, 44), Wood); });
	Tool(TEXT("net_out"), -1, [&](FNefesShape& H) { H.Box(FVector3f(-45, 0, -46), FVector3f(12, 20, 120), Wood); });
}
/** A look that is not modelled yet borrows the nearest one that is. */
static FString Model(nefes::Folk Folk, int32 Look, const std::string& Elder)
{
	static const TCHAR* Ids[] = { TEXT("kor"), TEXT("akar"), TEXT("kaya"), TEXT("esin"), TEXT("kaya") };
	auto Name = [&](int32 L) { return FString::Printf(TEXT("insan_%s_%d"), Ids[int32(Folk)], L); };
	TArray<FString> Try;
	if (!Elder.empty()) Try.Add(TEXT("insan_") + UNefesTown::Say(Elder));
	for (int32 L : { Look, 0, 1 }) Try.Add(Name(L));
	Try.Add(TEXT("insan_kor_0"));
	for (const FString& N : Try) if (NefesMesh::Find(N)) return N;
	return Try[0];
}
static int32 KeyOf(nefes::Folk Folk, int32 Look, const std::string& Elder, bool bOld) { return Elder.empty() ? int32(Folk) * 16 + Look + bOld * 200 : 100 + int32(Folk); }      // one elder for each folk
/** Whose back is bent. */
static bool Old(const UNefesTown& T, const nefes::Person& P) { return T.Town.winter ? P.stage == nefes::Stage::Old : P.look == 3; }
/** Whether somebody calls a breath now. */
static bool Calls(const UNefesTown& T, const nefes::Person& P) { return (T.Town.winter ? P.task.what == nefes::Do::Call && P.task.there : P.doing == nefes::Doing::Cagiriyor) && (!P.elder.empty() || NefesMesh::Calls(P.folk, LookOf(T, P))); }
FNefesFolk::FLook& FNefesFolk::Look(const nefes::Defs& Defs, nefes::Folk Folk, int32 Look, const std::string& Elder, bool bOld)
{
	FLook& L = Looks.FindOrAdd(KeyOf(Folk, Look, Elder, bOld));
	if (!L.M)
	{
		const FString Name = Model(Folk, Look, Elder);
		const bool bChild = Look == 2;
		// From which part of the picture's height on a coarser body is enough: 5500, 1650, 500 and 150 triangles.
		if (UStaticMesh* Mesh = NefesMesh::Find(Name); Mesh && Mesh->GetRenderData()) { static const float From[] = { 1, .25f, .11f, .034f }; for (int32 K = 0; K < FMath::Min(Mesh->GetNumLODs(), 4); ++K) Mesh->GetRenderData()->ScreenSize[K].Default = From[K]; }
		L.M = NefesMesh::Many(Owner, Name, Folk, FVector(.5f, .6f, bChild ? 1.2f : 1.9f));
		L.High = bChild ? 120 : 190;
		const UStaticMesh* Mesh = NefesMesh::Find(Name);
		if (Mesh) L.High = Mesh->GetBoundingBox().Max.Z;
		if (Mesh && L.Rig.read(Defs.file("beden")[TCHAR_TO_UTF8(*Name)]) && Moves.rows())
		{
			// All its movements, worked out for its own length of arm and leg.
			const std::vector<nefes::Mat> All = Moves.bake(L.Rig, int32(Folk) < 4 ? int32(Folk) : -1, bOld); const int32 Rows = Moves.rows();
			UTexture2D* Table = UTexture2D::CreateTransient(nefes::Bones * 3, Rows, PF_FloatRGBA); Table->SRGB = false; Table->Filter = TF_Bilinear; Table->AddressX = Table->AddressY = TA_Clamp; Table->NeverStream = true;
			FFloat16Color* To = static_cast<FFloat16Color*>(Table->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
			for (const nefes::Mat& M : All) for (int32 R = 0; R < 3; ++R) *To++ = FFloat16Color(FLinearColor(M.m[size_t(R * 4)], M.m[size_t(R * 4 + 1)], M.m[size_t(R * 4 + 2)], M.m[size_t(R * 4 + 3)]));
			Table->GetPlatformData()->Mips[0].BulkData.Unlock(); Table->UpdateResource();
			for (int32 R = 0; R < Rows; ++R) L.Holds.Add({ All[size_t(R) * nefes::Bones + nefes::HandL], All[size_t(R) * nefes::Bones + nefes::HandR], All[size_t(R) * nefes::Bones + nefes::Chest], All[size_t(R) * nefes::Bones + nefes::Head] });
#if WITH_EDITOR
			FAssetCompilingManager::Get().FinishAllCompilation();      // a paint made while its pictures are still being built stays black (the first start after an import)
#endif
			UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(L.M->GetMaterial(0), L.M);
			Paint->SetTextureParameterValue("Moves", Table); Paint->SetScalarParameterValue("Rows", Rows); for (int32 K = 0; K < L.M->GetNumMaterials(); ++K) L.M->SetMaterial(K, Paint);      // the coarser bodies brought slots of their own along
		}
		if (Mesh && bChild && L.High > 150) L.Size = 120 / L.High;
	}
	return L;
}
/** From the body's own directions (ahead, left, up, in metres) to those of the model, in cm. */
static FVector Own(nefes::Vec V) { return FVector(-V.x, V.y, V.z) * 100; }
void FNefesFolk::Put(FLook& L, const FTransform& At, int32 Move, float Pick, float Was, float Row, float Into, int32 Good, const nefes::Defs& Defs, const TCHAR* Takes, float Drop)
{
	L.At.Add(At); L.Numbers.Append({ Pick, Was, Row, Into, 0 });
	const nefes::Move& M = Moves.list[size_t(Move)]; if (L.Holds.IsEmpty() || Into < .6f || (Good < 0 && M.tool.empty() && !Takes)) return;
	const FHolds& H = L.Holds[FMath::Clamp(int32(Row + .5f), 0, L.Holds.Num() - 1)];
	const FVector Left = Own(H.Left.at(L.Rig.tipL)), Right = Own(H.Right.at(L.Rig.tipR));
	if (Good >= 0)
	{
		const bool bBack = M.id == "carry_back", bSledge = M.id == "sledge"; if (!bBack && !bSledge && M.id != "carry") return;
		auto Of = [&](int32 Key, const FString& Name)
		{
			if (FLoad* Has = Loads.Find(Key)) return Has;
			FLoad& New = Loads.Add(Key); if (const UStaticMesh* Mesh = NefesMesh::Find(Name)) New.M = NefesMesh::Many(Owner, Name, nefes::Folk::Ortak, FVector(.4f)), New.Half = Mesh->GetBoundingBox().GetExtent();
			return &New;
		};
		constexpr int32 Sledge = -2; if (bSledge) if (FLoad* S = Of(Sledge, TEXT("esya_kizak")); S->M) S->At.Add(FTransform(FRotator(0, 90, 0), FVector(165, 0, 0)) * At);
		const FLoad* Load = Of(Good, TEXT("esya_") + UNefesTown::Say(Defs.goods[Good].id));
		const float Size = L.Rig.high / 1.75f, Deep = Load->M ? Load->Half.X / 100 * Size : 0; const nefes::Vec& Chest = L.Rig.at[nefes::Chest];
		// On the back it leans against the shoulder blades and follows them; in front it lies on the forearms.
		const FVector Where = bSledge ? FVector(165, 0, 25) : bBack ? Own(H.Chest.at({ Chest.x - .075f * L.Rig.high - (Load->M ? Deep : .09f * L.Rig.high), 0, Chest.z - (Load->M ? .1f : .13f) * L.Rig.high })) : (Left + Right) / 2 + FVector(Load->M ? -Deep * 30 : -3, 0, Load->M ? -2 : -9);
		const FQuat Lies = bBack ? FQuat(FRotationMatrix::MakeFromXZ(Own(H.Chest.turn({ -1, 0, 0 })), Own(H.Chest.turn({ 0, 0, 1 })))) : FQuat::Identity;
		if (bSledge && Load->M) { for (int32 I = 0; I < 2; ++I) Loads[Good].At.Add(FTransform(FRotator(0, I * 7.f, 0), FVector(145 + I * 45, 0, 22 + I * 3)) * At); return; }
		if (Load->M) { Loads[Good].At.Add(FTransform(Lies, Where, FVector(Size)) * At); return; }
		const FLinearColor Dye(FColor(Defs.goods[Good].color >> 16, Defs.goods[Good].color >> 8 & 255, Defs.goods[Good].color & 255));
		Sacks.Add(FTransform(Lies, Where, FVector(Size * (bBack ? 1.15f : .9f))) * At); SackNumbers.Append({ Dye.R, Dye.G, Dye.B, 0, 0 });
		return;
	}
	FTool* Tool = Tools.FindByPredicate([&](const FTool& X) { return M.tool.empty() ? Takes && !FCString::Strcmp(X.Id, Takes) : M.tool == TCHAR_TO_UTF8(X.Id); }); if (!Tool) return;
	if (M.id == "pick") { Tool->At.Add(FTransform(FRotator::ZeroRotator, FVector(-34, 46, 28), FVector(L.Rig.high / 1.75f)) * At); return; }      // stands on the ground at the left knee
	if (M.id == "cast") { Tool->At.Add(FTransform(FRotationMatrix::MakeFromXY(Left - Right, FVector(0, 1, 0)).ToQuat(), FMath::Lerp(Right, Left, .3f), FVector(L.Rig.high / 1.75f)) * At); return; }      // from the lower hand through the upper
	if (M.id == "haul")
	{	// It is swung with the arms, flies out, and comes in with every pull; it hangs from the hand that is further ahead and its floats lie on the water.
		const float Part = (Row - M.first) / FMath::Max(M.rows - 1, 1), Out = Part < .13f || Part > .93f ? .22f : Part < .24f ? FMath::SmoothStep(.13f, .24f, Part) * .78f + .22f : FMath::Lerp(1.f, .22f, FMath::SmoothStep(.3f, .9f, Part));
		const FVector Grip = Left.X < Right.X ? Left : Right; const float Low = FMath::Clamp(float(Grip.Z) + Drop, 20.f, 240.f) / 93;
		Tool->At.Add(FTransform(FQuat::Identity, Grip, FVector(Out, FMath::Lerp(.35f, 1.f, Out), Out < .3f && (Part < .13f || Part > .93f) ? .6f : Low)) * At); return;
	}
	if (Tool->Hands < 0) { Tool->At.Add(FTransform(FRotator(Tool->Hands == -2 ? -32 : 0, 0, 0), Right, FVector(L.Rig.high / 1.75f)) * At); return; }
	const nefes::Vec& Wrist = L.Rig.at[nefes::HandR];
	const bool bSaw = M.tool == "saw";      // it stays in its cut, whatever the wrist does
	const FVector Shaft = bSaw ? Own({ 1, 0, -.12f }).GetSafeNormal() : Tool->Hands == 2 ? (Own(H.Right.at(Wrist)) - Own(H.Left.at(L.Rig.at[nefes::HandL]))).GetSafeNormal() : Own(H.Right.turn({ 1, 0, 0 })).GetSafeNormal();
	// The blade looks where the blow goes: down when the shaft points ahead; felling, to the left.
	const FVector Blade = bSaw ? FVector(0, 0, -1) : Tool->Hands == 1 ? Own(H.Right.turn({ L.Rig.tipR.x - Wrist.x, L.Rig.tipR.y - Wrist.y, L.Rig.tipR.z - Wrist.z })) : M.id == "fell" ? FVector::CrossProduct(Shaft, FVector::UpVector) : FVector::CrossProduct(Shaft, FVector(0, 1, 0));
	const FVector Grip = Tool->Hands == 0 ? Left : (Right + Own(H.Right.at(Wrist))) / 2;
	Tool->At.Add(FTransform(Tool->Hands == 0 ? FQuat::Identity : FQuat(FRotationMatrix::MakeFromXZ(Shaft, -Blade)), Grip, FVector(L.Rig.high / 1.75f)) * At);
}
FNefesFolk::FForm FNefesFolk::FormOf(const FCaller& C, float When) const
{
	static const TCHAR* Names[] = { TEXT("fire"), TEXT("water"), TEXT("stone"), TEXT("wind") }; static const TCHAR* One[] = { TEXT("a"), TEXT("b"), TEXT("a"), TEXT("big") }; static const TCHAR* Several[] = { TEXT("many"), TEXT("many"), TEXT("big") };
	auto Of = [&](const TCHAR* What) { return Id(*FString::Printf(TEXT("%s_%s"), Names[FMath::Min(int32(C.Breath), 3)], What)); };
	int32 Now[6]; Now[0] = Of(TEXT("begin")); Now[5] = Of(TEXT("end")); const int32 Round_ = C.bMany ? 3 : 4; for (int32 I = 0; I < Round_; ++I) Now[1 + I] = Of(C.bMany ? Several[I] : One[I]);
	auto Long = [&](int32 I) { return Moves.list[size_t(Now[I])].seconds; };
	auto Is = [&](int32 I, float At) { const nefes::Move& M = Moves.list[size_t(Now[I])]; return FForm{ &M.id, Now[I], FMath::Clamp(At / M.seconds, 0.f, 1.f), M.seconds }; };
	// The last form begins when no other would find time any more, never in the middle of one.
	float At = 0; for (int32 I = 0;; I = I % Round_ + 1) { if (I && At + Long(I) + Long(5) > C.Ends) return Is(5, When - At); if (When < At + Long(I)) return Is(I, When - At); At += Long(I); }
}
FVector FNefesFolk::HandOf(const FCaller& C, float When, bool bLeft) const
{
	const FLook* L = Looks.Find(C.Look); const FForm F = FormOf(C, When); if (!L || L->Holds.IsEmpty()) return C.At.GetLocation() + FVector(0, 0, C.High * .6f);
	const nefes::Move& M = Moves.list[size_t(F.Move)]; const float Row = M.first + F.Part * (M.rows - 1); const int32 I = FMath::Clamp(int32(Row), 0, L->Holds.Num() - 2);
	auto At = [&](int32 K) { const FHolds& H = L->Holds[K]; return Own(bLeft ? H.Left.at(L->Rig.tipL) : H.Right.at(L->Rig.tipR)); };
	return C.At.TransformPosition(FMath::Lerp(At(I), At(I + 1), Row - I));
}
void FNefesFolk::Tick(UNefesTown& T, TConstArrayView<FNefesGuest> Guests, float Dt)
{
	if (Moves.list.empty()) return;
	const float Now = Owner->GetWorld()->GetTimeSeconds();
	const bool bRuns = T.Speed > 0 && !T.bPaused;
	const float Cold = T.Town.winter ? T.Town.weather().cold : T.Town.season() == 3 ? .7f : 0; const APlayerController* Who = Owner->GetWorld()->GetFirstPlayerController(); const FVector Eye = Who && Who->PlayerCameraManager ? Who->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	++Round;
	for (auto& [Name, L] : Looks) L.At.Reset(), L.Numbers.Reset();
	for (FTool& X : Tools) X.At.Reset();
	for (auto& [Good, X] : Loads) X.At.Reset();
	Sacks.Reset(); SackNumbers.Reset(); TArray<FVector> Slips; TArray<TPair<FVector, bool>> Glad;
	TSet<int32> Wishing;
	for (const nefes::Wish& W : T.Town.wishes) Wishing.Add(W.person);
	auto RowOf = [&](int32 Move, float Part) { const nefes::Move& M = Moves.list[size_t(Move)]; return M.first + Part * (M.rows - 1); };
	auto Leg = [](const FLook& L) { return L.Holds.Num() ? L.Rig.leg() : L.High * .0046f; };
	const TArray<FCaller> Before = MoveTemp(Callers); Callers.Reset();
	const int32 WaveR = Id(TEXT("wave")), WaveL = Id(TEXT("wave_left")), Rests = Id(TEXT("stand")); int32 InTurn = 0;
	for (const nefes::Person& P : T.Town.people)
	{
		const bool bKnown = Bodies.Contains(P.id);
		FBody& B = Bodies.FindOrAdd(P.id);
		const FVector2f To(P.x, P.y);
		const float Way = FVector2f::Distance(To, B.At);
		const float Z = T.Town.feet(P) - (P.at == -2 && P.doing == nefes::Doing::Oturuyor && P.speed <= 0 ? .35f : 0);      // on the bench of the hearth the core gives the hips, "bench" wants the ground before it
		if (!bKnown || Way > 2.5f) { B.At = To; B.Z = Z; B.Dir = P.dir; B.Show = P.inside ? 0 : 1; }
		FLook& L = Look(T.Defs, P.folk, LookOf(T, P), P.elder, Old(T, P));
		const float Went = bKnown && Way <= 2.5f ? Way * 2 : 0;       // metres
		const float Size = L.Size * (.95f + .1f * FMath::Frac(P.id * .618f));
		B.At = To; B.Round = Round;
		B.Z = FMath::FInterpTo(B.Z, Z, Dt, 9);
		if (bRuns || Went > 0) B.Goes = FMath::FInterpTo(B.Goes, Went > .0002f ? 1.f : 0.f, Dt, 14);
		B.Dir += FMath::FindDeltaAngleDegrees(B.Dir, P.dir) * (1 - FMath::Exp(-Dt * 7));
		B.Show = FMath::FInterpConstantTo(B.Show, P.inside ? 0.f : 1.f, Dt, 4.5f);
		B.Pick = FMath::FInterpTo(B.Pick, P.id == T.PickedPerson ? 1.f : P.id == T.OverPerson ? .5f : 0.f, Dt, 12);
		// The old movement runs out while the new one comes. The way that was really gone moves the legs: the foot that stands does not slide.
		int32 Move = MoveOf(T, P, B.Goes > .5f, Now);
		// Whoever waves does it for three seconds out of twelve, each in turn and half of them with the left hand: of twenty never more than six have an arm up, and no two beside each other in step. Many arms at once would be a salute.
		if (Move == WaveR) Move = FMath::Frac(Now / 12.6f + InTurn++ * .61803f) > .25f ? Rests : (P.id ^ P.id >> 2) & 1 ? WaveL : WaveR;
		if (B.Move != Move && !(Calls(T, P) && B.Goes < .5f))
		{
			B.Was = B.Move < 0 ? RowOf(Move, 0) : RowOf(B.Move, B.Part); B.Into = B.Move < 0 ? 1 : 0; B.Move = Move;
			B.Part = FMath::Frac(P.id * .381966f) * (Moves.list[size_t(Move)].stride > 0 ? 0 : 1);
		}
		B.Into = FMath::Min(1.f, B.Into + Dt * 4);
		// Whoever calls goes through the forms; when it is over the breath still needs a moment to leave.
		const bool bCalls = Calls(T, P) && B.Goes < .5f; if (bCalls && B.Calls < 0) B.Calls = B.Strength = 0; B.Strength = FMath::Clamp(B.Strength + (bCalls ? Dt * 2 : -Dt * 2.5f), 0.f, 1.f); if (!bCalls && B.Strength <= 0) B.Calls = -1;
		FCaller C;
		if (B.Calls >= 0)
		{
			if (bRuns) B.Calls += Dt * FMath::Min(T.Speed, 2.f);
			C.Person = P.id; C.Breath = P.folk; C.Look = KeyOf(P.folk, LookOf(T, P), P.elder, Old(T, P)); C.Strength = B.Strength; C.Leg = Leg(L) * Size; C.High = L.High * Size;
			for (const nefes::Called& Q : T.Town.called) if (Q.person == P.id) C.Breath = Q.folk, C.Ends = B.Calls + float(Q.shown - T.Town.day) * 360;
			// Three of one breath beside each other go in step with the one who began.
			int32 Same = 0; float First = B.Calls; for (const FCaller& O : Before) if (O.Breath == C.Breath && FVector::Dist2D(O.At.GetLocation(), UNefesTown::Place(To.X, To.Y, 0)) < 1300) ++Same, First = FMath::Max(First, O.Since); if (Same > 2) C.bMany = true, C.Ends += First - B.Calls, B.Calls = First;
			C.Since = B.Calls;
			if (bCalls) { const FForm F = FormOf(C, C.Since); if (B.Move != F.Move) { const bool bFrom = B.Strength < .5f; B.Was = RowOf(B.Move, B.Part); B.Into = bFrom ? 0 : 1; B.Move = F.Move; } B.Part = F.Part; }
		}
		const nefes::Move& M = Moves.list[size_t(Move)];
		if (!bCalls) B.Part += M.stride > 0 && Went > 0 ? Went / (M.stride * Leg(L) * Size) : bRuns && (M.stride == 0 || !ForcedMove.GetValueOnGameThread().IsEmpty()) ? Dt * FMath::Min(T.Speed, 2.f) / M.seconds * (.92f + .16f * FMath::Frac(P.id * .273f)) : 0.f;
		if (!bCalls) B.Part = M.once ? FMath::Min(B.Part, 1.f) : FMath::Frac(B.Part);
		if (B.Show <= 0) continue;

		const FVector Feet = UNefesTown::Place(B.At.X, B.At.Y, B.Z);
		const float Shown = FMath::SmoothStep(0.f, 1.f, B.Show) * Size;
		if (B.Calls >= 0 && B.Show >= 1) C.At = FTransform(FRotator(0, UNefesTown::Yaw(B.Dir) + 180, 0), Feet, FVector(Shown)), Callers.Add(C);
		Put(L, FTransform(FRotator(0, UNefesTown::Yaw(B.Dir) + 180, 0), Feet, FVector(Shown)), B.Move, B.Pick, B.Was, RowOf(B.Move, B.Part), B.Into, P.carries, T.Defs, T.Town.winter && P.carries < 0 && !P.task.there ? P.task.what == nefes::Do::Draw ? TEXT("bucket") : P.task.what == nefes::Do::Fish ? nefes::netter(T.Town, P) ? TEXT("net") : TEXT("rod") : P.task.what == nefes::Do::Gather ? TEXT("basket") : nullptr : nullptr, M.id == "haul" ? B.Z * 100 - WaterBy(T.Town, P.x, P.y) * 100 : 0);
		// Breath stands before the mouth in the cold, for those near enough to be looked at.
		if (Cold > .4f && B.Show >= 1 && FVector::DistSquared(Feet, Eye) < FMath::Square(3000.f) && (B.Puff -= Dt) < 0)
		{
			B.Puff = 2.4f + 1.6f * FMath::FRand(); const int32 Row = FMath::Clamp(int32(RowOf(Move, B.Part)), 0, L.Holds.Num() - 1);
			const FTransform Stands(FRotator(0, UNefesTown::Yaw(B.Dir) + 180, 0), Feet, FVector(Size)); const nefes::Vec H = L.Rig.at[nefes::Head];
			const FVector Mouth = L.Holds.IsEmpty() ? Feet + FVector(0, 0, L.High * .88f) : Stands.TransformPosition(Own(L.Holds[Row].Head.at({ H.x + .13f, H.y, H.z + .07f })));
			FSpark S; S.Kind = ESpark::Smoke; S.At = Mouth; S.Go = FVector3f(Stands.TransformVectorNoScale(FVector(-24, 0, 7))); S.Life = 1.2f + Cold * .5f; S.From = 4; S.To = 20 + 14 * Cold; S.Dye = FColor(226, 232, 240); Sparks->Throw(S);
		}
		if (Wishing.Contains(P.id) && B.Show >= 1) Slips.Add(Feet + FVector(0, 0, L.High * Size + 62));
		if (P.joy > 60 && (P.doing == nefes::Doing::Geziyor || P.doing == nefes::Doing::Sohbette || P.doing == nefes::Doing::Oturuyor || P.doing == nefes::Doing::Senlikte)) Glad.Emplace(Feet, P.doing == nefes::Doing::Senlikte);
	}
	for (auto It = Bodies.CreateIterator(); It; ++It) if (It->Value.Round != Round) It.RemoveCurrent();
	auto Guest = [&](const FNefesGuest& G)
	{
		FLook& L = Look(T.Defs, G.Folk, G.Look, {}, G.Look == 3); const int32 Move = Id(G.Move); const nefes::Move& M = Moves.list[size_t(Move)];
		const float Part = G.Part >= 0 ? G.Part : FMath::Frac(M.stride > 0 ? G.Gone / (M.stride * Leg(L) * L.Size) : (Now + G.Look * 3) / M.seconds), Row = RowOf(Move, Part);
		Put(L, FTransform(FRotator(0, UNefesTown::Yaw(G.Dir) + 180, 0), G.Feet, FVector(L.Size)), Move, 0, Row, Row, 1, G.Good, T.Defs);
	};
	for (const FNefesGuest& G : Guests) Guest(G);
	if (TArray<FString> Words; StripOf.GetValueOnGameThread().ParseIntoArray(Words, TEXT(" ")) >= 3)
		for (int32 F = 0; F < 4; ++F) for (int32 I = 0; I < 10; ++I)
		{
			FNefesGuest G; const FVector2f At(FCString::Atof(*Words[1]) + I * .85f, FCString::Atof(*Words[2]) + F * 1.4f);
			G.Folk = nefes::Folk(F); G.Look = Words.IsValidIndex(3) ? FCString::Atoi(*Words[3]) : F & 1; G.Dir = 90; G.Part = I / 10.f; const FString Name = Words[0]; G.Move = *Name; G.Good = Name.Contains(TEXT("carry")) || Name == TEXT("sledge") ? T.Defs.good(Name == TEXT("carry") ? "su" : F & 1 ? "arpa" : "odun") : -1; G.Feet = UNefesTown::Place(At.X, At.Y, FMath::Max(T.Town.land.heightAt(At.X, At.Y), 0.f)); Guest(G);
		}
	if (TArray<FString> Words, List; FormsOf.GetValueOnGameThread().ParseIntoArray(Words, TEXT(" ")) >= 5)
		for (int32 I = 0, N = Words[3].ParseIntoArray(List, TEXT(",")); I < (N > 1 ? N : 10); ++I)
		{
			FCaller C; C.Person = I; C.Breath = nefes::Folk(FCString::Atoi(*Words[0]) & 3); const FVector2f At(FCString::Atof(*Words[1]) + I % 5 * (List.Num() > 1 ? FCString::Atof(*Words[4]) : 2.5f), FCString::Atof(*Words[2]) + (List.Num() > 1 ? (I & 1) * -1.1f : I / 5 * 3)); const int32 As = List.Num() > 1 || C.Breath == nefes::Folk::Akar ? I & 1 : C.Breath == nefes::Folk::Kaya ? 0 : 1; FLook& L = Look(T.Defs, C.Breath, As, {}, false);
			C.Look = KeyOf(C.Breath, As, {}, false); C.High = L.High; C.Leg = Leg(L); C.Since = List.Num() > 1 ? FCString::Atof(*List[I]) : FCString::Atof(*Words[3]) + I * FCString::Atof(*Words[4]); C.bMany = Words.IsValidIndex(5); C.At = FTransform(FRotator(0, UNefesTown::Yaw(90) + 180, 0), UNefesTown::Place(At.X, At.Y, FMath::Max(T.Town.land.heightAt(At.X, At.Y), 0.f)));
			const FForm F = FormOf(C, C.Since); Callers.Add(C); Put(L, C.At, F.Move, 0, RowOf(F.Move, F.Part), RowOf(F.Move, F.Part), 1, -1, T.Defs);
		}
	for (auto& [Name, L] : Looks) NefesMesh::Set(L.M, L.At, L.Numbers);
	for (FTool& X : Tools) { TArray<float> None; None.SetNumZeroed(X.At.Num() * 5); NefesMesh::Set(X.M, X.At, None); }
	for (auto& [Good, X] : Loads) if (X.M) { TArray<float> None; None.SetNumZeroed(X.At.Num() * 5); NefesMesh::Set(X.M, X.At, None); }
	NefesMesh::Set(Bundles, Sacks, SackNumbers);
	Sparks->Slips(T.bPhoto ? TArray<FVector>() : Slips);
	// A heart or a tune over somebody who is glad. The more there are, the more often, but never a crowd of signs.
	if ((NextSign -= bRuns ? Dt : 0) < 0)
	{
		NextSign = FMath::FRandRange(2.f, 5.f) * 12 / FMath::Clamp(Glad.Num(), 4, 24);
		if (Glad.Num())
		{
			const auto& [Feet, bDances] = Glad[FMath::RandHelper(Glad.Num())];
			FSpark S; S.Kind = bDances || FMath::RandBool() ? ESpark::Note : ESpark::Heart; S.At = Feet + FVector(0, 0, 225); S.Go = FVector3f(0, 0, 45); S.Life = 2.4f; S.From = 34; S.To = 44;
			S.Dye = S.Kind == ESpark::Heart ? FColor(232, 74, 84) : FColor(255, 226, 150);
			Sparks->Throw(S);
		}
	}
}
