#pragma once
#include "CoreMinimal.h"
#include "Core/Town.h"

class AActor;
class FNefesGlow;
class FNefesSparks;
class UInstancedStaticMeshComponent;
class UNefesTown;

/** What the player made and put into the town: lanterns that shine, kites in the air, chimes that swing, cloth, pots, instruments. And the garlands of a festival. */
class FNefesGoods
{
public:
	void Begin(AActor* Owner, FNefesSparks* Sparks, FNefesGlow* Glow);
	void Tick(UNefesTown& T, float Dt);
private:
	struct FThings { UInstancedStaticMeshComponent* M = nullptr; TArray<FTransform> At; TArray<float> Numbers; };
	void Put(const TCHAR* Shape, const FTransform& At, FLinearColor Dye, float Glow, float Hang = 0);
	void Rope(const FVector& From, const FVector& To, float Thick, FLinearColor Dye);
	void Show(UNefesTown& T, const nefes::Building& B, const nefes::Item& I, float Dark);
	void Garlands(UNefesTown& T, float Dark);
	void Air(UNefesTown& T);
	void Laundry(UNefesTown& T);
	AActor* Owner = nullptr;
	FNefesSparks* Sparks = nullptr;
	FNefesGlow* Glow = nullptr;
	TMap<FString, FThings> Shapes, Hung;                // laid out anew every frame; and what hangs on the lines, only when the town changed
	TMap<FString, FThings>* Into = &Shapes;
	int32 Washed = -1;
	TArray<FTransform> Lanterns;                       // of the buildings that have none in their picture: "stands" in data/nokta.json
	float NextLook = 0, NextScent = 0, NextAir = 0, NextFire = 0;
};
