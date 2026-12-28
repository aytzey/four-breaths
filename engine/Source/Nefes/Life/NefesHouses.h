#pragma once
#include "CoreMinimal.h"
#include "Core/Town.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AActor;
class FNefesGlow;
class FNefesSparks;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UNefesTown;

/** Buildings: they grow, light up, smoke, and the one in the hand shows where it would stand. */
class FNefesHouses
{
public:
	void Begin(AActor* Owner, FNefesSparks* Sparks, FNefesGlow* Glow);
	void Tick(UNefesTown& T, float Dt);
	void Forget() { Houses.Empty(); Seen = -1; bFresh = true; }
	void Notice(UNefesTown& T, const nefes::Notice& N);
	/** Where its middle stands on the ground, and how it is turned. */
	static FTransform Spot(const nefes::BuildingDef& D, int32 X, int32 Y, int32 Turn, float Height);
	/** 0 by day, 1 when it is dark. */
	static float Dark(float Hour);
private:
	struct FHouse { int32 Def = 0, Index = 0; FTransform At; float Luck = 0, Lit = -1, Cut = -1, Glow = 0, Snow = 0, Since = 100; bool bDone = true, bTurns = false; int32 Round = 0, Lean = 0; FIntRect Tiles; };
	void Rebuild(UNefesTown& T);
	/** Where it stands; one that wears out leans, from a third on, more with every year nobody mends it. */
	static FTransform Stands(const nefes::BuildingDef& D, const nefes::Building& B);
	static int32 LeanOf(const nefes::Building& B) { return FMath::Clamp(int32(B.wear * 9) - 2, 0, 7); }
	void Ghost(UNefesTown& T, float Dt);
	UInstancedStaticMeshComponent* Of(UNefesTown& T, int32 Def);
	void Steady(UNefesTown& T);
	void Shine(UNefesTown& T);
	void Turn(UNefesTown& T, float Dt);
	static void Awake(nefes::Folk Folk, const FVector& At, TArray<struct FSpark>& All);

	AActor* Owner = nullptr;
	FNefesSparks* Sparks = nullptr;
	FNefesGlow* Glow = nullptr;
	TMap<int32, FHouse> Houses;                                         // by Building::id
	TMap<int32, UInstancedStaticMeshComponent*> Kinds;                  // by def; the actor keeps them
	UInstancedStaticMeshComponent* Poles = nullptr;                     // the scaffolding
	UInstancedStaticMeshComponent* Held = nullptr;                      // the ghost
	TMap<FString, UInstancedStaticMeshComponent*> Wheels;               // by model
	float Spin = 0;
	int32 HeldDef = -1, Seen = -1, Round = 0;
	uint32 Marked = 0;
	FVector HeldAt = FVector::ZeroVector;
	float HeldTurn = 0, NextWork = 0, Poled = 0;
	bool bFresh = true;
};
