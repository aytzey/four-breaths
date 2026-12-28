#pragma once
#include "CoreMinimal.h"
#include "Core/Town.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;

/** Finding models, and what stands there while there is none. */
namespace NefesMesh
{
/** /Game/Mesh/<Name>, or nothing. Models stand on 0, look to -X (the south of the map) and are in cm. */
UStaticMesh* Find(const FString& Name);
/** Many of one model. A missing model is a block of `Metres` in the colour of its folk. Every copy brings numbers along (PerInstanceCustomData, all 0 at first):
 *  Prop and Block: 0 lit windows, 1 luck, 2 height in cm to which it is built (0: all of it), 3 glow because it is picked, 4 snow.
 *  Folk: 0 picked, 1 the row of its movements it comes from, 2 where it is, 3 how much of that (NefesFolk.cpp).  Beast: 0 picked, 1 phase of the walk, 2 how much it walks, 3 pose. */
UInstancedStaticMeshComponent* Many(AActor* Owner, const FString& Name, nefes::Folk Folk, FVector Metres);
/** The same for a mesh made by FNefesShape, with as many numbers as its paint asks for. */
UInstancedStaticMeshComponent* Many(AActor* Owner, UStaticMesh* Mesh, int32 Numbers);
FLinearColor Color(nefes::Folk Folk);
/** Which model of its people somebody has in the calm game (in the new one it is Person::look itself): Person::look says only man, woman, child, old; by the id it is one of several of these, as far as they are modelled (insan_<folk>_0 to _8). */
int32 LookOf(const nefes::Person& P);
/** Whether somebody who looks like this may be seen calling with the whole body (docs/LOOKS.md): nobody whom one would take for somebody else's figure. The elders always. */
bool Calls(nefes::Folk Folk, int32 Look);
/** How high a building is, in metres. */
float High(const nefes::BuildingDef& Def);
/** Puts exactly these there. Fast when the number stays the same. */
void Set(UInstancedStaticMeshComponent* M, const TArray<FTransform>& At, const TArray<float>& Numbers);
}

/** Small things made in the code. Colours are sRGB; a colour with alpha 1 takes the colour of each copy and glows with it, alpha 0 stays as it is. In cm. */
struct FNefesShape
{
	FNefesShape();
	void Face(TConstArrayView<FVector3f> Corners, FColor Dye);           // seen from the side on which the corners go against the clock
	void Box(FVector3f Middle, FVector3f Size, FColor Dye);
	/** Turned on a wheel: X is the radius, Y the height, from below upwards. */
	void Wheel(TConstArrayView<FVector2f> Line, int32 Sides, FColor Dye, FVector3f At = FVector3f(ForceInitToZero));
	/** Paint: the name in /Game/Paint. Around: how far its paint may move it, in cm. */
	UStaticMesh* Done(const TCHAR* Paint, float Around = 0);
private:
	FMeshDescription D;
	FStaticMeshAttributes A;
	FPolygonGroupID G;
};
