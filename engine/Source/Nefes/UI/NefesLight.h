#pragma once
#include "CoreMinimal.h"

class UNefesTown;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;

/** Soft light on the ground, nowhere a tile: the footprint of a building in the hand with the light that falls out of its front door, a path being drawn, yards and the brush that draws them, the place a "why?" speaks of. The HUD lets it live. */
class FNefesLight
{
public:
	void Tick(UNefesTown& T, float Dt);
private:
	/** Value: how bright at a place in tiles, 0 to 1 (half at an edge), and how much of it is the light of a door. */
	void Lay(const UNefesTown& T, int32 Section, FBox2f Box, TFunctionRef<FVector2f(float X, float Y)> Value, const FLinearColor& Dye);
	UProceduralMeshComponent* Mesh = nullptr;              // on an actor of its own: a HUD is hidden, and with it whatever hangs on it
	UMaterialInstanceDynamic* Paint[2] = {};              // what lies there, and what moves with the cursor
	uint32 Shown[2] = {};
	float In[2] = {};
};
