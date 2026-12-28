#pragma once
#include "CoreMinimal.h"

class AActor;
class UInstancedStaticMeshComponent;
class UNefesTown;

/** What lies and what grows. Heaps of goods as they lie about: wood in rows, boards and stone crosswise, sacks and jars side by side. One sees how much is left without a number. Fields: rows that stand as high as they have grown, green, then ripe; what nobody tends is lower and grey. */
class FNefesPiles
{
public:
	void Begin(AActor* InOwner) { Owner = InOwner; }
	void Tick(UNefesTown& T);
	/** The heaps one sees: for the hand that points at one. */
	struct FLies { int32 Pile; FVector At; FVector2D Half; };      // Half: how far it reaches from there, in cm
	static inline TArray<FLies> Heaps;
private:
	void Grow(UNefesTown& T);
	/** Where people fish and where they gather: a stake with a red band every few paces along the edge, in the middle what says which of the two it is. */
	void Marks(const UNefesTown& T);
	/** The water in an open cistern stands as high as what is left. */
	void Fill(UNefesTown& T);
	struct FKind { UInstancedStaticMeshComponent* M = nullptr; FVector Half = FVector(40); TArray<FTransform> At; TArray<float> Numbers; };
	FKind& Kind(const FString& Model);
	/** Where a model lies there: on the ground, and in deep snow so far above it that one still sees it. Keeps the depth in Snow. */
	FTransform Lies(const UNefesTown& T, const FString& Model, FVector2f At, float Yaw);
	float Snow = 0;
	/** `N` of a model, the lowest layer around `At`; answers how far it reaches from there, in cm. */
	FVector2D Heap(const FString& Model, float N, const FTransform& At, float Lit);
	AActor* Owner = nullptr;
	TMap<FString, FKind> Kinds;
	double Next = 0;
	uint32 Seen = 0, SeenRows = 0;
	UInstancedStaticMeshComponent* Pools = nullptr;
	TArray<UInstancedStaticMeshComponent*> Rows;      // by crop; the actor keeps them
};
