#pragma once
#include "CoreMinimal.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "GameFramework/Actor.h"
#include "NefesSky.generated.h"

class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialParameterCollection;
class USkyLightComponent;
class UStaticMeshComponent;

/** The hour, the year and the weather: lamp, sky, haze, steam, rain and snow. Tells every material through /Game/Paint/World. */
UCLASS()
class ANefesSky : public AActor
{
	GENERATED_BODY()
public:
	ANefesSky();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	/** Steam, smoke and mist rise where they belong to; once the valley is there. */
	void Breathe(class UTexture2D* Valley, UTexture2D* Signs);
private:
	void Weather(float Dt);
	void Tell(const TCHAR* Name, FLinearColor Value);
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Fog;
	FExponentialHeightFogData Low;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Dome;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Drops;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Puffs;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> DropPaint;
	UPROPERTY() TObjectPtr<class UPostProcessComponent> Line;                 // the drawn line and the mist in the low land
	UPROPERTY() TObjectPtr<UMaterialParameterCollection> Numbers;
	float Cover = .5f, Mist = 0, Lie = 0, Breath = 0;
	FVector4f Awake = FVector4f(0, 0, 0, 0);
	double SeenDay = -1, NextLook = 0;
	bool bLaid = false;                                                       // the core lays the snow, and Lie is the mean of it
	float Laid = 0;
};
