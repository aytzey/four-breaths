#pragma once
#include "CoreMinimal.h"
#include "Core/Town.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"

class UNefesTown;
class SWidget;

/** How the interface looks and speaks: colours, fonts, frames, pictures, names of things. Sizes are for a screen 1080 high; the viewport scales them. */
namespace look
{
/** A nine-slice from assets/ui/ar_*.png. Its shadow lies `Pad` outside the widget that wears it. */
struct FPanel { FSlateBrush Brush; float Pad = 0, Edge = 0; };            // its shadow, what stays unstretched at a side

/** Between these two everything below may be used. */
void Open(UNefesTown* Town, TArray<TObjectPtr<UObject>>* Keep);
void Close();
UNefesTown* Town();

FLinearColor Rgb(uint32 Hex, float Alpha = 1);
FLinearColor Mix(const FLinearColor& A, const FLinearColor& B, float K);
extern const FLinearColor Ink, Soft, Cream, Copper, Ember, Leaf, Gold;     // Soft: ink for what matters less
FLinearColor Folk(nefes::Folk F);
FLinearColor Prop(int32 I);
FLinearColor Element(int32 I);
FLinearColor Union(nefes::Union U);

FSlateFontInfo Title(float Size);
FSlateFontInfo Text(float Size = 20);
FSlateFontInfo Bold(float Size = 20);
FSlateFontInfo Slant(float Size = 20);

const FPanel& Frame(FName Name);                          // "kagit", "bakir" and so on
const FSlateBrush* Picture(const FString& Name);          // assets/ui/<Name>.png; nullptr while nobody has painted it
UMaterialInterface* Paint(const TCHAR* Name);             // /Game/Paint/<Name>

FString Say(const std::string& S);
/** A sentence with places, "{0} of {1} found", in the player's language (Core/Tongue.h). A text without places needs nothing: Words() and Lines() look it up. */
inline std::string Utf8(const FString& S) { return TCHAR_TO_UTF8(*S); }
inline int Utf8(int32 N) { return N; }
template <class... A> FString Tr(const FString& English, const A&... With) { return Say(nefes::tr(Utf8(English), Utf8(With)...)); }
FString With(const nefes::Json& S, const char* What, const FString& Is);       // "{place}" in it becomes this, in Turkish with the ending it asks for
FString Big(const FString& S);                            // the first letter as a capital
FString Count(float N);                                   // 1240 as "1.2k"
FString Many(int32 N, const TCHAR* One, const TCHAR* More);   // "1 person", "7 people"
/** The hour as people say it: "14:30". */
FString Clock(float Hour);
const TCHAR* FormName(nefes::Form F);
const TCHAR* PropName(int32 I);
const TCHAR* FamilyName(int32 I);
FString Listed(const TArray<FString>& All, const TCHAR* Last);        // "a, b or c"; Last: "or", "and"
const TCHAR* FolkName(nefes::Folk F);
/** What it takes until something opens, as a sentence. */
FString Counted(int32 N, const FString& Many);           // "1 night", "5 nights"
FString OpensAt(nefes::Folk F, int32 Bond);
FString OpensAt(const nefes::Technique& T);
const TCHAR* UnionName(nefes::Union U);
const TCHAR* UnionWhy(nefes::Union U);
const TCHAR* NeedName(int32 I);
const TCHAR* ElementName(int32 I);
const TCHAR* SeasonName(int32 I);
const TCHAR* const SeasonIcon[4] = { TEXT("si_ilkbahar"), TEXT("si_yaz"), TEXT("si_sonbahar"), TEXT("si_kis") };
const TCHAR* const ElementIcon[4] = { TEXT("si_ates"), TEXT("si_su"), TEXT("si_toprak"), TEXT("si_hava") };

/** A sound of the interface, see Audio/NefesSound.h. */
void Sound(const TCHAR* Name, float Volume = 1, float Pitch = 1);

/** One number for what a widget shows: SLive builds it anew when that changes. */
inline uint32 Of(const std::string& S) { return FCrc::MemCrc32(S.data(), int32(S.size())); }
inline uint32 Of(const FString& S) { return GetTypeHash(S); }
inline uint32 Of(float F) { return GetTypeHash(F); }
template <class T> uint32 Of(const T& V) { return uint32(int64(V) * 2654435761u); }
template <class... A> uint32 Mark(const A&... All) { uint32 H = 7; ((H = HashCombineFast(H, Of(All))), ...); return H; }
}
