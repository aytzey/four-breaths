#include "UI/NefesStyle.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Audio/NefesSound.h"
#include "Engine/Texture2D.h"
#include "Game/NefesTown.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

namespace look
{
FLinearColor Rgb(uint32 Hex, float Alpha) { FLinearColor C(FColor(Hex >> 16 & 255, Hex >> 8 & 255, Hex & 255)); C.A = Alpha; return C; }
FLinearColor Mix(const FLinearColor& A, const FLinearColor& B, float K) { return A + (B - A) * K; }
const FLinearColor Ink = Rgb(0x2F2723), Soft = Rgb(0x6C5C4E), Cream = Rgb(0xF4ECDA), Copper = Rgb(0xAE7550), Ember = Rgb(0xA33A2A), Leaf = Rgb(0x4E7244), Gold = Rgb(0xE2B65C);

/** Everything that is loaded once, while the interface stands. */
struct FKept
{
	UNefesTown* Town = nullptr;
	TArray<TObjectPtr<UObject>>* Keep = nullptr;           // holds the textures against the garbage collector
	TMap<FName, FPanel> Frames;
	TMap<FString, TSharedPtr<FSlateBrush>> Pictures;
	TSharedPtr<const FCompositeFont> Fonts[4];
};
static TUniquePtr<FKept> K;

static UObject* Load(const FString& Path)
{
	if (!FPackageName::DoesPackageExist(Path)) return nullptr;
	UObject* O = LoadObject<UObject>(nullptr, *Path);
	if (O) K->Keep->AddUnique(O);
	return O;
}
static void Ahead();
void Open(UNefesTown* Town, TArray<TObjectPtr<UObject>>* Keep)
{
	K = MakeUnique<FKept>();
	K->Town = Town; K->Keep = Keep;
	const FString Inside = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("font")), Folder = IFileManager::Get().DirectoryExists(*Inside) ? Inside : FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../assets/ui/font"));
	const TCHAR* const Files[4] = { TEXT("baslik.ttf"), TEXT("yazi.ttf"), TEXT("kalin.ttf"), TEXT("egik.ttf") };
	for (int32 I = 0; I < 4; ++I) K->Fonts[I] = MakeShared<FStandaloneCompositeFont>(NAME_None, Folder / Files[I], EFontHinting::None, EFontLoadingPolicy::LazyLoad);
	// Name, size of the texture, its shadow, what stays unstretched at the edges: all in texture pixels, which are half of one here.
	struct { const TCHAR* Name; float W, H, Pad, Edge; } const All[] = {
		{ TEXT("kagit"), 768, 768, 40, 150 }, { TEXT("fis"), 384, 256, 28, 72 }, { TEXT("kart"), 384, 384, 26, 72 }, { TEXT("tahta"), 960, 640, 40, 124 }, { TEXT("levha"), 512, 256, 28, 78 },
		{ TEXT("dugme"), 420, 200, 24, 78 }, { TEXT("bakir"), 420, 200, 24, 78 }, { TEXT("oyuk"), 320, 200, 8, 46 },
		{ TEXT("yuvarlak"), 288, 288, 18, 0 }, { TEXT("halka"), 288, 288, 16, 0 }, { TEXT("yuva"), 256, 256, 8, 0 }, { TEXT("golge"), 256, 256, 0, 0 }, { TEXT("isin"), 512, 512, 0, 0 },
		{ TEXT("kadran"), 400, 400, 6, 0 }, { TEXT("tezgah"), 1536, 1024, 0, 0 }, { TEXT("cerceve"), 480, 480, 0, 100 }, { TEXT("tas"), 800, 800, 16, 0 }, { TEXT("defter"), 1536, 1024, 0, 0 }, { TEXT("yaprak"), 200, 400, 0, 0 }, { TEXT("iz"), 200, 400, 0, 0 } };
	for (const auto& A : All)
	{
		FPanel& F = K->Frames.Add(A.Name);
		F.Pad = A.Pad / 2; F.Edge = A.Edge / 2;
		if (UObject* T = Load(FString(TEXT("/Game/UI/ar_")) + A.Name)) F.Brush.SetResourceObject(T);
		F.Brush.ImageSize = FVector2f(A.W, A.H) / 2;
		F.Brush.DrawAs = !F.Brush.GetResourceObject() ? ESlateBrushDrawType::NoDrawType : A.Edge > 0 ? ESlateBrushDrawType::Box : ESlateBrushDrawType::Image;
		F.Brush.Margin = FMargin(A.Edge / A.W, A.Edge / A.H);
	}
	Ahead();
}
/** Whatever pages show is fetched beside the game, a little in each frame: at the first opening of a page it cost up to 40 ms at once. Not the large pictures of the beginning, and of the buildings only those of the winter game. */
static void Ahead()
{
	TArray<FAssetData> All;
	IAssetRegistry::GetChecked().GetAssetsByPath(TEXT("/Game/UI"), All);
	TSet<FString> Built;
	for (const nefes::BuildingDef& D : K->Town->Defs.buildings) if (D.phase == 1) Built.Add(TEXT("yapi_") + Say(D.mesh));
	for (const FAssetData& A : All)
	{
		const FString Name = A.AssetName.ToString();
		if (Name.StartsWith(TEXT("ar_")) || Name.StartsWith(TEXT("kim_")) || Name == TEXT("acilis") || (Name.StartsWith(TEXT("yapi_")) && !Built.Contains(Name))) continue;
		LoadPackageAsync(TEXT("/Game/UI/") + Name, FLoadPackageAsyncDelegate::CreateLambda([Name](const FName&, UPackage*, EAsyncLoadingResult::Type) { if (K) Picture(Name); }));
	}
}
void Close() { K.Reset(); }
UNefesTown* Town() { return K ? K->Town : nullptr; }

