#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "UI/NefesLight.h"
#include "NefesHud.generated.h"

namespace nefes { struct Notice; }
class SAppear;
class SOverlay;

/** Lays the interface (Slate) over the view: opens and closes the pages (UI/NefesPages.h), hears the keys, saves by itself. */
UCLASS()
class ANefesHud : public AHUD
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float Dt) override;
private:
	void Lay();                                             // all of the interface but the open page
	void Go(const FString& Page);
	void Heard(const nefes::Notice& N);
	void Keys();
	bool Is(const TCHAR* Page) const { return Now == Page; }
	UPROPERTY() TArray<TObjectPtr<UObject>> Kept;           // the pictures of the interface
	TSharedPtr<SWidget> Root, Play, Shade, PhotoHint, Veil;
	TSharedPtr<SOverlay> Layer;
	TSharedPtr<SAppear> Sheet;                              // the open page
	TArray<TSharedPtr<SAppear>> Leaving;
	TOptional<FString> Tongue;                              // the language asked for, taken up in the next frame: the button that asks still stands
	FString Leaf;                                           // of the title: "kim", "yer", or empty
	FNefesLight Light;
	bool bPath = false;                                     // only the path was asked for
	bool bLand = false;                                     // the drawer shows the land, not the houses
	bool bHeld = false; size_t Stood = 0;                   // a frame ago: something was in the hand, so many buildings stood
	FString Now;                                            // its name, empty: none
	int32 LastDay = -1;
	float ShadeIn = 0, PlayIn = 0, PhotoFor = 0, VeilLeft = 0;
	float EndIn = 0;                                        // seconds since nobody is left; -1: the page has been opened
};
