#include "Audio/NefesSound.h"
#include <algorithm>
#include "Algo/MaxElement.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "Engine/ObjectLibrary.h"
#include "EngineUtils.h"
#include "Game/NefesTown.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"
#include "UI/NefesPages.h"
#include "World/NefesCamera.h"

using nefes::Folk;

namespace
{
constexpr int32 VolumeCount = int32(ENefesVolume::Count);
const TCHAR* const VolumeKeys[VolumeCount] = { TEXT("Muzik"), TEXT("Ses"), TEXT("Cevre") };
float Volumes[VolumeCount] = { -1, -1, -1 };           // -1: not read yet

const TCHAR* const Lands[] = { TEXT("kor"), TEXT("akar"), TEXT("kaya"), TEXT("esin"), TEXT("ortak") };
const TCHAR* const Seasons[] = { TEXT("muzik_ortak_ilkbahar"), TEXT("muzik_ortak_yaz"), TEXT("muzik_ortak_sonbahar"), TEXT("muzik_ortak_kis") };
const TCHAR* const PlaceNames[] = { TEXT("yer_deniz"), TEXT("yer_ruzgar"), TEXT("yer_kuslar"), TEXT("yer_cayir"), TEXT("yer_gece"), TEXT("yer_kaynarca"), TEXT("yer_dere"), TEXT("yer_yagmur"), TEXT("yer_kar"), TEXT("yer_carsi"), TEXT("yer_ocak") };
/** Whose festival it is, by its id in data/festivals.json. */
const TPair<const char*, const TCHAR*> Feasts[] = { { "buz_cozulumu", TEXT("muzik_senlik_akar") }, { "ucurtma_gunu", TEXT("muzik_senlik_esin") }, { "hasat_davulu", TEXT("muzik_senlik_kaya") }, { "kor_gecesi", TEXT("muzik_senlik_kor") }, { "dort_nefes", TEXT("muzik_dort_nefes") } };
/** What is to be heard beside a building while somebody works there. */
const TPair<const char*, const TCHAR*> Trades[] = {
	{ "pazar", TEXT("is_kap") }, { "kor_komur", TEXT("is_ates") }, { "kor_demirci", TEXT("is_ors") }, { "kor_camci", TEXT("is_cam") }, { "kor_lak", TEXT("is_firca") }, { "kor_fener", TEXT("is_kagit") }, { "kor_kavurma", TEXT("is_yaprak") }, { "kor_cayevi", TEXT("is_kap") }, { "kor_kaplica", TEXT("is_su") },
	{ "akar_balikci", TEXT("is_su") }, { "akar_tekne", TEXT("is_testere") }, { "akar_dokuma", TEXT("is_tezgah") }, { "akar_tuz", TEXT("is_yaprak") }, { "akar_sera", TEXT("is_su") }, { "akar_ilac", TEXT("is_havan") }, { "akar_buzhane", TEXT("is_kap") },
	{ "kaya_tas", TEXT("is_tas") }, { "kaya_comlek", TEXT("is_camur") }, { "kaya_teras", TEXT("is_su") }, { "kaya_cay", TEXT("is_yaprak") }, { "kaya_maden", TEXT("is_kazma") }, { "kaya_orman", TEXT("is_balta") }, { "kaya_asevi", TEXT("is_kap") }, { "kaya_davul", TEXT("is_davul") },
	{ "esin_degirmen", TEXT("is_degirmen") }, { "esin_ucurtma", TEXT("is_kagit") }, { "esin_kagit", TEXT("is_kagit") }, { "esin_keci", TEXT("is_keci") }, { "esin_tutsu", TEXT("is_havan") }, { "esin_canci", TEXT("is_can") }, { "esin_kitaplik", TEXT("is_kagit") } };
/** These the wind plays, day and night. */
const TPair<const char*, const TCHAR*> Winds[] = { { "akar_canlar", TEXT("is_can") }, { "esin_org", TEXT("is_org") } };

template <int N> FName Find(const TPair<const char*, const TCHAR*> (&List)[N], const std::string& Id)
{
	for (const auto& P : List) if (Id == P.Key) return P.Value;
	return FName();
}
float Between(float A, float B, float X) { return FMath::SmoothStep(0.f, 1.f, (X - A) / (B - A)); }   // B may lie below A
}

