#include "World/NefesCamera.h"
#include "Camera/CameraComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/NefesMode.h"
#include "Game/NefesTown.h"

namespace
{
/** How steeply one looks from so far when nobody chose otherwise. */
float Steep(float Far) { return FMath::GetMappedRangeValueClamped(FVector2f(FMath::Loge(8.f), FMath::Loge(150.f)), FVector2f(13, 44), FMath::Loge(FMath::Max(Far, 1.f))); }
constexpr float Nearest = 7, Farthest = 185;
}

ANefesCamera::ANefesCamera()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = Eye = CreateDefaultSubobject<UCameraComponent>("Eye");
	Eye->bConstrainAspectRatio = false;
	FPostProcessSettings& P = Eye->PostProcessSettings;
	P.bOverride_AutoExposureMethod = P.bOverride_AutoExposureBias = P.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	P.AutoExposureMethod = AEM_Manual; P.AutoExposureBias = 0; P.AutoExposureApplyPhysicalCameraExposure = false;
	P.bOverride_BloomIntensity = P.bOverride_BloomThreshold = P.bOverride_VignetteIntensity = P.bOverride_MotionBlurAmount = true;
	P.BloomThreshold = 1.1f; P.VignetteIntensity = .22f; P.MotionBlurAmount = 0;
	// Deeper shade, a little blue in it.
	P.bOverride_ColorContrast = P.bOverride_ColorSaturation = P.bOverride_ColorGainShadows = true;
	P.ColorContrast = FVector4(1.13, 1.13, 1.13, 1);
	P.bOverride_ColorCorrectionShadowsMax = true;
	Dusk(0);
	// The grain of paper: it stands still (r.FilmGrain.SequenceLength).
	P.bOverride_FilmGrainIntensity = true;
	P.FilmGrainIntensity = .35f;
}
void ANefesCamera::Dusk(float Night)
{
	FPostProcessSettings& P = Eye->PostProcessSettings;
	P.BloomIntensity = Night > .05f ? .45f * Night : 0;      // by day nothing glows, and what is not made costs nothing
	P.ColorGainShadows = FMath::Lerp(FVector4(1, .98, 1.10, 1), FVector4(.80, .98, 1.38, 1), Night); P.ColorSaturation = FMath::Lerp(FVector4(1.04, 1.04, 1.04, 1), FVector4(.88, .88, .88, 1), Night); P.ColorCorrectionShadowsMax = FMath::Lerp(.09f, .22f, Night);
}
void ANefesCamera::Look(float X, float Y, float InFar, float InYaw, float InPitch)
{
	Goal = Now = FVector2f(X, Y); FarGoal = Far = InFar; YawGoal = YawNow = InYaw; PitchGoal = Pitch = InPitch;
	bJump = true; bFlies = false; Stay = 12;
}
void ANefesCamera::Visit(float X, float Y, float InFar) { Goal = FVector2f(X, Y); PitchGoal += Steep(InFar) - Steep(FarGoal); FarGoal = InFar; }

