#pragma once
#include "CoreMinimal.h"
#include "Core/Land.h"
#include "GameFramework/Actor.h"
#include "NefesPlants.generated.h"

class ANefesGround;
class UInstancedStaticMeshComponent;

/** What stands on the ground by itself: trees, stones, ice; grass and flowers near the eye; planks over water. */
UCLASS()
class ANefesPlants : public AActor
{
	GENERATED_BODY()
public:
	ANefesPlants();
	/** After the ground has been looked at: `Pieces` of it are new. */
	void Refresh(const ANefesGround& Ground, const TArray<int32>& Pieces, bool bAll);
	/** What has just come up grows. */
	void Grow(float Dt);
	/** One plant stands brighter than the others: the one that was clicked; -1: none. */
	void Light(const TArray<int32>& Which);
	/** Takes away what is gone, before the rest of the land is looked at. */
	void Leave();
	/** One tree in three of the commons is white with blossom in spring. */
	static bool Blossoms(const nefes::Plant& P) { return (P.mesh == "doga_mese" || P.mesh == "doga_hus" || P.mesh == "doga_hurma") && GetTypeHash(FVector2f(P.x, P.y)) % 3 == 0; }
private:
	UInstancedStaticMeshComponent* Many(class UStaticMesh* Mesh, int32 Numbers, float SeenTo, bool bShadow);
	void Carpet(const ANefesGround& Ground, int32 Piece);
	void Planks();
	void Stumps();
	void Float();
public:
	struct FCrag { float X, Y, R, Top; int32 Of; };       // in tiles, the top in metres; Of: 0 ochre of Kaya, 1 limestone of Esin
	static TArray<FCrag> Crags(const nefes::Land& L);
private:
	void Raise(const ANefesGround& Ground);
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Kinds;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Grass;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Flowers;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Boards;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Cut;                 // what is left of felled trees
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Rocks;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Stones;
	UPROPERTY() TObjectPtr<UStaticMesh> Tuft;
	UPROPERTY() TObjectPtr<UStaticMesh> Flower;
	struct FStand { int32 Kind, Nth; float Height, Size; bool bGone; };
	TArray<FStand> Stands;                             // for each plant of the land
	TArray<int32> Bright;
	TMap<FString, int32> Names;                        // which of Kinds
	struct FSprout { int32 Of; float Age; };
	TArray<FSprout> Sprouts;
};