float ANefesSound::Volume(ENefesVolume Which)
{
	float& V = Volumes[int32(Which)];
	if (V < 0) { V = Which == ENefesVolume::Music ? .7f : .8f; GConfig->GetFloat(TEXT("Nefes.Ses"), VolumeKeys[int32(Which)], V, GGameUserSettingsIni); V = FMath::Clamp(V, 0.f, 1.f); }
	return V;
}
void ANefesSound::SetVolume(ENefesVolume Which, float To)
{
	Volumes[int32(Which)] = FMath::Clamp(To, 0.f, 1.f);
	GConfig->SetFloat(TEXT("Nefes.Ses"), VolumeKeys[int32(Which)], Volumes[int32(Which)], GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}
void ANefesSound::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(false);
	if (!GEngine->UseSound()) return;
	UObjectLibrary* Library = UObjectLibrary::CreateLibrary(USoundWave::StaticClass(), false, false);
	Library->LoadAssetsFromPath(TEXT("/Game/Audio"));
	TArray<USoundWave*> All;
	Library->GetObjects(All);
	for (USoundWave* W : All)
	{
		Waves.Add(W->GetFName(), W);
		if (W->GetName().StartsWith(TEXT("muzik_"))) W->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;      // a piece that waits, faded out, goes on later
	}
	T = UNefesTown::Get(this);
	const APlayerController* C = GetWorld()->GetFirstPlayerController();
	Eye = C ? Cast<ANefesCamera>(C->GetPawn()) : nullptr;
	if (Waves.IsEmpty() || !T) return;
	for (int32 I = 0; I < VoiceCount; ++I)
	{
		UAudioComponent* A = NewObject<UAudioComponent>(this);
		A->bAutoActivate = false; A->bAllowSpatialization = false; A->bIsUISound = true; A->Priority = 10;
		if (I >= Deniz) if (USoundWave* W = Wave(PlaceNames[I - Deniz])) { W->bLooping = true; A->SetSound(W); }
		A->RegisterComponent();
		Voices.Add(A);
	}
	Near = NewObject<USoundAttenuation>(this);
	FSoundAttenuationSettings& S = Near->Attenuation;
	S.bAttenuate = S.bSpatialize = true; S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound; S.dBAttenuationAtMax = -26;
	Far = NewObject<USoundAttenuation>(this);
	S.AttenuationShape = EAttenuationShape::Sphere; S.AttenuationShapeExtents = FVector(1800, 0, 0); S.FalloffDistance = 5000;   // from the usual 45 m of the camera the ear is 16 m away: full there, 10 dB less at the edge of what sounds
	Far->Attenuation = S; Far->Attenuation.AttenuationShapeExtents = FVector(4500, 0, 0); Far->Attenuation.FalloffDistance = 14000;
	auto Have = [this](FName N) { if (!Waves.Contains(N)) UE_LOG(LogNefes, Error, TEXT("no sound: %s"), *N.ToString()); };
	for (const auto& P : Feasts) Have(P.Value);
	for (const auto& P : Trades) Have(P.Value);
	for (const auto& P : Winds) Have(P.Value);
	for (const TCHAR* N : PlaceNames) Have(N);
	for (int32 F = 0; F < 4; ++F)
	{
		for (const TCHAR* N : { TEXT("bas"), TEXT("tut"), TEXT("son") }) Have(*FString::Printf(TEXT("cagri_%s_%s"), Lands[F], N));
		for (const TCHAR* N : { TEXT("nefes"), TEXT("kalk"), TEXT("adim") }) Have(*FString::Printf(TEXT("eski_%s_%s"), Lands[F], N));
		if (const TObjectPtr<USoundWave>* W = Waves.Find(*FString::Printf(TEXT("cagri_%s_tut"), Lands[F]))) (*W)->bLooping = true;
	}
	for (int32 U = 1; U < 8; ++U) Have(*(TEXT("birlik_") + FString(UTF8_TO_TCHAR(nefes::UnionIds[U]))));
	for (int32 N = 2; N < 5; ++N) Have(*FString::Printf(TEXT("muzik_cember_%d"), N));
	auto Fresh = [this] { Newest = T->Town.nextId - 1; for (int32& D : Doing) D = -1; for (auto& [Id, A] : Held) if (A) A->Stop(); Held.Empty(); };
	T->Renewed.AddWeakLambda(this, Fresh); Fresh();
	T->Noticed.AddUObject(this, &ANefesSound::Heard);
	SetActorTickEnabled(true);
}
ANefesSound* ANefesSound::Get(const UObject* From)
{
	const UWorld* W = From ? From->GetWorld() : nullptr;
	if (!W) return nullptr;
	TActorIterator<ANefesSound> It(W);
	return It ? *It : nullptr;
}
USoundWave* ANefesSound::Wave(FName Name)
{
	TArray<USoundWave*, TInlineAllocator<8>> Takes;
	while (const TObjectPtr<USoundWave>* W = Waves.Find(Takes.IsEmpty() ? Name : FName(*FString::Printf(TEXT("%s-%d"), *Name.ToString(), Takes.Num() + 1)))) Takes.Add(*W);
	if (Takes.IsEmpty()) return nullptr;
	int32& Was = Last.FindOrAdd(Name, -1);
	int32 Now = FMath::RandRange(0, Takes.Num() - 1);
	if (Now == Was) Now = (Now + 1) % Takes.Num();
	return Takes[Was = Now];
}
void ANefesSound::Play(const UObject* From, const TCHAR* Name, float Volume, float Pitch)
{
	ANefesSound* S = Get(From);
	if (USoundWave* W = S ? S->Wave(Name) : nullptr) UGameplayStatics::PlaySound2D(S, W, Volume * ANefesSound::Volume(ENefesVolume::Sound), Pitch);
}
void ANefesSound::There(const UObject* From, const TCHAR* Name, float X, float Y, float High, float Loud)
{
	if (ANefesSound* S = Get(From); S && S->T) S->At(Name, X, Y, High, Loud, FMath::FRandRange(.96f, 1.04f), FCString::Strncmp(Name, TEXT("eski_"), 5) == 0);
}
void ANefesSound::Stroke(const UObject* From, int32 Folk) { if (ANefesSound* S = Get(From)) S->AtTable = Folk; }
FName ANefesSound::VoiceOf(const nefes::Town& Town, const nefes::Item& Item, float& Pitch)
{
	const std::string& V = Town.craft->blueprints[size_t(Item.blueprint)].voice;
	if (V.empty() || Item.parts.empty()) return FName();
	// Heavy things speak low, hard ones high: one of ten notes of d major without its fourth and seventh.
	static const int32 Notes[] = { -12, -10, -8, -5, -3, 0, 2, 4, 7, 9 };
	Pitch = FMath::Pow(2.f, Notes[FMath::Clamp(FMath::RoundToInt32(4.5f + .7f * (Item.props[nefes::Hard] - Item.props[nefes::Heavy])), 0, 9)] / 12.f);
	if (V != "can") return *(TEXT("cal_") + UNefesTown::Say(V));
	// A bell sounds like what it is made of. FamilyIds: tas maden kil cam ahsap lif post ...
	const auto& F = Item.parts[0].family;
	const float Of[] = { F[1], F[3], F[0] + F[2], F[4] + F[5] + F[6] };
	static const TCHAR* const Kinds[] = { TEXT("cal_can_maden"), TEXT("cal_can_cam"), TEXT("cal_can_tas"), TEXT("cal_can_ahsap") };
	return Kinds[Algo::MaxElement(Of) - Of];
}
bool ANefesSound::Ring(const UObject* From, const nefes::Item& Item)
{
	const UNefesTown* T = UNefesTown::Get(From);
	float Pitch = 1;
	const FName N = VoiceOf(T->Town, Item, Pitch);
	if (!N.IsNone()) Play(From, *N.ToString(), .4f + .06f * FMath::Clamp(Item.sound, 0.f, 10.f), Pitch);
	return !N.IsNone();
}
void ANefesSound::At(FName Name, float X, float Y, float High, float Loud, float Pitch, bool bFar)
{
	UE_LOG(LogNefes, Log, TEXT("place: %s"), *Name.ToString());
	if (USoundWave* W = Wave(Name)) UGameplayStatics::PlaySoundAtLocation(this, W, T->OnGround(X, Y) + FVector(0, 0, High * 100), FRotator::ZeroRotator, 2.1f * Loud * Volume(ENefesVolume::Place), Pitch, 0, bFar ? Far : Near);
}

