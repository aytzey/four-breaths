#pragma once
#include "CoreMinimal.h"
#include "Core/Life.h"
#include "Core/Town.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "NefesMode.generated.h"

/** Puts the views on the stage. */
UCLASS()
class ANefesMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	ANefesMode();
	virtual void StartPlay() override;
};

/** The mouse in the world: finds what is under it and does what the hand holds. The camera has its own input (World/NefesCamera).
 *  A calling in the hand is drawn while the button is held and happens when it is let go. R turns, Shift keeps on building, Ctrl with the path takes it away, Ctrl+Z takes back, right button or Esc lets go. */
UCLASS()
class ANefesController : public APlayerController
{
	GENERATED_BODY()
public:
	ANefesController();
	virtual void BeginPlay() override;
	virtual void PlayerTick(float Dt) override;
	/** For a tape: the mouse stands here (parts of the screen, 0 to 1); negative: the real one. */
	FVector2D Played = FVector2D(-1, -1);
	/** The cursor is on a page or a button, not on the valley. */
	bool OnInterface() const;
	/** A building or a drawn place goes. A drawn one comes back with Ctrl+Z as it was. */
	std::string Away(int32 Place);
private:
	void Point();
	void Undo();
	struct FNefesSpot Touched(double* Far = nullptr) const;
	void Click();
	void PullYard(bool bOn);                             // Game/NefesBrush.cpp
	bool Answer(const std::string& Why, const TCHAR* Sound);
	struct FGone { nefes::Yard Yard; std::vector<nefes::Sown> Stood; };      // a place that was removed, and what stood on its tiles
	struct FDone { int32 Building = -1; TArray<TPair<FIntPoint, uint8>> Paths; FIntVector Was = FIntVector(-1); int32 Called = -1; std::vector<int> Tiles; int32 Yard = 0, Into = -1; nefes::YardKind Kind = nefes::YardKind::Field; TSharedPtr<FGone> Gone; };      // Was: x, y, turn before it was moved; Called: a calling that changed the land
	TArray<FDone> Done;                                 // what Ctrl+Z takes back, the last one at the end
	FIntPoint Start = FIntPoint(-1, -1);                // where the path began
	FVector2f Pulled = FVector2f::ZeroVector;            // where the brush was last
	uint32 Counted = 0;                                  // for which brush the trees were counted
	FVector From = FVector::ZeroVector, Way = FVector::ForwardVector;
};
