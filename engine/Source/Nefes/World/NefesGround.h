#pragma once
#include "CoreMinimal.h"
#include "Core/Town.h"
#include "GameFramework/Actor.h"
#include "NefesGround.generated.h"

class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class UTexture2D;

/** The ground: 64 pieces of 16 x 16 tiles, half a metre fine at cliffs and a tile wide where it is flat, and the land around the map. Only what changed is made again. */
UCLASS()
class ANefesGround : public AActor
{
	GENERATED_BODY()
public:
	static constexpr int32 Piece = 16, Pieces = nefes::MapSize / Piece, Fine = 4, Side = nefes::MapSize * Fine + 1, Texels = nefes::MapSize * 8, Fields = 9;
	ANefesGround();
	virtual void Tick(float Dt) override;
	/** Looks at what is different since the last time. Answers the pieces that are new, by index. */
	TArray<int32> Refresh(bool bAll);
	/** Metres, as fine as it is drawn. */
	float Height(float X, float Y) const;
	/** Half-metre heights of the map and 32 tiles around it, for the water. R16F, 4 to a tile. */
	UPROPERTY() TObjectPtr<UTexture2D> Heights;
	/** The mean height of the land around each place, metres, for the mist that lies in the low parts: 512 tiles, the map in the middle. R16F. */
	UPROPERTY() TObjectPtr<UTexture2D> Valley;
	/** What the four elements do to the ground, a texel to a tile: damp, tired soil or foul water, the root of the depth of the snow in metres, smoke in the air. */
	UPROPERTY() TObjectPtr<UTexture2D> Signs;
	static UTexture2D* NewTexture(int32 Size, EPixelFormat Format);
	/** A part of `All` (Size x Size) goes to the texture. */
	template <class T> static void Send(UTexture2D* Texture, const FIntRect& Part, const TArray<T>& All, int32 Size);
	/** The paint of the rocks beyond the map: 0 Kaya, 1 Esin. */
	UMaterialInterface* RockPaint(int32 Of) const;
private:
	void Level(const FIntRect& Tiles);
	void Shape(int32 Index);
	void Colour(FIntRect Part);
	void Around();
	void Depths(FIntRect Tiles);
	void Sign();
	float At(int32 I, int32 J) const { return Now[FMath::Clamp(J, 0, Side - 1) * Side + FMath::Clamp(I, 0, Side - 1)]; }
	bool Rough(int32 X, int32 Y) const { return bRough[Y * nefes::MapSize + X]; }
	int32 WallOf(float X, float Y, float Half) const;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Rock;
	UMaterialInstanceDynamic* Paint(const TCHAR* Name, int32 Wall, bool bFar);
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Meshes;
	UPROPERTY() TObjectPtr<UTexture2D> A;
	UPROPERTY() TObjectPtr<UTexture2D> B;
	UPROPERTY() TObjectPtr<UTexture2D> FarA;
	UPROPERTY() TObjectPtr<UTexture2D> FarB;
	UPROPERTY() TObjectPtr<UTexture2D> Field;
	UPROPERTY() TObjectPtr<UTexture2D> Tone;                               // the stones and the earth of each people, a texel to a tile
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;      // floor, floor under the hand, five walls
	TArray<float> Wild, Now, WildCorner;                                   // the valley before anybody built, and as it is
	TArray<bool> bRough;
	TArray<FColor> InkA, InkB, Breaths;
	TArray<FFloat16> Deep;
	std::vector<float> SeenHeight;
	std::vector<uint8_t> SeenPath;
	std::vector<int> SeenTaken;
	std::vector<uint8_t> SeenTilled;
	double NextSign = 0;
	bool bHandPaint = false;
};
