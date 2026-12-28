#pragma once
#include "CoreMinimal.h"
#include "Core/Town.h"
#include "GameFramework/Actor.h"
#include "NefesSound.generated.h"

class ANefesCamera;
class UAudioComponent;
class UNefesTown;
class USoundAttenuation;
class USoundWave;

/** What the settings page turns, 0 to 1 each. */
enum class ENefesVolume : uint8 { Music, Sound, Place, Count };

/** Music that follows the hour, the season and the land the camera looks at, the sounds of that place, and of what happens. It finds out by itself what goes on (notices, pages, hours, source, festival); only what belongs to a click has to be called.
 *
 *  For the interface:  ANefesSound::Play(this, TEXT("kagit"));
 *    kagit  a page opens or turns      kapat  it closes             tik    a wooden button        sec   chosen in a list, softer
 *    bakir  agreed, done               yok    cannot be             al     a good is taken up     koy   it is laid down
 *    geri   a step taken back          zaman  the speed changes     muhur  a letter is opened     yaz   a name is written
 *    yol    a tile of a path is laid   temel  a building is begun
 *    teknik_<id>  one of the 22 techniques at work: teknik_dov, teknik_suver, teknik_ufle ...
 *  ANefesSound::Stroke(this, Folk) while a breath is called with the mouse at the bench, -1 when it is done. On the land the stroke, all that is called and the old neighbors sound by themselves;
 *  only their steps have to be told: ANefesSound::There(this, TEXT("eski_kor_adim"), X, Y, High, Loud) when a foot lands (eski_<kor|akar|kaya|esin>_adim).
 *  ANefesSound::Ring(this, Item) lets a crafted thing sound with the note its matter gives it.
 *  Notices (built, made, discovery, letter, wish, refused ...) sound by themselves: do not play anything for them. */
UCLASS()
class ANefesSound : public AActor
{
	GENERATED_BODY()
public:
	ANefesSound() { PrimaryActorTick.bCanEverTick = true; }
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;

	/** A sound without a place. Names are the files of assets/audio; <name>-2, -3 are other takes of it, one is drawn. A name that is not there stays silent. */
	static void Play(const UObject* From, const TCHAR* Name, float Volume = 1, float Pitch = 1);
	/** The same at a place: tiles, metres above the ground. */
	static void There(const UObject* From, const TCHAR* Name, float X, float Y, float High = 0, float Loud = 1);
	/** A breath in the hand, held until -1 comes: 0 to 3, the folk whose breath it is. */
	static void Stroke(const UObject* From, int32 Folk);
	/** How a crafted thing sounds; false when it is one of the silent ones (Blueprint::voice). */
	static bool Ring(const UObject* From, const nefes::Item& Item);
	/** Kept in GameUserSettings.ini and heard at once. */
	static float Volume(ENefesVolume Which);
	static void SetVolume(ENefesVolume Which, float To);
private:
	/** Everything that sounds for long. Song is the valley's music and waits while Bench plays the workshop's or Round that of the Round Floor; Hand is a breath held with the mouse; the rest are places. */
	enum EVoice : int32 { Song, Bench, Sting, Round, Hand, Deniz, Ruzgar, Kuslar, Cayir, Gece, Kaynarca, Dere, Yagmur, Kar, Carsi, Ocak, VoiceCount };
	struct FFade { float Now = 0, To = 0, Rate = .3f, Set = -1; };

	static ANefesSound* Get(const UObject* From);
	USoundWave* Wave(FName Name);
	void Heard(const nefes::Notice& N);
	/** The pieces that suit this moment, the best first; true when the present one has to go for them. */
	bool Fitting(TArray<FName, TInlineAllocator<4>>& Out) const;
	void Music(float Dt);
	/** Starts the piece of these that was heard longest ago. */
	void Begin(EVoice V, TConstArrayView<FName> Pieces, bool bFirst);
	void Places();
	void Works(float Dt);
	void Callings(float Dt);
	void At(FName Name, float X, float Y, float High, float Loud, float Pitch = 1, bool bFar = false);
	static FName VoiceOf(const nefes::Town& Town, const nefes::Item& Item, float& Pitch);

	UPROPERTY() TMap<FName, TObjectPtr<USoundWave>> Waves;
	UPROPERTY() TArray<TObjectPtr<UAudioComponent>> Voices;
	UPROPERTY() TObjectPtr<USoundAttenuation> Near;
	UPROPERTY() TObjectPtr<USoundAttenuation> Far;    // for what is as big as a hill
	UPROPERTY() TMap<int32, TObjectPtr<UAudioComponent>> Held;                // what is being called, by Called::id
	FFade Fades[VoiceCount];
	TMap<FName, int32> Last;                          // the take that was played last, never twice in a row
	TMap<FName, double> Told;                         // when a notice of this kind sounded last
	TMap<FName, uint32> Order;                        // of the pieces: the higher the later it was played
	uint32 Count = 0;
	UNefesTown* T = nullptr;                          // both outlive every tick of this actor
	const ANefesCamera* Eye = nullptr;
	FName Piece, Mood;                                // what Song plays; the title or festival that asks for its own
	float Quiet = 2, BenchQuiet = 0, AtBench = 0;     // seconds of silence before the next piece; how long the bench has been open
	bool bNew = false, bLeave = false;                // the mood has just come; the piece is on its way out
	int32 Here = 4, Maybe = 4;                        // the land the music is in (4: the common meadow) and the one the camera has moved to
	float Stay = 0;                                   // for how long
	float NextPlace = 0, NextWork = 3, NextRing = 5, NextAnimal = 9;
	int32 LastWork = -1;
	int32 Newest = 0;                                 // the last Called::id that was heard
	int32 InHand = -1, AtTable = -1;                  // the breath that is held, and the one the bench has asked for
	float NextRound = 0, NextBreath[4] = { 3, 5, 7, 9 };
	int32 Doing[4] = { -1, -1, -1, -1 };              // OldOne::doing as it was; -1: not looked at yet
};