void ANefesCamera::Zoom(float Times, bool bToCursor)
{
	const UNefesTown* T = UNefesTown::Get(this);
	const float To = FMath::Clamp(FarGoal * Times, Nearest, Farthest);
	if (bToCursor && To < FarGoal && T->UnderExact.X >= 0 && T->Follow < 0) Goal += (T->UnderExact - Goal) * (1 - To / FarGoal);
	PitchGoal = FMath::Clamp(PitchGoal + Steep(To) - Steep(FarGoal), 7.f, 80.f);
	FarGoal = To;
}
/** What the player's hands do. True when they did something. */
bool ANefesCamera::Hands(float Dt)
{
	UNefesTown* T = UNefesTown::Get(this);
	ANefesController* C = Cast<ANefesController>(GetController());
	if (!C) return false;
	auto Down = [&](const FKey& A, const FKey& B) { return float(C->IsInputKeyDown(A) || C->IsInputKeyDown(B)); };
	bool bBusy = false;
	FVector2D Mouse = Last;
	int32 W = 1, H = 1;
	C->GetViewportSize(W, H);
	const bool bPlayed = C->Played.X >= 0, bIn = bPlayed || C->GetMousePosition(Mouse.X, Mouse.Y), bOver = C->OnInterface();
	if (bPlayed) Mouse = C->Played * FVector2D(W, H);
	const FVector2D Moved = bIn && bMouse ? Mouse - Last : FVector2D::ZeroVector;
	const bool bControl = C->IsInputKeyDown(EKeys::LeftControl) || C->IsInputKeyDown(EKeys::RightControl);
	FVector2f Go(Down(EKeys::D, EKeys::Right) - Down(EKeys::A, EKeys::Left), bControl ? 0 : Down(EKeys::S, EKeys::Down) - Down(EKeys::W, EKeys::Up));
	const float R = FMath::DegreesToRadians(YawNow), Turned = Down(EKeys::E, EKeys::E) - Down(EKeys::Q, EKeys::Q);
	auto Along = [R](FVector2f D) { return FVector2f(D.X * FMath::Cos(R) - D.Y * FMath::Sin(R), D.X * FMath::Sin(R) + D.Y * FMath::Cos(R)); };

	if (C->WasInputKeyJustPressed(EKeys::RightMouseButton)) bDragged = false, Pulled = 0;
	const bool bRight = C->IsInputKeyDown(EKeys::RightMouseButton) && T->Drawing >= 0, bMiddle = C->IsInputKeyDown(EKeys::MiddleMouseButton);
	if (!bRight && !bMiddle) bPulls = false;
	else if (!bOver && (C->WasInputKeyJustPressed(EKeys::RightMouseButton) || C->WasInputKeyJustPressed(EKeys::MiddleMouseButton))) bPulls = true;
	if (bPulls)
	{
		Pulled += Moved.Size();
		if (Pulled > 5 || bMiddle)
		{
			bDragged = bDragged || bRight;
			if (bMiddle || bControl) { YawGoal += Moved.X * .22f; PitchGoal = FMath::Clamp(PitchGoal + Moved.Y * .16f, 7.f, 80.f); }
			else
			{
				// The ground stays under the cursor.
				const float Metre = 2 * Far * FMath::Tan(FMath::DegreesToRadians(Eye->FieldOfView / 2)) / W / 2;
				const FVector2f D = Along(FVector2f(-Moved.X, -Moved.Y / FMath::Max(FMath::Sin(FMath::DegreesToRadians(Pitch)), .3f)) * Metre);
				Goal += D; Now += D;
			}
			bBusy = bBusy || !Moved.IsNearlyZero();
		}
	}
	else if (bMouse && bIn && Go.IsZero() && !T->bPhoto && (bPlayed || FSlateApplication::Get().IsActive()))
	{
		Go.X += Mouse.X >= W - 2 ? 1 : Mouse.X <= 1 ? -1 : 0; Go.Y += Mouse.Y >= H - 2 ? 1 : Mouse.Y <= 1 ? -1 : 0;
	}
	// Until the mouse has moved once it says nothing.
	if (bIn) { if (!bMouse && !Last.IsZero() && Mouse != Last) bMouse = true; Last = Mouse; }

	const bool bWheel = !bOver && (T->Hand != ENefesHand::Draw || bControl);      // a brush in the hand takes the wheel for itself
	if (bWheel && C->WasInputKeyJustPressed(EKeys::MouseScrollUp)) Zoom(.87f, true), bBusy = true;
	if (bWheel && C->WasInputKeyJustPressed(EKeys::MouseScrollDown)) Zoom(1 / .87f, false), bBusy = true;
	if (const float K = Down(EKeys::PageUp, EKeys::Add) - Down(EKeys::PageDown, EKeys::Subtract); K != 0) Zoom(FMath::Exp(-K * Dt * 1.6f), false), bBusy = true;
	if (Turned != 0) YawGoal += Turned * 75 * Dt, bBusy = true;
	if (!Go.IsZero()) Goal += Along(Go.GetSafeNormal()) * (Far * .42f + 5) * Dt * (C->IsInputKeyDown(EKeys::LeftShift) ? 2.2f : 1), bBusy = true;
	if (!Go.IsZero() || (bRight && bDragged && !bControl && !Moved.IsNearlyZero())) T->Follow = -1;
	return bBusy;
}

