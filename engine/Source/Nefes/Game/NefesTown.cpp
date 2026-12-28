#include "Game/NefesTown.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Life/NefesMesh.h"

DEFINE_LOG_CATEGORY(LogNefes);

UNefesTown* UNefesTown::Get(const UObject* From) { const UWorld* W = From ? From->GetWorld() : nullptr; return W ? W->GetSubsystem<UNefesTown>() : nullptr; }

FString UNefesTown::DataDir()
{
	const FString Inside = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("data"));
	return IFileManager::Get().DirectoryExists(*Inside) ? Inside : FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../data"));
}
void UNefesTown::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	ReadData(Spoken());
	bWinter = !FParse::Param(FCommandLine::Get(), TEXT("calm"));
	Start(7);
}
/** Every json file of a folder: its name without .json, and what is in it. */
static void EachFile(const FString& Folder, TFunctionRef<void(const std::string&, std::string_view)> Then)
{
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Folder / TEXT("*.json")), true, false);
	for (const FString& F : Files)
	{
		TArray<uint8> Bytes;
		if (FFileHelper::LoadFileToArray(Bytes, *(Folder / F))) Then(TCHAR_TO_UTF8(*FPaths::GetBaseFilename(F)), std::string_view(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num()));
	}
}
void UNefesTown::ReadData(const FString& Language)
{
	nefes::unlearn();
	if (!Language.IsEmpty()) EachFile(DataDir() / Language, [](const std::string& Name, std::string_view Text)
	{
		std::string Error;
		nefes::learn(Name, nefes::Json::parse(Text, Error));
		if (!Error.empty()) UE_LOG(LogNefes, Error, TEXT("data/tr: %s.json %s"), *Say(Name), *Say(Error));
	});
	Defs = nefes::Defs(); Craft = nefes::Craft();
	EachFile(DataDir(), [this](const std::string& Name, std::string_view Text) { Defs.add(Name, Text); });
	Defs.finish();
	Craft.read(Defs);
	for (const std::string& P : Defs.problems) UE_LOG(LogNefes, Error, TEXT("data: %s"), *Say(P));
	UE_LOG(LogNefes, Display, TEXT("%d goods, %d buildings, %d techniques, %d blueprints from %s"), int32(Defs.goods.size()), int32(Defs.buildings.size()), int32(Craft.techniques.size()), int32(Craft.blueprints.size()), *DataDir());
}
FString UNefesTown::Spoken()
{
	FString To;
	if (!FParse::Value(FCommandLine::Get(), TEXT("-dil="), To)) GConfig->GetString(TEXT("Nefes.Arayuz"), TEXT("Dil"), To, GGameUserSettingsIni);
	return To == TEXT("tr") ? To : FString();
}
void UNefesTown::Speak(const FString& To)
{
	const std::string Now = Town.save();
	ReadData(To);
	Town.load(Defs, Craft, Now);
	PickedBuilding = PickedPerson = Follow = HandId = -1; PickedSpot = {}; Hand = ENefesHand::Look;
	Renewed.Broadcast();
}
void UNefesTown::Start(uint32 Seed, nefes::Folk People, int32 Landing, int32 Hard)
{
	if (bWinter) Town.start(Defs, Craft, Seed, People, Landing, Hard); else Town.start(Defs, Craft, Seed);
	PickedBuilding = PickedPerson = Follow = HandId = -1; PickedSpot = {}; Hand = ENefesHand::Look; Speed = 1;
	Renewed.Broadcast();
}

