#pragma once
#include "CoreMinimal.h"
#include "Core/Town.h"
#include "Life/NefesFolk.h"

class AActor;
class FNefesSparks;
class UInstancedStaticMeshComponent;
class UNefesTown;

/** What lives by itself: herds, seals, cats, cranes, jumping fish, birds, the great glider over Esin; and what comes and goes: fishing boats, the ox cart, and the ship, flyer or cart of a visitor. */
class FNefesWild
{
public:
	void Begin(AActor* Owner, FNefesSparks* Sparks);
	void Tick(UNefesTown& T, float Dt);
	void Forget();
	/** Those who row, drive and visit; the folk view draws them with its own people. */
	TArray<FNefesGuest> Guests;
private:
	enum EKind : uint8 { Ox, Goat, Seal, Diver, Glider, Newt, Crane, Cat, Fish, Rowboat, Ship, Flyer, Cart, Bird, Kinds };
	struct FKind { UInstancedStaticMeshComponent* M = nullptr; FVector Size = FVector(100); TArray<FTransform> At; TArray<float> Numbers; };
	/** Those that belong together: `Key` tells one herd from another when the town changes. */
	struct FHerd { int32 Key; EKind Kind; FVector2f Home; float Range; int32 Count; };
	struct FBeast { int32 Key = 0; EKind Kind = Ox; FVector2f Home, At, Goal; float Range = 5, Z = 0, Dir = 0, Walk = 0, Phase = 0, Pose = 0, Graze = 0, Wait = 0; };
	struct FJump { FVector From; float Dir, Age; bool bIn; };
	void Rebuild(UNefesTown& T);
	bool May(const UNefesTown& T, EKind Kind, FVector2f P) const;
	/** A place for this kind near `Home`; Home itself when there is none. */
	FVector2f Near(const UNefesTown& T, EKind Kind, FVector2f Home, float Range);
	void Step(UNefesTown& T, FBeast& B, float Dt);
	void Put(EKind Kind, const FVector& At, const FRotator& Turn, TConstArrayView<float> Numbers, float Size = 1);
	void Visit(UNefesTown& T, float Dt);
	void CartRide(UNefesTown& T, float Dt);
	void Sky(UNefesTown& T, float Dt);
	void Water(UNefesTown& T, float Dt);
	void Pet(UNefesTown& T);
	/** The shortest way over tiles that `Open` allows, from the edge of the map to `To`. */
	TArray<FVector2f> FromOutside(const UNefesTown& T, FVector2f To, bool bSea) const;

	AActor* Owner = nullptr;
	FNefesSparks* Sparks = nullptr;
	FKind Kinds_[Kinds];
	TArray<FBeast> Beasts;
	TArray<FJump> Jumps;
	TArray<FIntPoint> Deep;                    // where fish can jump
	nefes::Dice Dice{ 7 };
	int32 Seen = -1;
	float NextJump = 2, Clock = 0;
	int32 Taps = 0;
	// The visitor's way in, and how far along it is, in tiles.
	EKind Coming = Ship;
	std::string Visitor;
	TArray<FVector2f> Way;
	float Along = 0, RideDir = 0;
	// The ox cart: from tile to tile over the paths.
	FIntPoint CartAt = FIntPoint(-1, -1), CartNext = CartAt;
	float CartPart = 0, CartDir = 0, CartPhase = 0;
};