// ---------------------------------------------------------------- what happens
void ANefesSound::Heard(const nefes::Notice& N)
{
	using nefes::Notice;
	if (pages::Open == TEXT("baslik")) return;
	if (N.kind == Notice::Source)
	{
		// The land answers, and everything else holds its breath.
		const nefes::Building* B = T->Town.building(N.building);
		const FName Name(*FString::Printf(TEXT("muzik_uyanis_%s"), Lands[B ? FMath::Min(int32(T->Town.def(*B).folk), 3) : 0]));
		if (USoundWave* W = Wave(Name)) { Voices[Sting]->SetSound(W); Voices[Sting]->Play(); Fades[Sting] = { 1, 1, 1, -1 }; }
		return;
	}
	const nefes::Item* Made = N.kind == Notice::Made && !T->Town.items.empty() ? &T->Town.items.back() : nullptr;
	FString Name;
	switch (N.kind)
	{
	case Notice::Built: Name = TEXT("kuruldu"); break;
	case Notice::Removed: Name = TEXT("kaldirildi"); break;
	case Notice::Made: Name = TEXT("bitti"); break;
	case Notice::Joined: Name = TEXT("geldi"); break;
	case Notice::Joy: Name = TEXT("dost"); break;
	case Notice::WishNew: Name = TEXT("istek"); break;
	case Notice::WishDone: Name = TEXT("istek_tamam"); break;
	case Notice::Letter: Name = TEXT("mektup"); break;
	case Notice::Unlock: Name = TEXT("acildi"); break;
	case Notice::Season: Name = TEXT("mevsim"); break;
	case Notice::Festival: Name = TEXT("senlik"); break;
	case Notice::Visitor: Name = TEXT("konuk"); break;
	case Notice::Say: Name = TEXT("kagit"); break;
	case Notice::Scroll: Name = TEXT("kap"); break;
	case Notice::Refused: Name = TEXT("yok"); break;
	case Notice::Discovery:
	{
		// A named thing is told in the voice of its people, with the words of the valley; a trait only hums them.
		const auto& All = T->Town.craft->compounds;
		const auto It = std::find_if(All.begin(), All.end(), [&](const nefes::Compound& C) { return C.name == N.title; });
		Name = It == All.end() ? FString(TEXT("ozellik")) : FString::Printf(TEXT("kesif_%s"), Lands[It->folk == Folk::Ortak ? FMath::RandRange(0, 3) : int32(It->folk)]);
		break;
	}
	default: return;
	}
	const double Now = FPlatformTime::Seconds();
	double& Was = Told.FindOrAdd(*Name, 0);
	if (Now - Was < (N.kind == Notice::Refused ? .25 : 1.5)) return;          // ten things at once are one sound
	Was = Now;
	Play(this, *Name);
	if (Made && Made->sound > 0) { FTimerHandle H; GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this, Id = Made->id] { if (const nefes::Item* I = T->Town.item(Id)) Ring(this, *I); }), 1.1f, false); }
}

