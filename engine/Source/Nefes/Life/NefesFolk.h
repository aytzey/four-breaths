#pragma once
#include "CoreMinimal.h"
#include "Core/Town.h"
#include "Life/NefesMoves.h"

class AActor;
class FNefesSparks;
class UInstancedStaticMeshComponent;
class UNefesTown;

/** Somebody who is in the picture but not in the town: a rower, a visitor. Move: of data/moves.json. Gone: metres walked so far. Part: held at this moment of the movement (0 to 1); below 0 it goes on. */
struct FNefesGuest { nefes::Folk Folk = nefes::Folk::Kor; int32 Look = 0; FVector Feet; float Dir = 0; const TCHAR* Move = TEXT("stand"); float Gone = 0, Part = -1; int32 Good = -1; };

/** The inhabitants. The core says where they are and what they do; here they get bones (tools/bind.py) and movements (data/moves.json, Life/NefesMoves.h). All moments of all movements lie in one picture for each model, and the picture card puts the corners there (NefesHangs in engine/Shaders/NefesLife.ush).
 *  For looking: console `nefes.Move <id>` lets everybody do that, `nefes.Strip <id> <x> <y>` puts the four peoples there, ten moments beside each other. */
class FNefesFolk
{
public:
	void Begin(AActor* Owner, FNefesSparks* Sparks);
	void Tick(UNefesTown& T, TConstArrayView<FNefesGuest> Guests, float Dt);
	void Forget() { Bodies.Empty(); Callers.Reset(); }
	/** Somebody who calls a breath with the whole body, as Life/NefesForms.cpp wants to know it. Since: seconds since the beginning, Ends: when it is over; High: cm, Leg: metres, as large as it stands there. */
	struct FCaller { int32 Person = 0; nefes::Folk Breath = nefes::Folk::Kor; FTransform At; int32 Look = 0; float High = 175, Leg = .8f, Since = 0, Ends = 1e9f, Strength = 1; bool bMany = false; };
	struct FForm { const std::string* Id = nullptr; int32 Move = 0; float Part = 0, Seconds = 1; bool Is(const char* What) const { return *Id == What; } };
	/** Those of this moment. */
	TArray<FCaller> Callers;
	/** The movement at a time since the beginning: one form begins, some flow into each other, a large one, the last. Several of one breath go in step. */
	FForm FormOf(const FCaller& C, float When) const;
	/** Where the tip of a hand is then, in the world. */
	FVector HandOf(const FCaller& C, float When, bool bLeft) const;
private:
	struct FBody { FVector2f At; float Z = 0, Dir = 0, Goes = 0, Show = 0, Pick = 0; int32 Move = -1; float Part = 0, Was = 0, Into = 1, Calls = -1, Strength = 0; int32 Round = 0; float Puff = 0; };
	/** What a hand holds, or a back: where these bones carry it in each row. */
	struct FHolds { nefes::Mat Left, Right, Chest, Head; };
	struct FLook { UInstancedStaticMeshComponent* M = nullptr; float High = 190, Size = 1; nefes::Rig Rig; TArray<FHolds> Holds; TArray<FTransform> At; TArray<float> Numbers; };
	struct FTool { const TCHAR* Id = nullptr; UInstancedStaticMeshComponent* M = nullptr; int32 Hands = 2; TArray<FTransform> At; };
	FLook& Look(const nefes::Defs& Defs, nefes::Folk Folk, int32 Look, const std::string& Elder, bool bOld);
	int32 MoveOf(const UNefesTown& T, const nefes::Person& P, bool bGoes, float Now) const;
	/** One of them, at this row of its movements, with what is in the hands. Drop: so many cm below the feet the water stands. */
	void Put(FLook& L, const FTransform& At, int32 Move, float Pick, float Was, float Row, float Into, int32 Good, const nefes::Defs& Defs, const TCHAR* Takes = nullptr, float Drop = 0);
	int32 Id(const TCHAR* Move) const { const int32 I = Moves.find(TCHAR_TO_UTF8(Move)); return I < 0 ? 0 : I; }
	AActor* Owner = nullptr;
	FNefesSparks* Sparks = nullptr;
	nefes::Moves Moves;
	TMap<int32, FBody> Bodies;                         // by Person::id
	TMap<int32, FLook> Looks;                          // by folk and look
	TArray<FTool> Tools;
	struct FLoad { UInstancedStaticMeshComponent* M = nullptr; FVector Half; TArray<FTransform> At; };
	TMap<int32, FLoad> Loads;                          // by good: art/mesh/esya_<id>; -2: the sledge
	UInstancedStaticMeshComponent* Bundles = nullptr;  // a sack for goods without a model
	TArray<FTransform> Sacks; TArray<float> SackNumbers;
	int32 Round = 0;
	float NextSign = 3;
};
