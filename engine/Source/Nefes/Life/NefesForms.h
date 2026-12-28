#pragma once
#include "CoreMinimal.h"
#include "Life/NefesFolk.h"

class FNefesGlow;
class FNefesSparks;

/** What answers a trained caller who moves with the whole body (docs/CALLING.md, "How it looks"): a ribbon of water behind the hands, tongues and rings of fire, stone that gets up and hangs heavily, a spiral of whatever the wind carries.
 *  Nothing is remembered here: the way of a hand is read backwards out of its movement (FNefesFolk::HandOf), so that water follows the body exactly and any moment can be looked at by itself. */
class FNefesForms
{
public:
	void Begin(AActor* Owner, FNefesSparks* Sparks, FNefesGlow* Glow);
	void Tick(const UNefesTown& T, const FNefesFolk& Folk, float Dt);
private:
	using FCaller = FNefesFolk::FCaller;
	struct FMany { UInstancedStaticMeshComponent* M = nullptr; TArray<FTransform> At; TArray<float> Numbers; };
	enum EMany : uint8 { Ribbon, Arc, Slab, Boulder, Leaf, Manys };
	void Put(EMany Kind, const FTransform& At, TConstArrayView<float> Numbers) { if (Many[Kind].M) Many[Kind].At.Add(At), Many[Kind].Numbers.Append(Numbers.GetData(), Numbers.Num()); }
	/** Paint along these points; the last one is the head. State: water: how far it is frozen, fire: how far it has burnt out, both 0 to 1; 2 on a ribbon: not water but dust in a wind. */
	void Stroke(EMany Kind, TConstArrayView<FVector> P, float Wide, float State, float Luck, bool bRing = false);
	void Water(const FNefesFolk& Folk, const FCaller& C, float Near);
	void Fire(const FNefesFolk& Folk, const FCaller& C, float Near, float Dt, float Dark);
	void Stone(const FNefesFolk& Folk, const FCaller& C, float Near, float Dt);
	void Wind(const FNefesFolk& Folk, const FCaller& C, float Near, float Dt, int32 Season);
	void Puff(const FVector& At, float Wide, int32 Count, FColor Dye);
	FNefesSparks* Sparks = nullptr;
	FNefesGlow* Glow = nullptr;
	FMany Many[Manys];
};