// ---------------------------------------------------------------- music
bool ANefesSound::Fitting(TArray<FName, TInlineAllocator<4>>& Out) const
{
	const nefes::Town& W = T->Town;
	// A piece takes half a day of the valley: what counts is where the sun will stand in the middle of it.
	const float Then = FMath::Fmod(W.hour() + 3 * FMath::Min(T->Speed, 1.f), 24.f);
	const bool bNight = Then > 20.5f || Then < 5, bTitle = pages::Open == TEXT("baslik");
	const FName Common = bNight ? TEXT("muzik_ortak_gece") : Seasons[W.season()], Feast = Find(Feasts, W.festival);
	if (bTitle) Out.Add(TEXT("muzik_baslik"));
	else if (!Feast.IsNone()) Out.Add(Feast);
	else if (Here < 4)
	{
		if (!bNight && W.source[size_t(Here)]) Out.Add(*FString::Printf(TEXT("muzik_%s_uyanik"), Lands[Here]));
		Out.Add(*FString::Printf(TEXT("muzik_%s_%s"), Lands[Here], bNight ? TEXT("gece") : TEXT("gunduz")));
	}
	Out.Add(Common);
	return bTitle || !Feast.IsNone();
}
void ANefesSound::Begin(EVoice V, TConstArrayView<FName> Pieces, bool bFirst)
{
	FName Best = Pieces[0];
	if (!bFirst) for (const FName P : Pieces) if (Order.FindRef(P) < Order.FindRef(Best)) Best = P;
	if (V == Song) Piece = Best, bNew = false;
	Order.Add(Best, ++Count);
	USoundWave* W = Wave(Best);
	if (!W) return;
	Voices[V]->SetSound(W); Voices[V]->Play();
	Fades[V] = { 1, 1, .2f, -1 };                                             // every piece has its own beginning
	UE_LOG(LogNefes, Display, TEXT("music: %s"), *Best.ToString());
}
void ANefesSound::Music(float Dt)
{
	// The land changes when the camera has stayed in another one for a while.
	const int32 X = FMath::Clamp(int32(Eye->Now.X), 0, nefes::MapSize - 1), Y = FMath::Clamp(int32(Eye->Now.Y), 0, nefes::MapSize - 1);
	const int32 Now = Eye->Far > 150 ? 4 : int32(T->Town.land.region[nefes::Land::at(X, Y)]);
	Stay = Now == Maybe ? Stay + Dt : 0; Maybe = Now;
	if (Stay > 25 || Mood == TEXT("muzik_baslik")) Here = Now;

	TArray<FName, TInlineAllocator<4>> Fits;
	const FName Was = Mood;
	Mood = Fitting(Fits) ? Fits[0] : FName();
	FFade &S = Fades[Song], &B = Fades[Bench];
	const bool bSting = Voices[Sting]->IsPlaying();
	AtBench = pages::Open == TEXT("zanaat") ? AtBench + Dt : 0;
	const bool bBench = AtBench > 2.5f && !bSting && Mood.IsNone();

	// The workshop has its own quiet music; the other one waits where it was and goes on afterwards.
	if (bBench)
	{
		if (!Voices[Bench]->IsPlaying()) { if (S.Now <= .3f && (BenchQuiet -= Dt) <= 0) { Begin(Bench, { TEXT("muzik_atolye"), TEXT("muzik_atolye_2") }, false); BenchQuiet = FMath::FRandRange(15.f, 30.f); } }
		else B.To = 1, B.Rate = .3f;
	}
	else B.To = 0, B.Rate = .25f, BenchQuiet = 0;

	// What does not belong here any more goes: soon when a festival or the title begins or ends, slowly when the camera went to another land.
	if (Mood != Was && !Mood.IsNone()) bNew = true;
	if (!Piece.IsNone() && !bLeave)
	{
		if (Mood != Was) bLeave = Piece != Mood, S.Rate = Mood.IsNone() ? .15f : .22f;
		for (int32 L = 0; L < 4 && Here < 4 && Mood.IsNone(); ++L) if (L != Here && Piece.ToString().StartsWith(FString::Printf(TEXT("muzik_%s_"), Lands[L]))) bLeave = true, S.Rate = .1f;
		if (bLeave) Quiet = Mood.IsNone() ? 4 : .5f;
	}
	const bool bHeld = bBench || bSting || Fades[Round].To > 0;
	UAudioComponent* A = Voices[Song];
	S.To = bHeld || bLeave ? 0 : 1;
	if (!bLeave) S.Rate = .3f;
	if (Piece.IsNone()) { if (!bHeld && (Quiet -= Dt) <= 0) Begin(Song, Fits, bNew); }
	else if (bLeave) { if (S.Now <= 0 || !A->IsPlaying()) { A->SetPaused(false); A->Stop(); Piece = FName(); bLeave = false; } }
	else if (bHeld) { if (S.Now <= 0) A->SetPaused(true); }
	else if (B.Now > .3f) S.To = 0;
	else if (A->bIsPaused) A->SetPaused(false);
	else if (!A->IsPlaying()) Piece = FName(), Quiet = Mood.IsNone() ? FMath::FRandRange(20.f, 45.f) : 8;
	if (bSting) Quiet = 12;
}

