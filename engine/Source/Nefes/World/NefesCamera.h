#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "NefesCamera.generated.h"

class UCameraComponent;

/** Looks at a point of the ground from `Far` metres. Right button drags the valley, middle button (or Ctrl and right) turns it, the wheel goes to what the cursor shows, W A S D or the edge of the window move, Q and E turn.
 *  Everything glides. From far it looks down, near the ground almost like somebody who stands there. In Seyir modu it travels on its own. */
UCLASS()
class ANefesCamera : public APawn
{
	GENERATED_BODY()
public:
	ANefesCamera();
	virtual void Tick(float Dt) override;
	/** x and y in tiles, far in metres, yaw 0 looks north, pitch is how steeply it looks down. At once, without gliding. */
	void Look(float X, float Y, float InFar, float InYaw, float InPitch);
	/** The same, but it glides there. */
	void Visit(float X, float Y, float InFar);
	/** The colours of the picture at night, 0 to 1: shade turns blue, lamps stay warm. */
	void Dusk(float Night);
	/** The right button is or was just used to drag: that was no click. */
	bool bDragged = false;
	UPROPERTY() TObjectPtr<UCameraComponent> Eye;
	/** Where it is going, and where it is. */
	FVector2f Goal = FVector2f(64, 64), Now = Goal;
	float FarGoal = 56, Far = 56, YawGoal = -6, YawNow = -6, PitchGoal = 23, Pitch = 23;
private:
	bool Hands(float Dt);
	void Travel(float Dt);
	void Zoom(float Times, bool bToCursor);
	float Foot = 0, Lift = 0;                          // the height it looks at, and what it rises to see over a hill
	bool bJump = true, bMouse = false, bPulls = false;
	FVector2D Last = FVector2D::ZeroVector;
	float Pulled = 0;
	// Seyir modu
	bool bFlies = false;
	float Stay = 0, Turn = 0;
	FVector2f GoSpeed = FVector2f::ZeroVector;
	float FarSpeed = 0, YawSpeed = 0, PitchSpeed = 0;
	int32 Places = 0, Before = -1;
};
