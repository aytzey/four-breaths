#include "World/NefesLand.h"
#include "Game/NefesTown.h"
#include "World/NefesGround.h"
#include "World/NefesPlants.h"
#include "World/NefesSky.h"
#include "World/NefesWater.h"

ANefesLand::ANefesLand() { PrimaryActorTick.bCanEverTick = true; }
void ANefesLand::BeginPlay()
{
	Super::BeginPlay();
	UWorld* W = GetWorld();
	Ground = W->SpawnActor<ANefesGround>(); Water = W->SpawnActor<ANefesWater>(); Plants = W->SpawnActor<ANefesPlants>(); Sky = W->SpawnActor<ANefesSky>();
	UNefesTown::Get(this)->Renewed.AddWeakLambda(this, [this] { Seen = -1; });
}
void ANefesLand::Tick(float Dt)
{
	Super::Tick(Dt);
	const UNefesTown* Town = UNefesTown::Get(this); const nefes::Town& T = Town->Town;
	Plants->Light(!Town->HandTrees.IsEmpty() ? Town->HandTrees : Town->PickedSpot.Plant >= 0 ? TArray<int32>{ Town->PickedSpot.Plant } : TArray<int32>());
	Plants->Grow(Dt * (Town->bPaused ? 0 : Town->Speed));
	const int32 Now = T.version;
	if (const bool bRuns = T.source[size_t(nefes::Folk::Kaya)]; bRuns != bFlowers && Seen >= 0)
	{
		bFlowers = bRuns;
		TArray<int32> All;
		for (int32 K = 0; K < ANefesGround::Pieces * ANefesGround::Pieces; ++K) All.Add(K);
		Plants->Refresh(*Ground, All, false);
	}
	if (Seen == Now) return;
	// One frame later, so that a calling can say that its work is still on the way. What it took from its place is gone at once.
	if (Seen >= 0 && Heard != Now) { Heard = Now; Plants->Leave(); return; }
	if (Seen >= 0 && Town->LandWaits == Now) return;
	const double Began = FPlatformTime::Seconds();
	const bool bAll = Seen < 0;
	Seen = Now;
	Plants->Refresh(*Ground, Ground->Refresh(bAll), bAll);
	if (bAll) Water->Make(*Ground), Sky->Breathe(Ground->Valley, Ground->Signs); else if (Pools != T.land.pools.size()) Water->Springs(Pools0);
	Pools = T.land.pools.size(); if (bAll) Pools0 = Pools;
	if (const double Took = (FPlatformTime::Seconds() - Began) * 1000; Took > 25) UE_LOG(LogNefes, Display, TEXT("land: %.0f ms%s"), Took, bAll ? TEXT(" for the whole valley") : TEXT(""));
}