// ---------------------------------------------------------------- the place the camera looks at
void ANefesSound::Places()
{
	const nefes::Town& W = T->Town;
	const nefes::Land& L = W.land;
	const FVector2f P = Eye->Now;
	const float Close = 1 - Between(25, 170, Eye->Far), Hour = W.hour(), Up = L.heightAt(P.X, P.Y);
	const float Day = Between(4.3f, 6, Hour) * Between(20, 18.3f, Hour), River = T->Town.land.river(P.X, P.Y);
	const int32 Season = W.season();
	const bool bWet = W.sky() == nefes::Sky::Yagis;
	float Sea = 0;
	for (int32 I = 0; I < 24; ++I)
	{
		const float A = I * 2.4f, R = 2 + I * .55f, X = P.X + R * FMath::Cos(A), Y = P.Y + R * FMath::Sin(A);
		if (L.heightAt(X, Y) < .05f && L.abyss(X, Y) < 0 && L.river(X, Y) > 3) Sea += 1.f / 24;
	}
	float Hot = 0, Brook = Between(13, 3, River);
	for (const nefes::Pool& O : L.pools) { const float D = FVector2f::Distance(P, FVector2f(O.x, O.y)) - O.r; float& To = O.folk == Folk::Kor ? Hot : Brook; To = FMath::Max(To, Between(9, 1, D) * (O.folk == Folk::Kor ? 1.f : .6f)); }
	for (const nefes::Stream& O : L.streams) if (O.folk != Folk::Ortak && W.source[size_t(O.folk)]) for (const auto& Q : O.line) Brook = FMath::Max(Brook, Between(11, 2, FVector2f::Distance(P, FVector2f(Q[0], Q[1]))));
	int32 Crowd = 0;
	for (const nefes::Person& H : W.people) Crowd += !H.inside && H.doing != nefes::Doing::Uyuyor && FVector2f::DistSquared(P, FVector2f(H.x, H.y)) < 14 * 14;

	static const float Birds[] = { 1, .8f, .5f, .12f }, Insects[] = { .4f, 1, .3f, 0 }, Crickets[] = { .55f, 1, .5f, 0 };
	const float High = Between(7, 30, Up), Dry = bWet ? .15f : 1, Shore = FMath::Min(Sea * 2.2f, 1.f);
	float To[VoiceCount] = {};
	To[Deniz] = Shore * (.45f + .55f * Close);
	To[Ruzgar] = FMath::Min(1.f, .12f + .5f * High + .45f * Between(-9, 1, L.abyss(P.X, P.Y)) + .3f * (1 - Close) + (bWet ? .15f : 0) + (W.sky() == nefes::Sky::Bulut ? .08f : 0));
	To[Kuslar] = Day * Birds[Season] * Dry * (Hour < 9 ? 1 : .6f) * (1 - .6f * Shore) * (.35f + .65f * Close) * (1 - .5f * High);
	To[Cayir] = Day * Insects[Season] * Dry * (1 - Shore) * Close * (1 - High);
	To[Gece] = (1 - Day) * Crickets[Season] * Dry * (1 - .5f * Shore) * (.3f + .7f * Close) * (1 - .8f * High);
	To[Kaynarca] = .6f * Hot * Close;
	To[Dere] = Brook * Close * (Season == 3 ? .5f : 1);
	To[Yagmur] = bWet && Season != 3 ? .7f : 0;
	To[Kar] = Season == 3 ? (bWet ? 1 : .35f) : 0;
	To[Carsi] = FMath::Min(1.f, Crowd / 14.f) * Close * (W.festival.empty() ? .8f : 1);
	To[Ocak] = Between(12, 3, FVector2f::Distance(P, FVector2f(L.hearthX + 2.5f, L.hearthY + 2.5f))) * Close * Close;
	// Under a page, and while a land answers, the outside steps back.
	const float Back = Voices[Sting]->IsPlaying() ? .35f : pages::Open == TEXT("baslik") ? .5f : T->bPaused ? .4f : 1;
	for (int32 I = Deniz; I < VoiceCount; ++I) Fades[I].To = To[I] * Back, Fades[I].Rate = .35f;
}
void ANefesSound::Works(float Dt)
{
	const nefes::Town& W = T->Town;
	const FVector2f P = Eye->Now;
	if (Eye->Far > 110 || T->bPaused || T->Speed <= 0 || pages::Open == TEXT("baslik")) return;
	const auto Dist = [&](const nefes::Building& B) { return FVector2f::Distance(P, FVector2f(B.x + 1.5f, B.y + 1.5f)); };
	const bool bBreeze = FMath::FRand() < .3f + .5f * Fades[Ruzgar].Now;
	if ((NextWork -= Dt) <= 0)
	{
		TArray<TPair<const nefes::Building*, FName>, TInlineAllocator<16>> Busy;
		for (const nefes::Building& B : W.buildings)
		{
			if (!B.done || B.id == LastWork || Dist(B) > 17) continue;
			const std::string& Id = W.def(B).id;
			if (const FName Blown = Find(Winds, Id); !Blown.IsNone()) { if (bBreeze) Busy.Emplace(&B, Blown); }
			else if (const FName Trade = Find(Trades, Id); !Trade.IsNone() && std::any_of(W.people.begin(), W.people.end(), [&](const nefes::Person& H) { return H.at == B.id && H.doing == nefes::Doing::Isinde; })) Busy.Emplace(&B, Trade);
		}
		NextWork = FMath::FRandRange(2.2f, 4.5f) * (Busy.Num() < 2 ? 1.8f : 1);
		LastWork = -1;
		if (!Busy.IsEmpty()) { const auto& [B, Name] = Busy[FMath::RandHelper(Busy.Num())]; LastWork = B->id; At(Name, B->x + W.def(*B).w * .5f, B->y + W.def(*B).d * .5f, 2, .9f, FMath::FRandRange(.97f, 1.03f)); }
	}
	if ((NextRing -= Dt) <= 0)
	{
		// What hangs in the wind sounds by itself; a drum or a flute only when somebody is there to play it.
		NextRing = FMath::FRandRange(5.f, 12.f);
		TArray<const nefes::Building*, TInlineAllocator<16>> Hung;
		for (const nefes::Building& B : W.buildings)
		{
			const nefes::Item* I = B.show >= 0 && Dist(B) < 15 ? W.item(B.show) : nullptr;
			if (!I || I->sound < 1) continue;
			const std::string& V = W.craft->blueprints[size_t(I->blueprint)].voice;
			if (V == "can" || V == "cingirak" || V == "su" ? bBreeze : std::any_of(W.people.begin(), W.people.end(), [&](const nefes::Person& H) { return !H.inside && FVector2f::Distance(FVector2f(H.x, H.y), FVector2f(B.x + 1.5f, B.y + 1.5f)) < 5; })) Hung.Add(&B);
		}
		float Pitch = 1;
		if (!Hung.IsEmpty()) if (const nefes::Building* B = Hung[FMath::RandHelper(Hung.Num())]; const nefes::Item* I = W.item(B->show)) if (const FName N = VoiceOf(W, *I, Pitch); !N.IsNone()) At(N, B->x + 1.f, B->y + 1.f, 3, .35f + .05f * FMath::Min(I->sound, 10.f), Pitch);
	}
	if ((NextAnimal -= Dt) <= 0)
	{
		NextAnimal = FMath::FRandRange(16.f, 45.f);
		const float Hour = W.hour(), A = FMath::FRand() * TWO_PI, R = FMath::FRandRange(7.f, 14.f);
		const bool bDay = Hour > 6 && Hour < 19;
		const TCHAR* Who = nullptr;
		if (Fades[Deniz].Now > .3f) Who = bDay ? TEXT("hayvan_marti") : nullptr;
		else if (bDay) Who = Here == int32(Folk::Kor) ? TEXT("hayvan_karga") : nullptr;
		else if (W.season() != 3 && Here != int32(Folk::Kor)) Who = TEXT("hayvan_baykus");
		if (Who && W.sky() != nefes::Sky::Yagis) At(Who, P.X + R * FMath::Cos(A), P.Y + R * FMath::Sin(A), 8, .8f, FMath::FRandRange(.95f, 1.04f));
	}
}
// ---------------------------------------------------------------- calling (docs/CALLING.md)
void ANefesSound::Callings(float Dt)
{
	const nefes::Town& W = T->Town;
	const FVector2f P = Eye->Now;
	const bool bStill = T->bPaused || T->Speed <= 0 || pages::Open == TEXT("baslik");
	const auto Name = [](const TCHAR* Kind, int32 Folk, const TCHAR* Part) { return FName(*FString::Printf(TEXT("%s_%s_%s"), Kind, Lands[Folk], Part)); };

	// The hand: a breath leaves its place, comes along, and is let go.
	int32 Now = AtTable;
	if (Now < 0 && T->Hand == ENefesHand::Call && !T->Drawn.empty() && size_t(T->HandCalling) < T->Defs.callings.size()) Now = int32(T->Defs.callings[size_t(T->HandCalling)].folk);
	if (Now > 3) Now = -1;
	if (Now != InHand)
	{
		if (Now >= 0) { Play(this, *Name(TEXT("cagri"), Now, TEXT("bas")).ToString()); if (USoundWave* L = Wave(Name(TEXT("cagri"), Now, TEXT("tut")))) Voices[Hand]->SetSound(L), Voices[Hand]->Play(); }
		else if (pages::Open == TEXT("zanaat")) Play(this, *Name(TEXT("cagri"), InHand, TEXT("son")).ToString());      // on the land it goes on by itself
		InHand = Now;
	}
	Fades[Hand].To = InHand >= 0 ? 1 : 0; Fades[Hand].Rate = 1.4f;

	// What is called: it sounds where it is on its way, the Keeper's from further off, and of the town's only a few at a time.
	int32 Top = Newest, Callers = 0, Floor = -1;
	TSet<int32, DefaultKeyFuncs<int32>, TInlineSetAllocator<16>> Going;
	for (const nefes::Called& C : W.called)
	{
		Top = FMath::Max(Top, C.id);
		const bool bJust = C.id > Newest, bKeeper = C.person < 0;
		if (C.way.empty()) continue;
		if (bJust && C.unity != nefes::Union::None) At(*(TEXT("birlik_") + FString(UTF8_TO_TCHAR(nefes::UnionIds[int32(C.unity)]))), C.way.back().x, C.way.back().y, 2, 1.3f, 1, true);
		if (W.day >= C.shown || int32(C.folk) > 3) continue;
		if (const nefes::Building* B = C.building >= 0 ? W.building(C.building) : nullptr; B && W.def(*B).id == "cember") { ++Callers; Floor = B->id; continue; }      // a round has its music
		const float U = float(C.way.size() - 1) * FMath::Clamp(float((W.day - C.from) / FMath::Max(C.shown - C.from, 1e-6)), 0.f, 1.f);
		const nefes::Spot A = C.way[size_t(U)], E = C.way[FMath::Min(size_t(U) + 1, C.way.size() - 1)];
		const float X = FMath::Lerp(A.x, E.x, FMath::Frac(U)), Y = FMath::Lerp(A.y, E.y, FMath::Frac(U)), D = FVector2f::Distance(P, FVector2f(X, Y));
		const bool bHas = Held.Contains(C.id);
		if (bStill || D > (bKeeper ? 40 : 15) + (bHas ? 3 : 0) || (!bHas && !bKeeper && Held.Num() >= 3)) continue;
		Going.Add(C.id);
		if (bHas) { if (UAudioComponent* S = Held[C.id]) S->SetWorldLocation(T->OnGround(X, Y) + FVector(0, 0, 100)); continue; }
		if (bJust && !bKeeper) At(Name(TEXT("cagri"), int32(C.folk), TEXT("bas")), X, Y, 1, .7f, FMath::FRandRange(.98f, 1.02f));
		UAudioComponent* S = UGameplayStatics::SpawnSoundAtLocation(this, Wave(Name(TEXT("cagri"), int32(C.folk), TEXT("tut"))), T->OnGround(X, Y) + FVector(0, 0, 100), FRotator::ZeroRotator, 1, 1, 0, Near, nullptr, false);
		if (S) S->FadeIn(.8f, (bKeeper ? 1.9f : 1.1f) * Volume(ENefesVolume::Place));
		Held.Add(C.id, S);
	}
	Newest = Top;
	for (auto It = Held.CreateIterator(); It; ++It)
	{
		if (Going.Contains(It.Key())) continue;
		if (UAudioComponent* S = It.Value())
		{
			const auto C = std::find_if(W.called.begin(), W.called.end(), [&](const nefes::Called& O) { return O.id == It.Key(); });
			if (C != W.called.end() && W.day >= C->shown) { const FVector2f To = UNefesTown::Tiles(S->GetComponentLocation()); At(Name(TEXT("cagri"), int32(C->folk), TEXT("son")), To.X, To.Y, 1, C->person < 0 ? 1 : .6f); }
			S->bAutoDestroy = true; S->FadeOut(1.f, 0);
		}
		It.RemoveCurrent();
	}

	// A round: as many voices as there are callers, and it is played to its end, for by then there is tea.
	const nefes::Building* B = Floor >= 0 ? W.building(Floor) : nullptr;
	const bool bPlays = Voices[Round]->IsPlaying();
	if (B && Callers > 1 && !bPlays && !bStill && FVector2f::Distance(P, FVector2f(B->x + 3.f, B->y + 3.f)) < 40)
	{
		if ((NextRound -= Dt) <= 0) { Begin(Round, { FName(*FString::Printf(TEXT("muzik_cember_%d"), FMath::Min(Callers, 4))) }, true); NextRound = 6; }
	}
	else if (!bPlays) NextRound = 2.5f, Fades[Round].To = 0;                 // so long the others may take to join in
	if (bPlays)
	{
		float Best = 1e9f;
		for (const nefes::Building& O : W.buildings) if (W.def(O).id == "cember") Best = FMath::Min(Best, FVector2f::Distance(P, FVector2f(O.x + 3.f, O.y + 3.f)));
		Fades[Round].To = Best < 45 && pages::Open != TEXT("baslik") && !Voices[Sting]->IsPlaying() ? 1 : 0; Fades[Round].Rate = .3f;
	}

	// The old neighbors: one hears them breathe before one knows what it is.
	for (const nefes::OldOne& O : W.old)
	{
		const int32 F = int32(O.folk);
		if (F > 3) continue;
		const int32 Was = Doing[F];
		Doing[F] = O.doing;
		if (O.doing == 1 && Was == 0) { At(Name(TEXT("eski"), F, TEXT("kalk")), O.x, O.y, 8, 1.5f, 1, true); NextBreath[F] = 14; }
		if (bStill || O.doing == 1 || O.doing == 2 || (NextBreath[F] -= Dt) > 0) continue;
		NextBreath[F] = FMath::FRandRange(8.f, 11.f);
		if (FVector2f::Distance(P, FVector2f(O.x, O.y)) < 26 && Eye->Far < 130) At(Name(TEXT("eski"), F, TEXT("nefes")), O.x, O.y, 4, .9f, FMath::FRandRange(.96f, 1.03f), true);
	}
}
void ANefesSound::Tick(float Dt)
{
	Super::Tick(Dt);
	APlayerController* C = GetWorld()->GetFirstPlayerController();
	if (!Eye) Eye = C ? Cast<ANefesCamera>(C->GetPawn()) : nullptr;
	if (!Eye || !T->Town.defs) return;
	Music(Dt);
	if ((NextPlace -= Dt) <= 0) NextPlace = .4f, Places();
	Works(Dt);
	Callings(Dt);
	// The ear stands between what one looks at and the eye: near when one is near.
	const FVector Focus = T->OnGround(Eye->Now.X, Eye->Now.Y);
	C->SetAudioListenerOverride(nullptr, FMath::Lerp(Focus, Eye->GetActorLocation(), .35), FRotator(0, Eye->YawNow, 0));
	for (int32 I = 0; I < VoiceCount; ++I)
	{
		FFade& F = Fades[I];
		UAudioComponent* A = Voices[I];
		F.Now = FMath::FInterpConstantTo(F.Now, F.To, Dt, F.Rate);
		if (I >= Deniz && F.To > .02f && !A->IsPlaying() && A->Sound) A->Play(FMath::FRand() * A->Sound->GetDuration() * .9f), F.Set = -1;
		if (I != Song && F.Now <= 0 && F.To <= 0 && A->IsPlaying()) A->Stop();
		const float V = FMath::Max(F.Now * F.Now * (3 - 2 * F.Now) * Volume(I == Hand ? ENefesVolume::Sound : I < Deniz ? ENefesVolume::Music : ENefesVolume::Place), .0001f);
		if (FMath::Abs(V - F.Set) > .002f) A->SetVolumeMultiplier(F.Set = V);
	}
}
