#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NefesLand.generated.h"

class ANefesGround;
class ANefesPlants;
class ANefesSky;
class ANefesWater;

/** The valley itself: puts ground, water, plants and sky on the stage and tells them when the town has changed the land. */
UCLASS()
class ANefesLand : public AActor
{
	GENERATED_BODY()
public:
	ANefesLand();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
private:
	UPROPERTY() TObjectPtr<ANefesGround> Ground;
	UPROPERTY() TObjectPtr<ANefesWater> Water;
	UPROPERTY() TObjectPtr<ANefesPlants> Plants;
	UPROPERTY() TObjectPtr<ANefesSky> Sky;
	int32 Seen = -1, Heard = -1;
	size_t Pools = 0, Pools0 = 0;                      // so many are drawn; so many were there when the valley was made
	bool bFlowers = false;
};
