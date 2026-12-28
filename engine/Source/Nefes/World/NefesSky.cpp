#include "World/NefesSky.h"
#include <algorithm>
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Game/NefesTown.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "World/NefesCamera.h"
#include "World/NefesPlants.h"
#include "World/ValleyShape.h"
#include "World/NefesWater.h"

using namespace nefes;
namespace
{
/** What the light is at some hours; between them it glides. Night is blue and never dark. */
struct FHour { float At; FLinearColor Sun; float Power; FLinearColor Air; float Fill; FLinearColor Top, Low; float Night, Haze; };
const FHour Hours[] = {
	{ 0, { .52f, .64f, .98f }, 1.4f, { .40f, .50f, .92f }, .74f, { .016f, .034f, .098f }, { .060f, .118f, .265f }, 1, 1 },
	{ 4.7f, { .52f, .64f, .98f }, 1.25f, { .40f, .50f, .92f }, .76f, { .016f, .036f, .120f }, { .075f, .115f, .250f }, 1, 1.4f },
	{ 5.6f, { .95f, .60f, .55f }, .9f, { .50f, .52f, .95f }, .95f, { .10f, .15f, .36f }, { .55f, .40f, .44f }, .55f, 2.2f },
	{ 6.6f, { 1, .68f, .48f }, 2.7f, { .56f, .58f, .96f }, .95f, { .20f, .29f, .52f }, { .92f, .66f, .54f }, .12f, 2.4f },
	{ 8.2f, { 1, .87f, .71f }, 3.0f, { .60f, .68f, 1 }, .84f, { .19f, .35f, .62f }, { .78f, .76f, .72f }, 0, 1.0f },
	{ 12, { 1, .93f, .80f }, 3.15f, { .62f, .68f, 1 }, .74f, { .17f, .34f, .60f }, { .62f, .73f, .80f }, 0, .30f },
	{ 15.5f, { 1, .89f, .73f }, 3.1f, { .62f, .65f, 1 }, .80f, { .18f, .33f, .58f }, { .73f, .72f, .69f }, 0, .45f },
	{ 17.8f, { 1, .77f, .55f }, 2.9f, { .60f, .58f, 1 }, .92f, { .22f, .29f, .53f }, { .90f, .67f, .52f }, 0, .9f },
	{ 19, { 1, .52f, .34f }, 2.4f, { .50f, .48f, .95f }, .92f, { .17f, .18f, .41f }, { .84f, .46f, .40f }, .35f, 1.4f },
	{ 19.9f, { .75f, .45f, .60f }, .8f, { .38f, .42f, 1 }, .82f, { .040f, .070f, .24f }, { .38f, .24f, .38f }, .8f, 1.2f },
	{ 21, { .52f, .64f, .98f }, 1.4f, { .40f, .50f, .92f }, .76f, { .016f, .034f, .098f }, { .070f, .126f, .275f }, 1, 1 },
	{ 24, { .52f, .64f, .98f }, 1.4f, { .40f, .50f, .92f }, .74f, { .016f, .034f, .098f }, { .060f, .118f, .265f }, 1, 1 } };
FHour HourAt(float H)
{
	int32 K = 0;
	while (H >= Hours[K + 1].At) ++K;
	const FHour &A = Hours[K], &B = Hours[K + 1];
	const float T = FMath::SmoothStep(A.At, B.At, H);
	auto Mix = [T](auto X, auto Y) { return FMath::Lerp(X, Y, T); };
	return { H, Mix(A.Sun, B.Sun), Mix(A.Power, B.Power), Mix(A.Air, B.Air), Mix(A.Fill, B.Fill), Mix(A.Top, B.Top), Mix(A.Low, B.Low), Mix(A.Night, B.Night), Mix(A.Haze, B.Haze) };
}
/** Towards the lamp: the sun from east over south to west, the moon the same way at night. */
FVector LampAt(float H)
{
	const bool bDay = H > 5.2f && H < 20.1f;
	const float T = bDay ? (H - 5.2f) / 14.9f : FMath::Fmod(H + 3.9f, 24.f) / 9.1f, A = PI * (.06f + .88f * T), Up = FMath::DegreesToRadians(bDay ? 13 + 34 * FMath::Sin(PI * T) : 46.f);
	return FVector(-FMath::Sin(A) * FMath::Cos(Up), FMath::Cos(A) * FMath::Cos(Up), FMath::Sin(Up));
}
}

