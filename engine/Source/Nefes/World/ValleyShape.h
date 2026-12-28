#pragma once
#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMesh;

/** Small models made of a few triangles in the engine: blades of grass, planks, and what stands for a plant whose model is not there. Centimetres, colours linear. */
struct FValleyShape
{
	TArray<FVector3f> P, N;
	TArray<FVector4f> C;
	TArray<FVector2f> U;                          // one for each corner of each triangle
	void Tri(const FVector3f (&V)[3], const FVector3f (&Up)[3], const FLinearColor (&Dye)[3], const FVector2f (&Uv)[3]);
	void Flat(FVector3f A, FVector3f B, FVector3f D, FLinearColor Dye);
	/** Two triangles in one place whose material spreads them out: uv -1 to 1 are its corners. */
	void Leaf(FVector3f At, FLinearColor Dye);
	void Box(FVector3f Mid, FVector3f Half, FLinearColor Dye);
	/** A knobbly stone, dark below, light on top. */
	void Stone(FVector3f Mid, FVector3f Half, FLinearColor Low, FLinearColor High, int32 Seed);
	/** `Room`: how far a material may move its corners. */
	UStaticMesh* Build(UMaterialInterface* Paint, float Room = 0) const;
	/** A pillar of rock with clefts and a green top, 1 m high and about 1 m from its middle to its side; colours are those of the ground's tint. */
	static UStaticMesh* Crag(UMaterialInterface* Paint, int32 Seed);
	/** The model of a plant, or something of about its shape and colour. */
	static UStaticMesh* Plant(const FString& Name);
};
