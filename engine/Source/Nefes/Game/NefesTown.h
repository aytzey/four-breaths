#pragma once
#include "CoreMinimal.h"
#include "Core/Life.h"
#include "Core/Town.h"
#include "Subsystems/WorldSubsystem.h"
#include "NefesTown.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogNefes, Log, All);

/** What the mouse is doing in the world. */
enum class ENefesHand : uint8 { Look, Build, Move, Path, Remove, ShowItem, Call, Draw };

/** A place on the ground that was clicked: its tile, and the tree, bush or stone (of Land::plants) or the heap (its id) that the mouse touched. */
struct FNefesSpot
{
	int32 Tile = -1, Plant = -1, Pile = -1;
	bool operator==(const FNefesSpot&) const = default;
};
/** Holds the town and lets it live; everybody finds it with UNefesTown::Get(this). Core strings are UTF-8: use Say(). */
UCLASS()
class NEFES_API UNefesTown : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static constexpr float Tile = 200;                 // cm; one tile is 2 m
	static UNefesTown* Get(const UObject* From);
	static FString Say(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }
	/** x and y in tiles, east and south; z in metres. North is +X, east is +Y in the engine. */
	static FVector Place(float X, float Y, float Z) { return FVector((nefes::MapSize / 2 - Y) * Tile, (X - nefes::MapSize / 2) * Tile, Z * 100); }
	/** Where one stands: on the ground, or on the planks over water. */
	FVector OnGround(float X, float Y) const
	{
		const float H = Town.land.heightAt(X, Y);
		return Place(X, Y, nefes::Land::inside(int32(X), int32(Y)) && Town.path[nefes::Land::at(int32(X), int32(Y))] == 3 ? DeckHeight(H) : H);
	}
	/** Metres up to the top of the building on this tile; far below everything where none stands. */
	float Roof(float X, float Y) const;
	/** Metres of a deck of planks over this ground. */
	static float DeckHeight(float Ground) { return FMath::Max(Ground + .12f, .6f); }
	/** The core's direction (0 east, 90 south) as the engine's yaw. */
	static float Yaw(float Dir) { return 90 + Dir; }
	/** A place in the world as tiles. */
	static FVector2f Tiles(const FVector& P) { return FVector2f(P.Y / Tile + nefes::MapSize / 2, nefes::MapSize / 2 - P.X / Tile); }
	static FString DataDir();                          // the folder with the json files, installed or in the source tree
	/** The language the player reads: "tr", or empty for English (Core/Tongue.h). The town that runs is written and read again, as by a save, but in memory; what it has told already stays as it was told. */
	void Speak(const FString& To);
	static FString Spoken();                           // from the settings, or -dil=tr on the command line

	nefes::Defs Defs;
	nefes::Craft Craft;
	nefes::Town Town;

	float Speed = 1;                                   // 0 1 2 4
	bool bPaused = false;                              // a page is open that stops time
	bool bPhoto = false;                               // Seyir modu: no interface
	bool bBreathView = false;                          // the breath field is shown on the ground

	// What the hand holds and points at. The controller writes it, the interface chooses the tool, the views draw it.
	ENefesHand Hand = ENefesHand::Look;
	int32 HandDef = -1, HandTurn = 0, HandId = -1;     // building def, its turn, building or item being moved
	int32 PathKind = 2;
	FIntPoint Under = FIntPoint(-1, -1);               // tile under the cursor
	FVector2f UnderExact = FVector2f(-1, -1);
	std::string HandWhy;                               // why it cannot stand there; empty when it can
	int32 PickedBuilding = -1, PickedPerson = -1;      // by core id; PickedBuilding may be a yard as well, they share one count
	FNefesSpot PickedSpot;                             // never together with one of these two
	int32 OverBuilding = -1, OverPerson = -1;          // what the cursor is on, while the hand is free (or removes)
	FVector TapFrom, TapWay; int32 Taps = 0;           // a click that met neither a person nor a building: the ray of the eye
	TArray<FIntPoint> Stroke;                          // tiles the path would take that is being drawn
	int32 HandCalling = -1;                            // with ENefesHand::Call: which one, by Defs::callings
	int32 LandWaits = -1;                              // the Town::version whose land is not to be shown yet: what was called is still on its way (Life/NefesCalling sets it, World/NefesLand asks)
	std::vector<nefes::Spot> Drawn;                    // its stroke in tiles while the button is held, about half a tile apart; empty: the hand only hovers
	// ENefesHand::Draw (Game/NefesBrush.cpp):
	nefes::YardKind HandYard = nefes::YardKind::Field;
	float Brush = 1.7f;                                // how far it reaches, in tiles
	int32 Drawing = 0;                                 // 1 adds, -1 takes away, 0: no button is held
	int32 HandInto = -1;                               // the yard this pull adds to or takes from; -1: a new one
	std::vector<int> HandTiles;                        // what this pull has touched so far, by Land::at
	TArray<int32> HandTrees;                           // which plants a wood would fell there, by land.plants; also while no button is held
	static constexpr size_t YardMost = 200;
	std::string MayDraw(int32 X, int32 Y) const;       // "" or which word of data/yards.json, "no"
	int32 YardAt(int32 X, int32 Y, nefes::YardKind Kind) const;      // its id, -1: none of this kind
	int32 Follow = -1;                                 // the camera goes after this person
	float Rain = 0, Snow = 0, Wind = .4f;              // 0 to 1: what the sky does, for everybody who shows or sounds it (World/NefesSky)

	/** Everything that happened, once, right after the tick it happened in. */
	DECLARE_MULTICAST_DELEGATE_OneParam(FNoticed, const nefes::Notice&);
	FNoticed Noticed;
	/** For the interface: "zanaat", "defter", "insa", "kapat" and so on. Anyone may ask for a page. */
	DECLARE_MULTICAST_DELEGATE_OneParam(FPage, const FString&);
	FPage Page;
	/** The town was started anew or loaded: forget everything and build again. */
	FSimpleMulticastDelegate Renewed;

	/** The game of docs/WINTER.md runs, not the older calm one, which `-calm` on the command line still starts. Set before Start or Load. */
	bool bWinter = true;
	/** People, landing (0 to 2) and hardness (0 gentle, 1 honest, 2 harsh) are for the new game; the calm one does not ask. */
	void Start(uint32 Seed, nefes::Folk People = nefes::Folk::Kor, int32 Landing = 0, int32 Hard = 1);
	/** Each game has a folder of its own: the new one never opens, lists or writes a save of the calm one. */
	FString SavePath(const FString& Name) const;
	bool Saved(const FString& Name) const;             // there is one to load
	bool Save(const FString& Name = TEXT("vadi"));
	/** The save, or the one before it when that cannot be read. False: neither can. LoadSays: what the player has to know about it, empty when all is well. */
	bool Load(const FString& Name = TEXT("vadi"));
	std::string LoadSays;
	bool bUnread = false;                              // the last save could not be read at all
	/** After a load with something to say: keeps the file as it was, so that no later save goes over it. */
	void PutAside(const FString& Name);

private:
	void ReadData(const FString& Language);
public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float Dt) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UNefesTown, STATGROUP_Tickables); }
	virtual bool DoesSupportWorldType(const EWorldType::Type T) const override { return T == EWorldType::Game || T == EWorldType::PIE; }
};