static const TCHAR* const Before = TEXT(".before");
FString UNefesTown::SavePath(const FString& Name) const
{
	FString Home = FPlatformMisc::GetEnvironmentVariable(TEXT("XDG_DATA_HOME"));
	if (Home.IsEmpty()) Home = FPlatformMisc::GetEnvironmentVariable(TEXT("HOME")) / TEXT(".local/share");
	return Home / (bWinter ? TEXT("dort-nefes/winter") : TEXT("dort-nefes")) / Name + TEXT(".json");
}
/** A save of the other game, the calm one or that of the winter: every save says in its first words which it is. It is neither offered nor loaded nor written over, however it came into this folder. */
static bool Other(const FString& File, bool bWinter)
{
	const TUniquePtr<FArchive> A(IFileManager::Get().CreateFileReader(*File, FILEREAD_Silent));
	ANSICHAR Head[64] = {};
	if (A) A->Serialize(Head, FMath::Min<int64>(A->TotalSize(), 63));
	return FCStringAnsi::Strstr(Head, bWinter ? "\"dort-nefes\"" : "\"four-breaths\"") != nullptr;
}
bool UNefesTown::Save(const FString& Name)
{
	// Written beside the old one first: a save is never half a save. The old one stays as the one before it.
	const FString To = SavePath(Name), Part = To + TEXT(".yeni");
	IFileManager& F = IFileManager::Get();
	if (!FFileHelper::SaveStringToFile(Say(Town.save()), *Part, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) { F.Delete(*Part, false, true, true); return false; }
	for (const FString& Was : { To, To + Before }) if (Other(Was, bWinter) && !F.Move(*(Was + FDateTime::Now().ToString(TEXT(".%Y%m%d-%H%M%S.old"))), *Was)) return false;
	if (F.FileExists(*To)) F.Move(*(To + Before), *To, true, true);
	return F.Move(*To, *Part, true, true);
}
bool UNefesTown::Saved(const FString& Name) const
{
	for (const FString& File : { SavePath(Name), SavePath(Name) + Before }) if (IFileManager::Get().FileExists(*File) && !Other(File, bWinter)) return true;
	return false;
}
bool UNefesTown::Load(const FString& Name)
{
	auto Read = [this](const FString& File) { TArray<uint8> B; return !Other(File, bWinter) && FFileHelper::LoadFileToArray(B, *File, FILEREAD_Silent) && Town.load(Defs, Craft, std::string(reinterpret_cast<const char*>(B.GetData()), B.Num())); };
	LoadSays.clear();
	bUnread = !Read(SavePath(Name));
	if (bUnread && !Read(SavePath(Name) + Before)) { LoadSays = "That save could not be read, so this is a new valley. The old file is still there, ending in .old."; return false; }
	if (bUnread) LoadSays = "The last save could not be read, so here is the valley as it was a little earlier. The broken file is still there, ending in .old.";
	else if (Town.lost) LoadSays = "Some things in this save are unknown here; perhaps a newer game wrote it. They stayed behind. The save as it was is still there, ending in .old.";
	PickedBuilding = PickedPerson = Follow = HandId = -1; PickedSpot = {}; Hand = ENefesHand::Look; Speed = 1;
	Renewed.Broadcast();
	return true;
}
void UNefesTown::PutAside(const FString& Name)
{
	const FString From = SavePath(Name), To = From + FDateTime::Now().ToString(TEXT(".%Y%m%d-%H%M%S.old"));
	IFileManager& F = IFileManager::Get();
	if (bUnread) F.Move(*To, *From); else F.Copy(*To, *From);
}
void UNefesTown::Tick(float Dt)
{
	Super::Tick(Dt);
	if (!Town.defs) return;
	if (Town.ending.day >= 0) Speed = 0;                    // from the last one's death on: the town stays as it was left
	const float S = bPaused ? 0 : Speed;
	Town.tick(double(FMath::Min(Dt, .1f)) * S / 360);
	const std::vector<nefes::Notice> New = std::move(Town.notices);
	Town.notices.clear();
	for (const nefes::Notice& N : New) Noticed.Broadcast(N);
}
float UNefesTown::Roof(float X, float Y) const
{
	const int32 Id = nefes::Land::inside(FMath::FloorToInt(X), FMath::FloorToInt(Y)) ? Town.taken[nefes::Land::at(int32(X), int32(Y))] : -1;
	const nefes::Building* B = Id >= 0 ? Town.building(Id) : nullptr;
	return B ? Town.land.heightAt(X, Y) + NefesMesh::High(Defs.buildings[B->def]) : -1000;
}
