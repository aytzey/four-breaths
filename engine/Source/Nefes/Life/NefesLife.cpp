#include "Life/NefesLife.h"
#include "Game/NefesTown.h"

ANefesLife::ANefesLife() { PrimaryActorTick.bCanEverTick = true; RootComponent = CreateDefaultSubobject<USceneComponent>("Root"); }
void ANefesLife::BeginPlay()
{
	Super::BeginPlay();
	UNefesTown* T = UNefesTown::Get(this);
	Sparks.Begin(this);
	Houses.Begin(this, &Sparks, &Glow);
	Folk.Begin(this, &Sparks);
	Forms.Begin(this, &Sparks, &Glow);
	Wild.Begin(this, &Sparks);
	Goods.Begin(this, &Sparks, &Glow);
	Piles.Begin(this);
	Calling.Begin(this, &Sparks, &Glow);
	T->Renewed.AddWeakLambda(this, [this] { Houses.Forget(); Folk.Forget(); Wild.Forget(); Calling.Forget(); });
	T->Noticed.AddWeakLambda(this, [this, T](const nefes::Notice& N) { Houses.Notice(*T, N); });
}
void ANefesLife::Tick(float Dt)
{
	Super::Tick(Dt);
	UNefesTown* T = UNefesTown::Get(this);
	Glow.Open(Dt);
	Houses.Tick(*T, Dt);
	Goods.Tick(*T, Dt);
	Piles.Tick(*T);
	Calling.Tick(*T, Dt);
	Wild.Tick(*T, Dt);
	Folk.Tick(*T, Wild.Guests, Dt);
	Forms.Tick(*T, Folk, Dt);      // it reads the hands of this moment, and its fires still add to the light
	Glow.Close();
}
