#pragma once
#include "CoreMinimal.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/** What a spark looks like; the numbers are known to NefesSparkDye in engine/Shaders/NefesLife.ush. */
enum class ESpark : uint8 { Ember, Smoke, Petal, Leaf, Heart, Note, Star, Lamp, Drop, Wish, Firefly, Flame, Coals };

/** A square that turns to the eye and moves by itself in the shader: thrown once, nobody looks after it. Lengths in cm, seconds. */
struct FSpark
{
	ESpark Kind = ESpark::Ember;
	FVector At = FVector::ZeroVector;
	FVector3f Go = FVector3f(ForceInitToZero);
	float Life = 1, From = 20, To = 20, Fall = 0, Late = 0;    // Late: seconds until it begins
	FColor Dye = FColor::White;
};

class FNefesSparks
{
public:
	void Begin(AActor* Owner);
	/** Lives once. */
	void Throw(const FSpark& S);
	/** These begin again and again, `Life` apart: smoke of a chimney, the light of a lamp, fireflies. All of them at once; the list replaces the one before. */
	void Steady(const TArray<FSpark>& All);
	/** The slips above the heads of those who wish for something, set anew every frame. */
	void Slips(const TArray<FVector>& Heads);
	/** 0 by day to 1 at night. The light on smoke, petals and dust comes from the sky (/Game/Paint/World). */
	void Night(float N);
	// ---- small scenes
	void Burst(const FVector& At, FColor Dye, int32 Count, float Wide, ESpark Kind = ESpark::Star);
	void Dust(const FVector& At, float Wide, float Deep, int32 Count);
	void Firework(const FVector& From, FColor Dye);
private:
	void Write(const FSpark& S, float Born, bool bAgain, TArray<float>& Out) const;
	AActor* Owner = nullptr;
	UInstancedStaticMeshComponent* Once = nullptr;
	UInstancedStaticMeshComponent* Always = nullptr;
	UInstancedStaticMeshComponent* Above = nullptr;
	UMaterialInstanceDynamic* Paint = nullptr;
	class UMaterialParameterCollection* Numbers_ = nullptr;
	int32 Next = 0;
};