FLinearColor Folk(nefes::Folk F) { static const uint32 C[5] = { 0xB8322A, 0x2F4A8C, 0x3E8C6A, 0xE9A23B, 0x9A6A44 }; return Rgb(C[int(F)]); }
FLinearColor Prop(int32 I) { static const uint32 C[8] = { 0x9DB0C4, 0x9CC46A, 0xB98A5C, 0xE8683C, 0xF6CC55, 0xA893DC, 0xE796AE, 0x58B8A4 }; return Rgb(C[I]); }
FLinearColor Element(int32 I) { static const uint32 C[4] = { 0xE4572E, 0x4AA3D8, 0xC08A44, 0xEFE3C4 }; return Rgb(C[I]); }
FLinearColor Union(nefes::Union U) { static const uint32 C[8] = { 0xB0A090, 0xD8A8B0, 0xC4543A, 0xF2A83C, 0x7FA84E, 0xA9C4D8, 0xD8BC74, 0xF7DE9A }; return Rgb(C[int(U)]); }

static FSlateFontInfo Font(int32 I, float Size) { return FSlateFontInfo(K->Fonts[I], Size * .75f); }
FSlateFontInfo Title(float Size) { return Font(0, Size); }
FSlateFontInfo Text(float Size) { return Font(1, Size); }
FSlateFontInfo Bold(float Size) { return Font(2, Size); }
FSlateFontInfo Slant(float Size) { return Font(3, Size); }

const FPanel& Frame(FName Name) { static const FPanel None; const FPanel* F = K->Frames.Find(Name); return F ? *F : None; }
const FSlateBrush* Picture(const FString& Name)
{
	if (const TSharedPtr<FSlateBrush>* There = K->Pictures.Find(Name)) return There->Get();
	TSharedPtr<FSlateBrush> B;
	if (UTexture2D* T = Cast<UTexture2D>(Load(TEXT("/Game/UI/") + Name)))
	{
		B = MakeShared<FSlateBrush>();
		B->SetResourceObject(T); B->ImageSize = FVector2f(T->GetSizeX(), T->GetSizeY()); B->DrawAs = ESlateBrushDrawType::Image;
	}
	return K->Pictures.Add(Name, B).Get();
}
UMaterialInterface* Paint(const TCHAR* Name) { return Cast<UMaterialInterface>(Load(FString(TEXT("/Game/Paint/")) + Name)); }

FString Say(const std::string& S) { return UNefesTown::Say(S); }
FString Count(float N)
{
	const int32 I = FMath::FloorToInt(N + .01f);
	if (I < 1000) return FString::FromInt(I);
	return FString::Printf(TEXT("%d.%dk"), I / 1000, I % 1000 / 100);
}
FString Many(int32 N, const TCHAR* One, const TCHAR* More) { return FString::Printf(TEXT("%d %s"), N, *Tr(N == 1 ? One : More)); }
FString With(const nefes::Json& S, const char* What, const FString& Is) { std::string Now = S.str(); nefes::setIn(Now, What, Utf8(Is)); return Say(Now); }
FString Big(const FString& S) { return Say(nefes::raised(Utf8(S))); }
FString Clock(float Hour) { return FString::Printf(TEXT("%02d:%02d"), int32(Hour), int32(FMath::Frac(Hour) * 6) * 10); }