/** A slow flight from one pretty place to the next: houses, people, and the corners of the valley themselves. */
void ANefesCamera::Travel(float Dt)
{
	struct FView { float X, Y, Far, Yaw, Pitch; nefes::Folk Of = nefes::Folk::Ortak; };
	// Each in the drawing of the folk whose land it shows (Core/Plan.h).
	static const FView Views[] = { { 64, 63, 34, 20, 20 }, { 72, 8, 46, -8, 15 }, { 112, 14, 62, 52, 13, nefes::Folk::Esin }, { 26, 100, 72, -118, 15 }, { 98, 96, 46, 128, 16, nefes::Folk::Kor }, { 25, 21, 40, -48, 17, nefes::Folk::Kaya }, { 47, 47, 36, -38, 15 }, { 90, 28, 58, 38, 14, nefes::Folk::Esin }, { 66, 74, 105, 4, 21 }, { 30, 82, 60, -64, 14 }, { 113, 112, 74, 128, 14, nefes::Folk::Kor }, { 14, 40, 60, 105, 18, nefes::Folk::Kaya } };
	UNefesTown* T = UNefesTown::Get(this);
	const nefes::Town& W = T->Town;
	if ((Stay -= Dt) <= 0)
	{
		++Places;
		const int32 Kind = Places % 5;
		FView V{ Goal.X, Goal.Y, 40, YawGoal, 18 };
		if (T->Follow >= 0) V.Far = 13, V.Pitch = 12, V.Yaw = YawNow + FMath::FRandRange(-50.f, 50.f);
		else if ((Kind == 1 || Kind == 3) && !W.buildings.empty())
		{
			const nefes::Building& B = W.buildings[size_t(FMath::RandHelper(int32(W.buildings.size())))];
			V = { B.x + 1.f, B.y + 1.f, FMath::FRandRange(20.f, 40.f), YawNow + FMath::FRandRange(-70.f, 70.f), FMath::FRandRange(12.f, 22.f) };
		}
		else
		{
			int32 K = FMath::RandHelper(UE_ARRAY_COUNT(Views));
			if (K == Before) K = (K + 1) % UE_ARRAY_COUNT(Views);
			V = Views[Before = K];
			const nefes::Point P = W.land.out(V.Of, V.X, V.Y);
			V.X = P[0]; V.Y = P[1]; V.Yaw = W.land.plan.of[size_t(V.Of)].back().bearing(V.Yaw);
		}
		Goal = FVector2f(V.X, V.Y); FarGoal = V.Far; PitchGoal = V.Pitch; YawGoal = YawNow + FMath::FindDeltaAngleDegrees(YawNow, V.Yaw);
		Turn = FMath::RandBool() ? 1.1f : -1.1f;
		Stay = FMath::FRandRange(17.f, 24.f);
	}
	YawGoal += Turn * Dt;
	const float Calm = 3.6f;
	FMath::CriticallyDampedSmoothing(Now.X, GoSpeed.X, Goal.X, 0.f, Dt, Calm); FMath::CriticallyDampedSmoothing(Now.Y, GoSpeed.Y, Goal.Y, 0.f, Dt, Calm);
	FMath::CriticallyDampedSmoothing(Far, FarSpeed, FarGoal, 0.f, Dt, Calm); FMath::CriticallyDampedSmoothing(YawNow, YawSpeed, YawGoal, 0.f, Dt, Calm); FMath::CriticallyDampedSmoothing(Pitch, PitchSpeed, PitchGoal, 0.f, Dt, Calm);
}
void ANefesCamera::Tick(float Dt)
{
	Super::Tick(Dt);
	UNefesTown* T = UNefesTown::Get(this);
	if (!T) return;
	Dt = FMath::Min(Dt, .1f);
	const bool bBusy = Hands(Dt);
	if (const nefes::Person* P = T->Follow >= 0 ? T->Town.person(T->Follow) : nullptr)
	{
		if (Far > 26 && FarGoal > 26 && !bBusy) Visit(P->x, P->y, 16);
		Goal = FVector2f(P->x, P->y);
	}
	Goal.X = FMath::Clamp(Goal.X, 1.f, 127.f); Goal.Y = FMath::Clamp(Goal.Y, 1.f, 127.f);
	// Whoever takes the camera during the flight has it for a while.
	if (!T->bPhoto) bFlies = false, Stay = 1.5f;
	else if (bBusy) bFlies = false, Stay = 12;
	else if (!bFlies && (Stay -= Dt) <= 0) bFlies = true;
	if (bFlies) Travel(Dt);
	else
	{
		const float K = 1 - FMath::Exp(-Dt * 8), Z = 1 - FMath::Exp(-Dt * 6);
		Now += (Goal - Now) * K; Far += (FarGoal - Far) * Z; YawNow += (YawGoal - YawNow) * K; Pitch += (PitchGoal - Pitch) * Z;
		GoSpeed = FVector2f::ZeroVector; FarSpeed = YawSpeed = PitchSpeed = 0;
	}

	// It looks at the mean height around the point, so that a cliff does not throw it up and down.
	const nefes::Land& L = T->Town.land;
	auto Ground = [&](float X, float Y) { return X < 0 || Y < 0 || X >= nefes::MapSize || Y >= nefes::MapSize ? L.natural(X, Y) : L.heightAt(X, Y); };
	const float Around = FMath::Clamp(Far * .03f, .4f, 4.f);
	float Mean = 0;
	for (int32 K = 0; K < 8; ++K) Mean += FMath::Max(Ground(Now.X + Around * FMath::Cos(K * .785f), Now.Y + Around * FMath::Sin(K * .785f)), 0.f) / 8;
	Foot = bJump ? Mean : Foot + (Mean - Foot) * (1 - FMath::Exp(-Dt * 4));
	const FRotator Way(-Pitch, YawNow, 0);
	const FVector At = UNefesTown::Place(Now.X, Now.Y, Foot + 1.3f + Far * .012f);
	FVector From = At - Way.Vector() * Far * 100;
	// Over the hills that lie between, and never into the ground.
	float Need = 0;
	for (int32 K = 2; K <= 10; ++K)
	{
		const float S = K / 10.f;
		const FVector P = FMath::Lerp(At, From, S);
		const FVector2f Q = UNefesTown::Tiles(P);
		Need = FMath::Max(Need, float((FMath::Max(Ground(Q.X, Q.Y), 0.f) + .6f + 1.0f * S - P.Z / 100) / S));
	}
	// Nor into a house: it rises over the roofs it comes to, a little before it is there.
	const FVector2f Q = UNefesTown::Tiles(From);
	for (int32 K = 0; K < 9; ++K) Need = FMath::Max(Need, T->Roof(Q.X + (K % 3 - 1) * .7f, Q.Y + (K / 3 - 1) * .7f) + 1.6f - float(From.Z) / 100);
	Lift = bJump ? Need : Lift + (Need - Lift) * (1 - FMath::Exp(-Dt * (Need > Lift ? 7 : 1.6f)));
	bJump = false;
	From.Z += Lift * 100;
	// The lower it stands the more it looks up: what it goes round lies in the lower third then, and the far hills and the sky are above.
	const FRotator Seen = (At - From).Rotation();
	SetActorLocationAndRotation(From, Seen + FRotator(FMath::GetMappedRangeValueClamped(FVector2f(10, 34), FVector2f(8, 0), float(-Seen.Pitch)), 0, 0));
	Eye->SetFieldOfView(FMath::GetMappedRangeValueClamped(FVector2f(8, 40), FVector2f(56, 48), Far));
}