ANefesSky::ANefesSky()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
	auto Hang = [&](USceneComponent* C) { C->SetupAttachment(RootComponent); };
	Hang(Sun = CreateDefaultSubobject<UDirectionalLightComponent>("Sun"));
	Hang(Sky = CreateDefaultSubobject<USkyLightComponent>("Sky"));
	Hang(Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>("Fog"));
	Hang(Dome = CreateDefaultSubobject<UStaticMeshComponent>("Dome"));
	Hang(Drops = CreateDefaultSubobject<UStaticMeshComponent>("Drops"));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->DynamicShadowCascades = 2; Sun->CascadeDistributionExponent = 2.2f; Sun->ShadowBias = .6f; Sun->ShadowSlopeBias = .6f; Sun->ShadowAmount = 1;
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->bRealTimeCapture = false; Sky->SourceType = SLS_SpecifiedCubemap;
	Sky->bLowerHemisphereIsBlack = true; Sky->LowerHemisphereColor = FLinearColor(.42f, .30f, .20f);      // what the ground throws back
	Fog->SetFogHeightFalloff(.035f); Fog->SetFogMaxOpacity(.96f); Fog->SetFogCutoffDistance(295000);
	// Mist that fills the low land in the distance, so that every ridge stands before a lighter one.
	Low.FogHeightFalloff = .9f; Low.FogHeightOffset = 0;
	Fog->SetDirectionalInscatteringExponent(5); Fog->SetDirectionalInscatteringStartDistance(12000);
	for (UStaticMeshComponent* M : { Dome.Get(), Drops.Get() }) { M->SetCollisionEnabled(ECollisionEnabled::NoCollision); M->SetCastShadow(false); }
}
void ANefesSky::BeginPlay()
{
	Super::BeginPlay();
	Numbers = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Paint/World"));
	Sky->SetCubemap(LoadObject<UTextureCube>(nullptr, TEXT("/Engine/EngineResources/GrayLightTextureCube")));
	Dome->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere")));
	Dome->SetWorldScale3D(FVector(6000));
	Dome->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Sky")));
	// Rain and snow are one cloud of little leaves that follows the eye; its material lets them fall.
	FValleyShape S;
	FRandomStream Luck(5);
	for (int32 K = 0; K < 1500; ++K)
	{
		const FVector3f O(Luck.FRand() * 100, Luck.FRand() * 100, Luck.FRand() * 100);
		S.Leaf(O, FLinearColor(Luck.FRand(), Luck.FRand(), Luck.FRand(), 1));
	}
	Drops->SetStaticMesh(S.Build(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Drops")), 1e6f));
	DropPaint = Drops->CreateAndSetMaterialInstanceDynamic(0);
	Drops->SetVisibility(false);
}
void ANefesSky::Breathe(UTexture2D* Valley, UTexture2D* Signs)
{
	if (!Line)
	{
		UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Line")), this);
		Paint->SetTextureParameterValue("Floor", Valley); Paint->SetTextureParameterValue("Signs", Signs);
		Line = NewObject<UPostProcessComponent>(this);
		Line->Settings.AddBlendable(Paint, 1);
		Line->SetupAttachment(RootComponent); Line->RegisterComponent();
	}
	const Land& L = UNefesTown::Get(this)->Town.land;
	if (!Puffs)
	{
		FValleyShape S;
		S.Leaf(FVector3f(0, 0, 0), FLinearColor::White);
		Puffs = NewObject<UInstancedStaticMeshComponent>(this);
		Puffs->SetupAttachment(RootComponent);
		Puffs->SetCollisionEnabled(ECollisionEnabled::NoCollision); Puffs->SetCastShadow(false); Puffs->SetNumCustomDataFloats(5);
		Puffs->SetStaticMesh(S.Build(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Puff")), 3000));
		Puffs->RegisterComponent();
	}
	Puffs->ClearInstances();
	Dice D(31);
	// phase, size and rise in metres, kind: 0 steam of the hot pools, 1 smoke of the mountain, 2 mist of the morning, 3 spray of a fall, 4 a cloud that stays, 5 a bank of mist that stays; whose source has to be awake (1 to 4, 0: always there).
	auto Add = [&](float X, float Y, float Z, float Size, float Rise, float Kind, float Whose = 0) { const int32 I = Puffs->AddInstance(FTransform(UNefesTown::Place(X, Y, Z)), true); Puffs->SetCustomData(I, TArray<float>{ D.unit(), Size, Rise, Kind, Whose }); };
	for (const Pool& P : L.pools) if (P.folk == Folk::Kor) for (int32 K = 0; K < 10; ++K) { const float A = D.unit() * 6.28f, R = D.unit() * P.r * .8f; Add(P.x + FMath::Cos(A) * R, P.y + FMath::Sin(A) * R, P.z + .3f, D.between(1.2f, 2.2f), D.between(3, 6), 0); }
	const Point Mountain = L.mountain(), Fall = L.course(-8.4f);
	const float Top = L.natural(Mountain[0], Mountain[1]);
	for (int32 K = 0; K < 12; ++K) Add(Mountain[0] + D.between(-2, 2), Mountain[1] + D.between(-2, 2), Top + 6, D.between(7, 11), D.between(34, 52), 1);
	for (int32 K = 0; K < 200 && Puffs->GetInstanceCount() < 104; ++K) { const float U = D.between(10, 120), V = D.between(-6, 120); const Point Q = L.out(Folk::Ortak, U, V); const float X = Q[0], Y = Q[1], H = L.natural(X, Y); if (L.river(X, Y) < 8 && H < 3) Add(X, Y, 1.8f, D.between(9, 16), 1.5f, 2); }
	for (const ANefesPlants::FCrag& C : ANefesPlants::Crags(L)) for (int32 K = 0; K < 2; ++K) Add(C.X + D.between(-1, 1) * C.R * 2.2f, C.Y + D.between(-1, 1) * C.R * 2.2f, FMath::Max(L.natural(C.X, C.Y), 2.f) + D.between(2, 9), C.R * D.between(4, 6), 0, 5);
	for (int32 K = 0; K < 6; ++K) Add(Fall[0] + D.between(-1.8f, 1.8f), Fall[1] + (L.plan.hand ? 0 : D.between(-1.8f, 1.8f)), .5f, D.between(2, 3.5f), 4, 3);
	// What wakes with the sources: steam along the warm streams, spray where the falls land, and a bridge of clouds from the cliff to the pillars.
	for (const Stream& S : L.streams)
		for (size_t K = 1; K < S.line.size(); ++K)
		{
			const auto &A = S.line[K - 1], &B = S.line[K];
			const float Drop = L.natural(A[0], A[1]) - L.natural(B[0], B[1]);
			if (S.folk == Folk::Kor && K % 3 == 0) Add(B[0], B[1], L.natural(B[0], B[1]) + .3f, D.between(1, 1.8f), D.between(2.5f, 4.5f), 0, 1);
			if (Drop > 2) for (int32 E = 0; E < 3; ++E) Add(B[0] + D.between(-.4f, .4f), B[1] + D.between(-.4f, .4f), L.natural(B[0], B[1]) + .4f, D.between(1.2f, 2), 2.5f, 3, 1 + float(S.folk));
		}
	for (const auto& Span : L.plan.spans)
	{
		const Point From = L.out(Folk::Esin, Span[0][0], Span[0][1]), To = L.out(Folk::Esin, Span[1][0], Span[1][1]);
		const float V[4] = { From[0], From[1], To[0], To[1] };
		const int32 N = int32(FVector2f(V[2] - V[0], V[3] - V[1]).Size() * .9f);
		const float Za = FMath::Max(L.natural(V[0], V[1]), 6.f), Zb = FMath::Max(L.natural(V[2], V[3]), 6.f);
		for (int32 K = 0; K <= N; ++K) { const float T = float(K) / N; Add(FMath::Lerp(V[0], V[2], T) + D.between(-.3f, .3f), FMath::Lerp(V[1], V[3], T) + D.between(-.3f, .3f), FMath::Lerp(Za, Zb, T) + 3.2f * FMath::Sin(PI * T) + .4f, D.between(2.4f, 3.4f), .2f, 4, 4); }
	}
	Puffs->MarkRenderInstancesDirty();
}
void ANefesSky::Tell(const TCHAR* Name, FLinearColor Value) { UKismetMaterialLibrary::SetVectorParameterValue(this, Numbers, Name, Value); }

/** Two or three changes of weather a day, the same for the same town; they come and go slowly. */
void ANefesSky::Weather(float Dt)
{
	UNefesTown* T = UNefesTown::Get(this);
	const double Day = T->Town.day;
	const float S = float(FMath::Fmod(Day, 20.0) / 5), H = T->Town.hour();
	const int32 Part = int32(Day * 2.5);
	Dice D(T->Town.seed * 131 + uint32(Part) * 2654435761u); D.next(); D.next();
	const float Luck = D.unit(), Wet = Part < 3 ? 0 : S < 1 ? .22f : S < 2 ? .10f : S < 3 ? .30f : .42f;
	bool bFalls = Luck < Wet, bWinter = S > 3.05f || (S < .06f && Day > 6);
	// In the new game the core makes the weather, since people freeze in it.
	const nefes::Weather Now = T->Town.weather();
	if (T->Town.winter) bFalls = Now.rain > .02f, bWinter = Now.cold > .5f;
	const float Clouds = bFalls ? .95f : D.between(.25f, .75f);
	const float Far = FMath::Abs(float(Day - SeenDay));
	SeenDay = Day;
	// After a jump in time the weather is simply there.
	const float K = Far > .02f ? 1 : 1 - FMath::Exp(-Dt * FMath::Max(T->Speed, .3f) / 9);
	auto Go = [K](float& V, float To) { V += (To - V) * K; };
	// A breeze that was called wakes everything that hangs or turns in the wind.
	const bool bBreeze = std::any_of(T->Town.called.begin(), T->Town.called.end(), [&](const nefes::Called& C) { return C.person < 0 && C.calling >= 0 && T->Town.day < C.until && T->Defs.callings[size_t(C.calling)].id == "taze_esinti"; });
	const float Hard = T->Town.winter ? FMath::Clamp(.3f + Now.rain, 0.f, 1.f) : 1; Go(T->Rain, bFalls && !bWinter ? Hard : 0); Go(T->Snow, bFalls && bWinter ? Hard : 0); Go(T->Wind, FMath::Max(T->Town.winter ? Now.wind : .28f + .45f * D.unit() + (bFalls ? .2f : 0), bBreeze ? .85f : 0)); Go(Cover, Clouds);
	Go(Mist, FMath::SmoothStep(4.f, 5.6f, H) * (1 - FMath::SmoothStep(7.4f, 9.2f, H)) * (bFalls ? .5f : 1) + .25f * T->Rain);
	// What lies on roofs, trees and beyond the map is the mean of what the core has laid; the ground of the map knows it for each place (NefesGround, Sign).
	if (const double Clock = FPlatformTime::Seconds(); Clock > NextLook)
	{
		const std::vector<float>& Deep = T->Town.fields.snow; float Sum = 0; NextLook = Clock + 1;
		for (float V : Deep) Sum += 1 - FMath::Exp(-10 * V);
		// shortcut: until a core lays snow for the first time the season does; goes when fields.snow is filled on every day of winter.
		bLaid = Sum > 0 || (bLaid && T->Town.winter); Laid = Deep.empty() ? 0 : Sum / Deep.size();
	}
	Go(Lie, bLaid ? Laid * 1.05f : S > 3 ? FMath::SmoothStep(3.02f, 3.35f, S) * .78f : Day > 6 ? .78f * (1 - FMath::SmoothStep(0.f, .22f, S)) : 0);
	const float Fall = FMath::Max(T->Rain, T->Snow);
	Drops->SetVisibility(Fall > .02f);
	// How they fall: metres a second, half width and half length in metres, how much they sway.
	const bool bRain = T->Rain > T->Snow;
	DropPaint->SetVectorParameterValue("Dye", bRain ? FLinearColor(.62f, .74f, .88f, Fall) : FLinearColor(.95f, .97f, 1, Fall));
	DropPaint->SetVectorParameterValue("Move", bRain ? FLinearColor(17, .010f, .34f, 0) : FLinearColor(1.5f, .035f, .035f, .9f));
}
void ANefesSky::Tick(float Dt)
{
	Super::Tick(Dt);
	const UNefesTown* T = UNefesTown::Get(this);
	Weather(Dt);
	const Town& W = T->Town;
	const float S = float(FMath::Fmod(W.day, 20.0) / 5), Dull = FMath::Max(T->Rain, T->Snow) * .75f;
	FHour H = HourAt(W.hour());
	const FVector Lamp = LampAt(W.hour());
	const float Gray = H.Low.GetLuminance();
	H.Low = FMath::Lerp(H.Low, FLinearColor(Gray * .82f, Gray * .90f, Gray), Dull); H.Top = FMath::Lerp(H.Top, H.Low * .7f, Dull * .8f);
	H.Power *= 1 - Dull * .62f; H.Fill *= 1 + Dull * .25f;
	Sun->SetWorldRotation((-Lamp).Rotation());
	Sun->SetIntensity(H.Power); Sun->SetLightColor(H.Sun);
	Sky->SetIntensity(H.Fill); Sky->SetLightColor(H.Air);
	// Near the ground the shadows are sharp, from far they reach far.
	ANefesCamera* Look = GetWorld()->GetFirstPlayerController() ? Cast<ANefesCamera>(GetWorld()->GetFirstPlayerController()->GetPawn()) : nullptr;
	const APlayerCameraManager* Eye = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->PlayerCameraManager.Get() : nullptr;
	const float Away = Eye ? FMath::Clamp(float(Eye->GetCameraLocation().Z) * 2.6f + 4000, 7000.f, 34000.f) : 16000;
	if (FMath::Abs(Sun->DynamicShadowDistanceMovableLight / Away - 1) > .06f) Sun->SetDynamicShadowDistanceMovableLight(Away);
	// What one looks at is clear; behind it every ridge is a step paler and bluer.
	Fog->SetStartDistance(FMath::Max(Look ? Look->Far * 115 : 0, 3500.f));
	Fog->SetFogDensity(.012f * (1 + H.Haze) * (1 + Dull * .8f)); Low.FogDensity = .045f * (1 + H.Haze) * (1 + Mist); Fog->SetSecondFogData(Low); Fog->SetFogInscatteringColor(FMath::Lerp(H.Low, H.Top, .38f) * FLinearColor(1, 1.06f, 1.16f));
	Fog->SetDirectionalInscatteringColor(H.Sun * H.Power * .07f * (1 - H.Night));

	Tell(TEXT("Sun"), FLinearColor(Lamp.X, Lamp.Y, Lamp.Z, H.Power / 5));
	Tell(TEXT("SunColor"), FLinearColor(H.Sun.R, H.Sun.G, H.Sun.B, H.Night)); Tell(TEXT("Top"), FLinearColor(H.Top.R, H.Top.G, H.Top.B, H.Night)); Tell(TEXT("Low"), FLinearColor(H.Low.R, H.Low.G, H.Low.B, Cover));
	Tell(TEXT("Year"), FLinearColor(1 - FMath::SmoothStep(.8f, 1.2f, S), 0, FMath::SmoothStep(1.95f, 2.45f, S) * (1 - FMath::SmoothStep(3.05f, 3.4f, S)), Lie));
	Tell(TEXT("Air"), FLinearColor(T->Wind, T->Rain, T->Snow, Mist));
	for (int32 K = 0; K < 4; ++K) Awake[K] += ((W.source[size_t(K)] ? 1.f : 0.f) - Awake[K]) * (1 - FMath::Exp(-Dt * .4f));
	Tell(TEXT("Awake"), FLinearColor(Awake[0], Awake[1], Awake[2], Awake[3]));
	const float K = 1 - FMath::Exp(-Dt * 6);
	Breath += ((T->bBreathView ? 1.f : 0.f) - Breath) * K;
	if (Look) Look->Dusk(H.Night);
	if (Eye) { const FVector E = Eye->GetCameraLocation(); const FVector2D D = FVector2D(Eye->GetCameraRotation().Vector()).GetSafeNormal(); Tell(TEXT("Eye"), FLinearColor(E.X, E.Y, D.X, D.Y)); }
	Tell(TEXT("Breath"), FLinearColor(Breath, Look ? Look->Far * 100 : 0, W.fields.damp.empty() ? 0 : bLaid ? 2 : 1, 0));
}