const TCHAR* FormName(nefes::Form F) { static const TCHAR* const N[9] = { TEXT("piece"), TEXT("powder"), TEXT("paste"), TEXT("liquid"), TEXT("fiber"), TEXT("thread"), TEXT("sheet"), TEXT("body"), TEXT("molten") }; return N[int(F)]; }
const TCHAR* PropName(int32 I) { static const TCHAR* const N[8] = { TEXT("hardness"), TEXT("flex"), TEXT("weight"), TEXT("warmth"), TEXT("shine"), TEXT("tone"), TEXT("scent"), TEXT("essence") }; return N[I]; }
FString Listed(const TArray<FString>& All, const TCHAR* Last)
{
	FString S;
	for (int32 I = 0; I < All.Num(); ++I) S += (I == 0 ? FString() : I + 1 == All.Num() ? FString::Printf(TEXT(" %s "), *Tr(Last)) : FString(TEXT(", "))) + All[I];
	return S;
}
const TCHAR* FamilyName(int32 I) { static const TCHAR* const N[12] = { TEXT("stone"), TEXT("metal"), TEXT("clay"), TEXT("glass"), TEXT("wood"), TEXT("fiber"), TEXT("hide"), TEXT("plant"), TEXT("resin"), TEXT("water"), TEXT("salt"), TEXT("food") }; return N[I]; }
const TCHAR* FolkName(nefes::Folk F) { static const TCHAR* const N[5] = { TEXT("Emberfolk"), TEXT("Tidefolk"), TEXT("Stonefolk"), TEXT("Windfolk"), TEXT("Commons") }; return N[int(F)]; }
const TCHAR* UnionName(nefes::Union U) { static const TCHAR* const N[8] = { TEXT(""), TEXT("Steam"), TEXT("Emberstone"), TEXT("Spark"), TEXT("Bounty"), TEXT("Mist"), TEXT("Echo"), TEXT("Four Breaths") }; return N[int(U)]; }
const TCHAR* UnionWhy(nefes::Union U)
{
	static const TCHAR* const N[8] = { TEXT(""), TEXT("Fire meets water. Houses warm up, shoulders loosen."), TEXT("Fire meets earth. Work gets done sooner."), TEXT("Fire meets air. Everyone has an idea."), TEXT("Water meets earth. Whatever you plant takes root."),
		TEXT("Water meets air. The mornings turn soft."), TEXT("Earth meets air. You can hear the bells from far away."), TEXT("All four in one place. Look for the fireflies.") };
	return N[int(U)];
}
FString Counted(int32 N, const FString& Many) { return FString::Printf(TEXT("%d %s"), N, *Tr(N == 1 && !nefes::turkish() ? Many.LeftChop(1) : Many)); }
FString OpensAt(nefes::Folk F, int32 Bond) { return Town()->Town.winter ? FString(TEXT("Nobody here has learned it yet.")) : F == nefes::Folk::Ortak ? Tr(TEXT("Opens at bond {0}, all four folks taken together."), Bond) : Tr(TEXT("Opens at bond {0} with the {1}."), Bond, FolkName(F)); }
FString OpensAt(const nefes::Technique& T)
{
	static const int Second[8] = { 0, 1, 2, 3, 2, 3, 3, 0 };       // the other folk of a union, by union; the first is T.element
	return T.opens == nefes::Union::None ? OpensAt(nefes::Folk(T.element), T.bond) : Tr(TEXT("Opens at bond {0} with both the {1} and the {2}."), T.bond, FolkName(nefes::Folk(T.element)), FolkName(nefes::Folk(Second[int(T.opens)])));
}
const TCHAR* NeedName(int32 I) { static const TCHAR* const N[6] = { TEXT("Home"), TEXT("Food"), TEXT("Drink"), TEXT("Warmth"), TEXT("Peace"), TEXT("Craft") }; return N[I]; }
const TCHAR* ElementName(int32 I) { static const TCHAR* const N[4] = { TEXT("Fire"), TEXT("Water"), TEXT("Earth"), TEXT("Air") }; return N[I]; }
const TCHAR* SeasonName(int32 I) { static const TCHAR* const N[4] = { TEXT("Spring"), TEXT("Summer"), TEXT("Autumn"), TEXT("Winter") }; return N[I]; }

void Sound(const TCHAR* Name, float Volume, float Pitch) { if (K) ANefesSound::Play(K->Town, Name, Volume, Pitch); }
}
