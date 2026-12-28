#pragma once
#include "CoreMinimal.h"
#include "Core/Json.h"
#include "GameFramework/Actor.h"
#include "NefesTape.generated.h"

/** -NefesTape=<file.json>: a list of steps the game plays by itself, takes pictures, measures and quits. For looking at things without a player; works in the finished game too. See docs/BANT.md. */
UCLASS()
class ANefesTape : public AActor
{
	GENERATED_BODY()
public:
	ANefesTape();
	virtual void Tick(float Dt) override;
	FString File;
private:
	void Do(const nefes::Json& Step);
	void Tell();
	FVector2D Seen(APlayerController* C, float X, float Y, float High) const;
	nefes::Json Steps;
	int32 At = -1, Warm = 0;
	float Wait = 0;
	TArray<float> Took, Drew, Thought, Slate;                       // of the measure: the whole frame, the graphics card, the game itself, the interface
	double SlateFrom = 0;
	float Measure = 0;
	FString Name, Long;
};
