#include "Life/NefesSparks.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Life/NefesMesh.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"

static constexpr int32 Room = 1500, Numbers = 10;

void FNefesSparks::Begin(AActor* InOwner)
{
	Owner = InOwner;
	FNefesShape S;
	S.Face({ FVector3f(0, -50, -50), FVector3f(0, 50, -50), FVector3f(0, 50, 50), FVector3f(0, -50, 50) }, FColor::White);
	UStaticMesh* Square = S.Done(TEXT("Spark"), 500);
	Numbers_ = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/Paint/World"));
	Paint = UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Paint/Spark")), Owner);
	for (UInstancedStaticMeshComponent** M : { &Once, &Always, &Above })
	{
		*M = NefesMesh::Many(Owner, Square, Numbers);
		(*M)->SetMaterial(0, Paint);
		(*M)->SetCastShadow(false);
	}
	Above->SetTranslucentSortPriority(1);
	// The sparks are a ring: the oldest makes room. Those not born yet lie below the valley.
	TArray<FTransform> At; At.Init(FTransform(FVector(0, 0, -5000)), Room);
	TArray<float> Zero; Zero.Init(0, Room * Numbers);
	for (int32 I = 0; I < Room; ++I) Zero[I * Numbers] = -1000, Zero[I * Numbers + 1] = .1f;
	NefesMesh::Set(Once, At, Zero);
}
void FNefesSparks::Write(const FSpark& S, float Born, bool bAgain, TArray<float>& Out) const
{
	Out.Append({ Born, bAgain ? -S.Life : S.Life, S.Go.X, S.Go.Y, S.Go.Z, S.Fall, S.From, S.To, float(S.Kind), float(S.Dye.R * 65536 + S.Dye.G * 256 + S.Dye.B) });
}
void FNefesSparks::Throw(const FSpark& S)
{
	TArray<float> N;
	Write(S, Owner->GetWorld()->GetTimeSeconds() + S.Late, false, N);
	Once->UpdateInstanceTransform(Next, FTransform(S.At), true, false, true);
	Once->SetCustomData(Next, N);
	Next = (Next + 1) % Room;
}
void FNefesSparks::Steady(const TArray<FSpark>& All)
{
	TArray<FTransform> At; TArray<float> N;
	for (const FSpark& S : All)
	{
		At.Add(FTransform(S.At));
		// The beginning comes from the place, not from the clock: when the list is made again, nothing jumps.
		Write(S, -S.Life * (1 + FMath::Frac(FMath::Abs(S.At.X * .137 + S.At.Y * .0731 + S.At.Z * .211))) - S.Late, true, N);
	}
	NefesMesh::Set(Always, At, N);
}
void FNefesSparks::Slips(const TArray<FVector>& Heads)
{
	const FVector Eye = Owner->GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation();
	TArray<FTransform> At; TArray<float> N;
	for (const FVector& H : Heads)
	{
		// Seen from near a small slip is enough.
		const float Size = 24 + 54 * FMath::Min(1.f, FVector::Dist(Eye, H) / 4500);
		FSpark S; S.Kind = ESpark::Wish; S.Life = 1e7; S.From = S.To = Size; S.Dye = FColor(0xD9, 0x8A, 0x1E); At.Add(FTransform(H - FVector(0, 0, (78 - Size) * .8f))); Write(S, -10 - FMath::Frac(At.Num() * .37f), false, N);
	}
	NefesMesh::Set(Above, At, N);
}
void FNefesSparks::Night(float N)
{
	auto Sky = [&](const TCHAR* Name) { return UKismetMaterialLibrary::GetVectorParameterValue(Owner, Numbers_, Name); };
	const FLinearColor Sun = Sky(TEXT("SunColor")) * Sky(TEXT("Sun")).A * .62f + FMath::Lerp(Sky(TEXT("Low")), Sky(TEXT("Top")), .4f) * .62f;
	Paint->SetScalarParameterValue("Night", N);
	Paint->SetVectorParameterValue("Day", Sun);
}

void FNefesSparks::Burst(const FVector& At, FColor Dye, int32 Count, float Wide, ESpark Kind)
{
	for (int32 I = 0; I < Count; ++I)
	{
		FSpark S; S.Kind = Kind; S.At = At; S.Dye = Dye;
		const FVector V = FMath::VRand();
		S.Go = FVector3f(V.X, V.Y, FMath::Abs(V.Z) * 1.3 + .35) * Wide * FMath::FRandRange(.6f, 1.2f);
		S.Fall = Wide * .55f; S.Life = FMath::FRandRange(.9f, 1.8f); S.From = FMath::FRandRange(14.f, 34.f); S.To = 5; S.Late = FMath::FRand() * .18f;
		Throw(S);
	}
}
void FNefesSparks::Dust(const FVector& At, float Wide, float Deep, int32 Count)
{
	for (int32 I = 0; I < Count; ++I)
	{
		// All around the foot of it, outwards.
		const float W = 2 * UE_PI * (I + FMath::FRand()) / Count;
		FSpark S; S.Kind = ESpark::Smoke; S.Dye = FColor(196, 176, 146);
		S.At = At + FVector(FMath::Clamp(FMath::Cos(W) * 1.3f, -1.f, 1.f) * Deep / 2, FMath::Clamp(FMath::Sin(W) * 1.3f, -1.f, 1.f) * Wide / 2, 20);
		S.Go = FVector3f(FMath::Cos(W), FMath::Sin(W), .35f) * FMath::FRandRange(90.f, 190.f); S.Life = FMath::FRandRange(.9f, 1.6f); S.From = 60; S.To = FMath::FRandRange(150.f, 240.f);
		Throw(S);
	}
}
void FNefesSparks::Firework(const FVector& From, FColor Dye)
{
	const float Up = FMath::FRandRange(1.0f, 1.4f), High = FMath::FRandRange(2200.f, 3200.f);
	for (int32 I = 0; I < 12; ++I) { FSpark S; S.At = From + FVector(0, 0, High * I / 12); S.Late = Up * I / 12; S.Life = .5f; S.From = 26; S.To = 6; S.Dye = FColor(255, 214, 150); S.Go = FVector3f(0, 0, 60); Throw(S); }
	const FVector Top = From + FVector(0, 0, High);
	const FColor Other = FColor(FMath::Min(255, Dye.R + 70), FMath::Min(255, Dye.G + 70), FMath::Min(255, Dye.B + 60));
	for (int32 I = 0; I < 64; ++I)
	{
		// Even on a ball, the way seeds sit in a sunflower.
		const float Z = 1 - 2 * (I + .5f) / 64, R = FMath::Sqrt(1 - Z * Z), W = I * 2.39996f;
		FSpark S; S.Kind = I & 1 ? ESpark::Star : ESpark::Ember; S.At = Top; S.Go = FVector3f(FMath::Cos(W) * R, FMath::Sin(W) * R, Z) * 900 * (I % 3 ? 1.f : .6f); S.Fall = 90; S.Life = FMath::FRandRange(1.7f, 2.6f); S.Late = Up; S.From = 95; S.To = 30; S.Dye = I % 3 ? Dye : Other;
		Throw(S);
	}
	FSpark F; F.At = Top; F.Late = Up; F.Life = .35f; F.From = 900; F.To = 1300; F.Dye = Dye; Throw(F);
}
