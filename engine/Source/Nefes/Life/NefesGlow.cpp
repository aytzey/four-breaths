#include "Life/NefesGlow.h"
#include "Engine/Texture2D.h"
#include "Game/NefesTown.h"

void FNefesGlow::Add(const FVector& At, float Reach, FLinearColor Dye)
{
	const FVector2f Mid = UNefesTown::Tiles(At) * (float(Side) / nefes::MapSize) - FVector2f(.5f, .5f);
	const float R = Reach * Side / nefes::MapSize / 2;
	for (int32 Y = FMath::Max(0, FMath::CeilToInt(Mid.Y - R)); Y <= FMath::Min(Side - 1, FMath::FloorToInt(Mid.Y + R)); ++Y)
		for (int32 X = FMath::Max(0, FMath::CeilToInt(Mid.X - R)); X <= FMath::Min(Side - 1, FMath::FloorToInt(Mid.X + R)); ++X)
		{
			const float Off = FMath::Max(0.f, 1 - FVector2f::DistSquared(FVector2f(X, Y), Mid) / (R * R));
			Light[Y * Side + X] += FVector3f(Dye.R, Dye.G, Dye.B) * Off * Off;
		}
}
void FNefesGlow::Close()
{
	if (!bOpen) return;
	bOpen = false;
	// The root keeps the dark end smooth; 4 is the brightest. NefesLamps turns it back.
	auto Byte = [](float L) { return uint8(FMath::Min(255.f, FMath::Sqrt(L / 4) * 255 + .5f)); };
	TArray<FColor> New; New.SetNumUninitialized(Side * Side);
	for (int32 I = 0; I < New.Num(); ++I) New[I] = FColor(Byte(Light[I].X), Byte(Light[I].Y), Byte(Light[I].Z));
	if (New == Shown) return;
	UTexture2D* Picture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Paint/Isik"));
	if (!Picture || Picture->GetSizeX() != Side) return;
#if WITH_EDITOR
	if (Picture->IsDefaultTexture()) return;      // a small stand-in while the picture is still being prepared
#endif
	Shown = MoveTemp(New);
	static const FUpdateTextureRegion2D All(0, 0, 0, 0, Side, Side);
	FColor* Copy = new FColor[Shown.Num()]; FMemory::Memcpy(Copy, Shown.GetData(), Shown.Num() * sizeof(FColor));
	Picture->UpdateTextureRegions(0, 1, &All, Side * sizeof(FColor), sizeof(FColor), reinterpret_cast<uint8*>(Copy), [](uint8* Data, const FUpdateTextureRegion2D*) { delete[] reinterpret_cast<FColor*>(Data); });
}
