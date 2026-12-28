#pragma once
#include "CoreMinimal.h"
#include "Core/Town.h"
#include "GameFramework/Actor.h"
#include "NefesWater.generated.h"

class ANefesGround;
class UProceduralMeshComponent;

/** Everything that is not solid: sea, river and pools, the lava of the mountain, the clouds below Esin, and the streams that wake with the sources. */
UCLASS()
class ANefesWater : public AActor
{
	GENERATED_BODY()
public:
	ANefesWater();
	/** Metres of the sea of clouds. */
	static constexpr float Clouds = 4.6f;
	void Make(const ANefesGround& Ground);
	/** The pools behind the first `From` have come since: they lie in a piece of their own. */
	void Springs(size_t From);
	virtual void Tick(float Dt) override;
private:
	struct FPart { TArray<FVector> V, Up; TArray<int32> I; TArray<FColor> C; TArray<FVector2D> U; };
	void Quad(FPart& P, float X0, float Y0, float X1, float Y1, float Z, TFunctionRef<FColor(float, float)> Dye);
	void Disc(FPart& P, float X, float Y, float R, float Z, FColor Dye, float Bank = 0);      // Bank: so far its edge may draw back, to where the ground is highest
	/** A band of water over the ground, 4 pieces to a tile; it jumps off a cliff and does not creep down its face. */
	void Band(FPart& P, const std::vector<std::array<float, 2>>& Line, float Half, float Lift, FColor Dye, TFunctionRef<float(float, float)> Height);
	void Put(int32 Section, const FPart& P, const TCHAR* Paint);
	void Streams();
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Soft;
	UPROPERTY() TObjectPtr<const ANefesGround> Floor;
	std::array<bool, 4> Awake{};
};
