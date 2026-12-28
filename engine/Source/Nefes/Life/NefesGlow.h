#pragma once
#include "CoreMinimal.h"

/** The light of all lamps on the land, as a picture seen from above (/Game/Paint/Isik, two points a tile): NefesLamps in the shader reads it for the ground, walls and people. Hundreds of lamps cost one look into a picture. */
class FNefesGlow
{
public:
	static constexpr int32 Side = 256;
	/** Twice a second lamps are gathered; whoever has some adds them while bOpen. */
	bool bOpen = false;
	void Open(float Dt) { if ((Next -= Dt) < 0) { Next = .5f; bOpen = true; Light.Init(FVector3f(ForceInitToZero), Side * Side); } }
	/** Reach in metres. */
	void Add(const FVector& At, float Reach, FLinearColor Dye);
	void Close();
private:
	TArray<FVector3f> Light;
	TArray<FColor> Shown;
	float Next = 0;
};
