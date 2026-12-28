#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Life/NefesCalling.h"
#include "Life/NefesFolk.h"
#include "Life/NefesForms.h"
#include "Life/NefesGlow.h"
#include "Life/NefesGoods.h"
#include "Life/NefesHouses.h"
#include "Life/NefesPiles.h"
#include "Life/NefesSparks.h"
#include "Life/NefesWild.h"
#include "NefesLife.generated.h"

/** Everything that stands and walks on the land. Each part looks after its own; the actor only holds them and their components. */
UCLASS()
class ANefesLife : public AActor
{
	GENERATED_BODY()
public:
	ANefesLife();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
private:
	FNefesSparks Sparks;
	FNefesGlow Glow;
	FNefesHouses Houses;
	FNefesFolk Folk;
	FNefesForms Forms;
	FNefesWild Wild;
	FNefesGoods Goods;
	FNefesPiles Piles;
	FNefesCalling Calling;
};
