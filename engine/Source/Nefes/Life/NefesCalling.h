#pragma once
#include "CoreMinimal.h"
#include "Core/Town.h"

class AActor;
class ANefesGround;
class FNefesGlow;
class FNefesSparks;
class UInstancedStaticMeshComponent;
class UNefesTown;

/** What callers move (docs/CALLING.md, "How it looks"): fire is soft glass that hangs and turns, water a brook on the ground, stone gets up and waddles, wind is only seen in what it carries.
 *  Reads Town::called and what the Keeper's hand holds. Nothing here changes the town. */
class FNefesCalling
{
public:
	void Begin(AActor* Owner, FNefesSparks* Sparks, FNefesGlow* Glow);
	void Tick(UNefesTown& T, float Dt);
	void Forget() { Shows.Empty(); }
private:
	/** A way over the land, smoothed: points in cm, and how far along each of them lies. */
	struct FWay
	{
		TArray<FVector> P; TArray<float> S;
		float Long() const { return S.Num() ? S.Last() : 0; }
		FVector At(float Far) const;
		FVector Go(float Far) const;                     // level, of length 1
	};
	/** One entry of Town::called as it is seen: it is kept until everything has come to rest, also when the core has forgotten it. */
	struct FShow
	{
		nefes::Called C; FWay Way; int32 Points = -1;
		float Age = 0, Gone = -1, Head = 0, Tail = 0;    // seconds at 1x; Gone: since it began to leave; Head, Tail: cm along the way
		float Luck = 0, Next = 0; int32 Step = -1, Round = 0;
		TArray<FVector> Wicks;                           // what the fire hops to
		bool bLand = false;                              // the land waits for it before it shows what has changed
		float Turn0 = 0, Turn1 = 0;                      // a boulder: how it lay, and how it will lie
	};
	/** Things of one kind that are laid out anew in every frame. */
	struct FMany { UInstancedStaticMeshComponent* M = nullptr; TArray<FTransform> At; TArray<float> Numbers; };
	enum EMany : uint8 { Glass, Brook, Frost, Slab, Boulder, Leaf, Hat, Cloth, Manys };

	FVector Floor(float X, float Y) const;               // on the ground as it is drawn, or on the water; tiles
	FVector Floor(const FVector& At) const;
	void Lay(FWay& W, const std::vector<nefes::Spot>& Way) const;
	void Put(EMany Kind, const FTransform& At, TConstArrayView<float> Numbers);
	void Strip(EMany Kind, const FWay& W, float Tail, float Head, float Wide, float Luck, float More = 0);
	/** A lump of soft glass that hangs from `From` (the end of the unseen pipe). */
	void Lump(const FVector& From, const FVector& Hang, float Wide, float Luck, float Dt);
	/** Something heavy walked like a cupboard. Gone: cm it has come; answers the number of the step. */
	int32 Waddle(const FWay& W, float Gone, float Wide, FTransform& At) const;
	void Puff(const FVector& At, float Wide, int32 Count, FColor Dye = FColor(198, 178, 148), float Life = 1.1f);
	void Flock(const FWay& W, float Head, float Spread, int32 Count, float Low, float High, TConstArrayView<FColor> Dyes, float Luck, float Size = 1);
	void Splash(const FVector& At, float Wide, int32 Count);
	void Gust(const FVector& At, const FVector& Go, float Much);

	void Start(UNefesTown& T, FShow& S);
	void Fire(UNefesTown& T, FShow& S, float Dt);
	void Water(UNefesTown& T, FShow& S, float Dt);
	void Stone(UNefesTown& T, FShow& S, float Dt);
	void Wind(UNefesTown& T, FShow& S, float Dt);
	void Hold(UNefesTown& T, float Dt);                  // what hovers at the cursor while the hand holds a calling

	AActor* Owner = nullptr;
	FNefesSparks* Sparks = nullptr;
	FNefesGlow* Glow = nullptr;
	const ANefesGround* Ground = nullptr;
	const UNefesTown* Now = nullptr;
	class UMaterialParameterCollection* World = nullptr;
	FMany Many[Manys];
	TMap<int32, FShow> Shows;                            // by Called::id; -1: the stroke in the hand, before the core has it
	FVector HeldAt = FVector::ZeroVector; float HeldFor = 0;
	FVector4f Blows[2], Warm = FVector4f(0, 0, 0, 0);    // for the grass and the snow
	float Clock = 0, Dark = 0;
	int32 Round = 0;
};
