#include "Game/NefesTape.h"
#include "Core/Elements.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/Goods.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/NefesMode.h"
#include "Game/NefesTown.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMemory.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "SceneManagement.h"
#include "SceneView.h"
#include "StaticMeshResources.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SViewport.h"
#include "World/NefesCamera.h"

ANefesTape::ANefesTape() { PrimaryActorTick.bCanEverTick = true; }

/** A tape that finds something wrong: the finished game keeps no log, so it is also written to wrong.txt beside the tape, and tools/vega.sh ends with 1. */
static void Wrong(const FString& File, const FString& What)
{
	UE_LOG(LogNefes, Error, TEXT("tape: %s"), *What);
	FFileHelper::SaveStringToFile(What + TEXT("\n"), *(FPaths::GetPath(File) / TEXT("wrong.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}

void ANefesTape::Do(const nefes::Json& S)
{
	UNefesTown* T = UNefesTown::Get(this);
	const std::string& What = S["do"].str();
	auto Def = [&](const char* Key) { const int I = T->Defs.building(S[Key].str()); if (I < 0) Wrong(File, TEXT("no building ") + UNefesTown::Say(S[Key].str())); return I; };
	std::string No;
	if (S.has("holding") && S["holding"].whole() != int(T->Hand)) return;      // the next place is only tried while the house is still in the hand
	Wait = S["wait"].num();
	if (What == "place")
	{
		// A tape builds whatever it likes: opened and paid for.
		if (const int D = Def("def"); D >= 0) { T->Town.openBuildings[D] = 1; if (!T->Town.winter) for (const nefes::Amount& C : T->Defs.buildings[D].cost) T->Town.store[C.good] += C.n; No = T->Town.place(D, S["x"].whole(), S["y"].whole(), S["turn"].whole()); if (S["try"].yes()) No.clear(); }
		if (S["now"].yes(true) && !T->Town.buildings.empty()) T->Town.buildings.back().built = 1;
	}
	else if (What == "move" || What == "remove")
	{
		const int I = S["nth"].whole(), N = int(T->Town.buildings.size()), Id = T->Town.buildings[size_t(I < 0 ? FMath::Max(0, N + I) : FMath::Min(I, N - 1))].id;
		if (std::string Why = What == "move" ? T->Town.move(Id, S["x"].whole(), S["y"].whole(), S["turn"].whole()) : T->Town.remove(Id); !S["try"].yes()) No = Why;
	}
	else if (What == "new") { T->bWinter = S["winter"].yes(T->bWinter); T->Start(uint32(S["seed"].whole(1)), nefes::Folk::Kor, S["landing"].whole(), S["hard"].whole(1)); }
	else if (What == "sign")
	{
		// Puts a state into the core that it would take days to come to, for looking at it: "damp", "foul", "snow", "strength", "smoke", "blaze" in a round patch x, y, r of so much "v"; "sow" a crop from x, y to x2, y2; "fire" and "wear" of the nth building; "body": fed, warm, watered, strength and ill (the lungs, 1 is death) of the nth person.
		nefes::Town& W = T->Town; const std::string& Of = S["of"].str(); const size_t All = size_t(nefes::MapSize) * nefes::MapSize; const int32 N = int32(W.buildings.size()), I = S["nth"].whole() < 0 ? N + S["nth"].whole() : S["nth"].whole();
		auto Full = [&](std::vector<float>& F, float Is) { if (F.size() != All) F.assign(All, Is); };
		Full(W.fields.damp, .5f); Full(W.fields.strength, .6f); for (std::vector<float>* F : { &W.fields.foul, &W.fields.snow, &W.fields.smoke }) Full(*F, 0);
		std::vector<float>* F = Of == "damp" ? &W.fields.damp : Of == "foul" ? &W.fields.foul : Of == "snow" ? &W.fields.snow : Of == "strength" ? &W.fields.strength : Of == "smoke" ? &W.fields.smoke : Of == "blaze" ? &W.fields.blaze : nullptr; Full(W.fields.blaze, 0);
		if (F) for (size_t K = 0; K < All; ++K) (*F)[K] = FMath::Lerp((*F)[K], S["v"].num(), 1 - FMath::SmoothStep(.6f, 1.f, FVector2f(K % nefes::MapSize + .5f - S["x"].num(64), K / nefes::MapSize + .5f - S["y"].num(64)).Size() / S["r"].num(200)));
		if (Of == "blaze") { W.fields.burns.clear(); for (size_t K = 0; K < All; ++K) if (W.fields.blaze[K] > .05f) W.fields.burns.push_back(int(K)); else W.fields.blaze[K] = 0; }
		else if (Of == "sow")
		{
			if (W.sown.size() != All) W.sown.assign(All, {});
			for (int32 C = 0; C < int32(W.crops.size()); ++C) if (W.crops[C].id == S["crop"].str()) for (int32 Y = S["y"].whole(); Y <= S["y2"].whole(); ++Y) for (int32 X = S["x"].whole(); X <= S["x2"].whole(); ++X) { nefes::Sown& Q = W.sown[nefes::Land::at(X, Y)]; Q.crop = int8_t(C); Q.tilled = true; Q.grown = S["grown"].num(1); Q.fair = S["fair"].num(Q.grown); Q.tended = S["tended"].num(1); }
		}
		else if (const size_t Q = size_t(S["nth"].whole()); Of == "body" && Q < W.people.size())
		{
			nefes::Body& B = W.people[Q].body;
			B.fed = S["fed"].num(B.fed); B.warm = S["warm"].num(B.warm); B.watered = S["watered"].num(B.watered); B.strength = S["strength"].num(B.strength);
			float& Lung = B.ill[size_t(nefes::Ill::Lung)]; Lung = S["ill"].num(Lung);
		}
		else if (I >= 0 && I < N && Of == "wear") W.buildings[size_t(I)].wear = S["v"].num();
		else if (I >= 0 && I < N && Of == "fire")
		{
			nefes::FireAt* A = nefes::fireOf(W, W.buildings[size_t(I)].id); if (!A) { W.fires.push_back({}); A = &W.fires.back(); A->id = W.nextFire++; A->building = W.buildings[size_t(I)].id; }
			A->state = nefes::FireAt::State(FMath::Clamp(int32(S["v"].whole()), 0, 4)); A->green = S["green"].num(); A->coal = S["coal"].num(); A->fuel = 3;
		}
		else if (!F) No = "no such sign or building";
	}
	else if (What == "gc") GEngine->ForceGarbageCollection(true);
	else if (What == "path") { for (int X = S["x"].whole(); X <= S["x2"].whole(S["x"].whole()); ++X) for (int Y = S["y"].whole(); Y <= S["y2"].whole(S["y"].whole()); ++Y) T->Town.layPath(X, Y, S["kind"].whole(2)); }
	else if (What == "hour") T->Town.day = FMath::FloorToDouble(T->Town.day) + S["hour"].num() / 24;
	else if (What == "day") T->Town.day = S["day"].num();
	else if (What == "speed") T->Speed = S["speed"].num();
	else if (What == "run") { for (int I = 0; I < int(S["days"].num() * 24 * 60) && T->Town.ending.day < 0; ++I) T->Town.tick(1.0 / 24 / 60); }      // game time goes by at once
	else if (What == "page") T->Page.Broadcast(UNefesTown::Say(S["page"].str()));
	else if (What == "photo") T->bPhoto = S["on"].yes(true);
	else if (What == "breath") T->bBreathView = S["on"].yes(true);
	else if (What == "hand") { T->Hand = ENefesHand(S["hand"].whole()); if (S.has("def")) T->HandDef = Def("def"); if (S.has("call")) for (size_t I = 0; I < T->Defs.callings.size(); ++I) if (T->Defs.callings[I].id == S["call"].str()) { T->HandCalling = int32(I); if (S["knows"].yes()) T->Town.callings[I] = { true, 0 }; } T->HandTurn = S["turn"].whole(); T->PathKind = S["kind"].whole(2); if (S.has("nth")) T->HandId = T->Town.buildings[S["nth"].whole()].id; }
	else if (What == "pick") { if (S.has("yard")) T->PickedBuilding = S["yard"].whole() < int(T->Town.yards.size()) ? T->Town.yards[S["yard"].whole()].id : -1; if (S.has("person")) T->PickedPerson = S["person"].whole(); if (S.has("nth")) T->PickedBuilding = S["nth"].whole() < int(T->Town.buildings.size()) ? T->Town.buildings[S["nth"].whole()].id : -1; }
	else if (What == "camera") { if (ANefesCamera* C = Cast<ANefesCamera>(GetWorld()->GetFirstPlayerController()->GetPawn())) C->Look(S["x"].num(64), S["y"].num(64), S["far"].num(60), S["yaw"].num(0), S["pitch"].num(40)); }
	else if (What == "console") GetWorld()->GetFirstPlayerController()->ConsoleCommand(UNefesTown::Say(S["line"].str()));
	else if (What == "save") T->Save(UNefesTown::Say(S["name"].str()));
	else if (What == "spoil") for (const TCHAR* Which : { TEXT(""), TEXT(".before") }) { if (const FString F = T->SavePath(UNefesTown::Say(S["name"].str())) + Which; IFileManager::Get().FileExists(*F) && (*Which == 0 || S["both"].yes())) FFileHelper::SaveStringToFile(TEXT("{"), *F); }
	else if (What == "load") { if (!T->Load(UNefesTown::Say(S["name"].str()))) No = "no save"; }
	else if (What == "shot") { FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::GetPath(File)) / UNefesTown::Say(S["name"].str()) + TEXT(".png"), true, false); Wait = FMath::Max(Wait, .4f); }
	else if (What == "measure") { Tell(); Name = UNefesTown::Say(S["name"].str()); Measure = S["seconds"].num(5); Wait = S["wait"].num(Measure); }
	else if (What == "mouse" || What == "key")
	{
		// The same way as from a hand: the controller sees a mouse and keys.
		ANefesController* C = Cast<ANefesController>(GetWorld()->GetFirstPlayerController());
		if (What == "mouse" && S.has("tree"))
		{
			// The tree that stands nearest to tx ty, at so much of its height.
			const nefes::Plant* Of = nullptr; float Near = 1e9;
			for (const nefes::Plant& P : T->Town.land.plants) if (const float D = FVector2f::Distance(FVector2f(P.x, P.y), FVector2f(S["tx"].num(), S["ty"].num())); !P.gone && nefes::tree(P) && D < Near) Near = D, Of = &P;
			if (Of) C->Played = Seen(C, Of->x, Of->y, T->Defs.file("nokta")[Of->mesh]["high"].num(6) * Of->size * S["tree"].num());
		}
		else if (What == "mouse") { C->Played = S.has("tx") ? Seen(C, S["tx"].num(), S["ty"].num(), S["high"].num()) : FVector2D(S["x"].num(.5f), S["y"].num(.5f)); }
		else for (int32 Down = 1; Down >= 0; --Down)
			if (!S.has("down") || S["down"].yes() == bool(Down)) C->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), FKey(*UNefesTown::Say(S["key"].str())), Down ? IE_Pressed : IE_Released, FPlatformTime::Cycles64()));
	}
	else if (What == "touch")
	{
		// The mouse on the interface, in parts of the screen; "down" presses or lets go, "wheel" turns the wheel, up is more than 0.
		FSlateApplication& A = FSlateApplication::Get();
		const FGeometry& G = GetWorld()->GetGameViewport()->GetGameViewportWidget()->GetTickSpaceGeometry();
		const FVector2f P = G.LocalToAbsolute(G.GetLocalSize() * FVector2f(S["x"].num(.5f), S["y"].num(.5f)));
		const bool bPress = S.has("down"), bDown = S["down"].yes();
		// The number of the mouse, not of a finger: whoever asks who holds the mouse gets the same answer as with a player.
		const uint32 Mouse = FSlateApplication::CursorPointerIndex;
		A.SetCursorPos(FVector2D(P));
		A.ProcessMouseMoveEvent(FPointerEvent(Mouse, P, P, A.GetPressedMouseButtons(), FKey(), 0, FModifierKeysState()));
		const FPointerEvent E(Mouse, P, P, bDown ? TSet<FKey>{ EKeys::LeftMouseButton } : TSet<FKey>(), EKeys::LeftMouseButton, 0, FModifierKeysState());
		if (bPress && bDown) A.ProcessMouseButtonDownEvent(nullptr, E); else if (bPress) A.ProcessMouseButtonUpEvent(E);
		if (S.has("wheel")) A.ProcessMouseWheelOrGestureEvent(FPointerEvent(Mouse, P, P, TSet<FKey>(), EKeys::MouseWheelAxis, float(S["wheel"].num()), FModifierKeysState()), nullptr);
	}
	else if (What == "write")
	{
		// Typed on the keyboard, as Slate hears it: each letter as a key and as a sign.
		FSlateApplication& A = FSlateApplication::Get();
		for (const TCHAR L : UNefesTown::Say(S["text"].str()))
		{
			const FKey K(*FString::Chr(FChar::ToUpper(L)));
			A.ProcessKeyDownEvent(FKeyEvent(K, FModifierKeysState(), 0, false, L, L)); A.ProcessKeyCharEvent(FCharacterEvent(L, FModifierKeysState(), 0, false)); A.ProcessKeyUpEvent(FKeyEvent(K, FModifierKeysState(), 0, false, L, L));
		}
	}
	else if (What == "people")
	{
		// Only to look at them: they come from nowhere and live nowhere.
		nefes::Dice Dice(11);
		for (int I = 0; I < S["n"].whole(20); ++I)
		{
			nefes::Person P; P.id = T->Town.nextId++; P.folk = nefes::Folk(S["folk"].whole(I % 4)); P.look = S["look"].whole((I / 4) % 4);
			P.x = S["x"].num(64) + (S.has("row") ? I * S["row"].num() : Dice.between(-1, 1) * S["wide"].num(10)); P.y = S["y"].num(64) + (S.has("row") ? 0 : Dice.between(-1, 1) * S["wide"].num(10));
			P.dir = S["dir"].num(90); P.doing = nefes::Doing(S["doing"].whole(int(nefes::Doing::Geziyor)) + (S.has("row") ? I * S["each"].whole() : 0)); P.speed = S["speed"].num(0); P.carries = S["carries"].whole(-1);
			P.task.what = nefes::Do(S["task"].whole()); P.task.there = S["there"].yes(); P.sledge = S["sledge"].yes();
			const std::vector<nefes::Json>& Names = T->Defs.file("names")["names"][nefes::FolkIds[int(P.folk)]].list;
			P.name = Names.empty() ? "Guest" : Names[size_t(I / 4) % Names.size()].str();
			for (float& F : P.needs) F = Dice.between(.15f, 1);
			P.joy = Dice.between(20, 100);
			T->Town.people.push_back(P);
		}
	}
	else if (What == "call" && S["works"].yes())
	{
		// The Keeper calls it here and now: known, rested and paid.
		std::vector<nefes::Spot> Way; for (const nefes::Json& P : S["way"].list) Way.push_back({ float(P[0].num()), float(P[1].num()) });
		No = "no such calling";
		for (size_t I = 0; I < T->Defs.callings.size(); ++I) if (T->Defs.callings[I].id == S["id"].str()) { T->Town.callings[I] = { true, 0 }; for (const nefes::Amount& C : T->Defs.callings[I].cost) T->Town.store[C.good] += C.n; No = T->Town.call(int(I), Way); }
	}
	else if (What == "call")
	{
		// A calling out of nothing, to look at it: "id" of data/callings.json or an everyday one of a "folk", along "way" [[x, y], ...]; seconds "shown" and "until" at 1x; "nth" building, "person" (index), "unity" the number of the union.
		nefes::Called C; C.id = T->Town.nextId++; for (size_t I = 0; I < T->Defs.callings.size(); ++I) if (T->Defs.callings[I].id == S["id"].str()) C.calling = int(I), C.folk = T->Defs.callings[I].folk;
		if (S.has("folk")) C.folk = nefes::Folk(S["folk"].whole()); if (S.has("nth")) C.building = T->Town.buildings[S["nth"].whole()].id; if (S.has("person")) C.person = T->Town.people[S["person"].whole()].id, T->Town.people[S["person"].whole()].doing = nefes::Doing::Cagiriyor;
		for (const nefes::Json& P : S["way"].list) C.way.push_back({ float(P[0].num()), float(P[1].num()) });
		C.from = T->Town.day; C.shown = C.from + S["shown"].num(6) / 360; C.until = C.from + S["until"].num(S["shown"].num(6)) / 360; C.unity = nefes::Union(S["unity"].whole());
		T->Town.called.push_back(C);
	}
	else if (What == "goods" && T->Town.winter) { if (const int G = T->Defs.good(S["good"].str()); G >= 0) nefes::put(T->Town, G, S["n"].num(6), { S["x"].num(64), S["y"].num(64) }, S.has("nth") && T->Town.buildings.size() ? T->Town.buildings[(S["nth"].whole() + T->Town.buildings.size()) % T->Town.buildings.size()].id : -1); else No = "no such good"; }      // in the new game all goods lie somewhere
	else if (What == "goods") { const int G = S.has("good") ? T->Defs.good(S["good"].str()) : -1; for (size_t I = 0; I < T->Town.store.size(); ++I) if (G < 0 || int(I) == G) T->Town.store[I] = S["n"].num(40), T->Town.seenGoods[I] = 1; }
	else if (What == "bond") for (float& B : T->Town.bond) B = S["n"].num(40);
	else if (What == "season") T->Town.day = S["season"].whole() * 5 + S["day"].num(2) + FMath::Frac(T->Town.day);
	else if (What == "story") { T->Town.chapter = S["chapter"].whole(T->Town.chapter); if (S.has("source")) T->Town.source[S["source"].whole()] = true; }
	else if (What == "festival") T->Town.festival = S["id"].str();
	else if (What == "item")
	{
		// Something made by hand, out of nothing, shown in the building placed as nth.
		nefes::Item I; I.id = T->Town.nextId++; I.name = "Deneme"; for (const nefes::Blueprint& B : T->Craft.blueprints) if (B.id == S["blueprint"].str()) I.blueprint = int(&B - T->Craft.blueprints.data());
		if (I.blueprint < 0) { Wrong(File, TEXT("no blueprint ") + UNefesTown::Say(S["blueprint"].str())); return; }
		I.color = FParse::HexNumber(*UNefesTown::Say(S["color"].str())); I.light = S["light"].num(); I.sound = S["sound"].num(); I.scent = S["scent"].num(); I.quality = S["quality"].num(70);
		if (nefes::Building& B = T->Town.buildings[S["nth"].whole()]; true) I.building = B.id, B.show = I.id;
		T->Town.items.push_back(I);
	}
	else if (What == "visitor") { nefes::Visitor& V = T->Town.visitor; V.key = S["key"].str(); V.name = "Guest"; V.here = S["here"].yes(true); V.leaves = T->Town.day + 1; }
	else if (What == "notice") { nefes::Notice N; N.kind = nefes::Notice::Kind(S["kind"].whole()); N.title = S["title"].str(); N.text = S["text"].str(); N.x = S["x"].num(-1); N.y = S["y"].num(-1); T->Noticed.Broadcast(N); }
	else if (What == "expect")
	{
		const bool bLeast = S["least"].yes();
		auto Is = [&](const char* Key, int Have) { if (S.has(Key) && (bLeast ? Have < S[Key].whole() : Have != S[Key].whole())) No += std::string(Key) + " is " + std::to_string(Have) + ", expected " + (bLeast ? "at least " : "") + std::to_string(S[Key].whole()) + "; "; };
		int Paths = 0; for (uint8 P : T->Town.path) Paths += P > 0;
		Is("buildings", int(T->Town.buildings.size())); Is("paths", Paths); Is("called", int(T->Town.called.size())); Is("hand", int(T->Hand)); Is("building", T->PickedBuilding >= 0); Is("person", T->PickedPerson >= 0); Is("plant", T->PickedSpot.Plant >= 0); Is("heap", T->PickedSpot.Pile >= 0); Is("ground", T->PickedSpot.Tile >= 0 && T->PickedSpot.Plant < 0 && T->PickedSpot.Pile < 0);
		int Fires = 0, Done = 0; for (const nefes::FireAt& F : T->Town.fires) Fires += F.building >= 0 && F.state != nefes::FireAt::Out; for (const nefes::Building& B : T->Town.buildings) Done += B.done;
		Is("people", int(T->Town.people.size())); Is("winter", T->Town.winter); Is("fires", Fires); Is("done", Done);
		int Fields = 0, Woods = 0; for (const nefes::Yard& Y : T->Town.yards) Fields += Y.kind == nefes::YardKind::Field && !Y.tiles.empty(), Woods += Y.kind == nefes::YardKind::Wood && !Y.tiles.empty();
		Is("fields", Fields); Is("woods", Woods);
		if (const nefes::Yard* Y = T->Town.yard(T->PickedBuilding)) Is("crop", Y->crop), Is("hands", Y->hands); else Is("crop", -1), Is("hands", -1);      // of the yard whose card is open
		Is("requests", int(T->Town.requests.size())); Is("ringing", T->Town.ringing.what != nefes::Do::None);
		if (S.has("nth")) { const nefes::FireAt* F = nefes::fireOf(T->Town, T->Town.buildings[S["nth"].whole()].id); Is("asked", F && F->asked); Is("burns", F && F->state != nefes::FireAt::Out); }
		if (S.has("x")) Is("x", T->Town.buildings.back().x); if (S.has("y")) Is("y", T->Town.buildings.back().y);
	}
	else if (What == "quit") UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
	else if (What != "wait") Wrong(File, TEXT("what is ") + UNefesTown::Say(What) + TEXT("?"));
	if (!No.empty()) Wrong(File, FString::Printf(TEXT("step %d: %s"), At, *UNefesTown::Say(No)));
}
/** Where a place of the land lies on the screen, in parts of it. */
FVector2D ANefesTape::Seen(APlayerController* C, float X, float Y, float High) const
{
	FVector2D Spot(0, 0); int32 W = 1, H = 1;
	C->ProjectWorldLocationToScreen(UNefesTown::Get(this)->OnGround(X, Y) + FVector(0, 0, High * 100), Spot);
	C->GetViewportSize(W, H);
	return Spot / FVector2D(W, H);
}
/** What the picture holds, counted the way the card chooses it: every copy in view, as fine as its size on the screen asks for. The engine cannot say it: the card picks for itself, and a finished game keeps no count.
 *  shortcut: without the sun's shadows and without what is no mesh (water, sky, interface), take a frame apart with RenderDoc when that has to be known. */
static FString Holds(const UWorld* World)
{
	const APlayerController* C = World->GetFirstPlayerController(); ULocalPlayer* L = C ? C->GetLocalPlayer() : nullptr; FSceneViewProjectionData V;
	if (!L || !L->ViewportClient || !L->GetProjectionData(L->ViewportClient->Viewport, V)) return FString();
	FConvexVolume View; GetViewFrustumBounds(View, V.ComputeViewProjectionMatrix(), false);
	const double Size = 2 * FMath::Max(.5 * V.ProjectionMatrix.M[0][0], .5 * V.ProjectionMatrix.M[1][1]);      // ComputeBoundsScreenSize
	TMap<FString, int64> Of; int64 All = 0; int32 Draws = 0;
	for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
	{
		const UStaticMesh* M = It->GetStaticMesh(); if (It->GetWorld() != World || !It->IsVisible() || !M || !M->GetRenderData()) continue;
		const UInstancedStaticMeshComponent* Many = Cast<UInstancedStaticMeshComponent>(*It); const FBoxSphereBounds Own = M->GetBounds(); uint32 Seen = 0; int64 Sum = 0;
		for (int32 I = 0, N = Many ? Many->GetInstanceCount() : 1; I < N; ++I)
		{
			FTransform At = It->GetComponentTransform(); if (Many) Many->GetInstanceTransform(I, At, true);
			const FBoxSphereBounds B = Own.TransformBy(At); const double Far = FMath::Max(1., FVector::Dist(B.Origin, V.ViewOrigin));
			if (At.GetScale3D().IsNearlyZero() || (Many && Many->InstanceEndCullDistance > 0 && Far > Many->InstanceEndCullDistance) || !View.IntersectSphere(B.Origin, B.SphereRadius)) continue;
			int32 K = M->GetNumLODs() - 1; while (K > 0 && Size * B.SphereRadius / Far >= M->GetRenderData()->ScreenSize[K].GetValue()) --K;
			Sum += M->GetNumTriangles(K); Seen |= 1u << K;
		}
		if (!Seen) continue;
		for (int32 K = 0; K < M->GetNumLODs(); ++K) if (Seen >> K & 1) Draws += M->GetNumSections(K);
		All += Sum; Of.FindOrAdd(M->GetName()) += Sum;
	}
	Of.ValueSort([](int64 A, int64 B) { return A > B; });
	FString Most; int32 N = 0; for (const TPair<FString, int64>& K : Of) if (N++ < 8) Most += FString::Printf(TEXT(" %s %lld"), *K.Key, K.Value / 1000);
	return FString::Printf(TEXT("; in view %lld thousand triangles in %d draws without shadows, most of them (thousand):%s"), All / 1000, Draws, *Most);
}
/** What was measured goes to times.txt. */
void ANefesTape::Tell()
{
	Measure = 0;
	if (Took.Num() < 2) return;
	// Without a screen nothing paces the frames, one begins too early and the next too late: what one would feel is the mean of two neighbours.
	TArray<float> Two; for (int32 I = 1; I < Took.Num(); ++I) Two.Add((Took[I - 1] + Took[I]) / 2);
	Two.Sort(); Took.Sort(); Drew.Sort(); Slate.Sort(); Thought.Sort();
	const FPlatformMemoryStats M = FPlatformMemory::GetStats();
	float Sum = 0; for (float F : Took) Sum += F;
	const FString Line = FString::Printf(TEXT("%s: %d frames, mean %.1f ms (%.0f fps), median %.1f, 99%% %.1f, worst %.1f; gpu %.1f ms, 99%% %.1f; game %.1f ms, 99%% %.1f; interface %.2f ms, 99%% %.2f; memory %.0f MB%s%s\n"), *Name, Took.Num(), Sum / Took.Num(), 1000 * Took.Num() / Sum, Took[Took.Num() / 2], Two[Two.Num() * 99 / 100], Two.Last(),
		Drew[Drew.Num() / 2], Drew[Drew.Num() * 99 / 100], Thought[Thought.Num() / 2], Thought[Thought.Num() * 99 / 100], Slate.Num() ? Slate[Slate.Num() / 2] : 0.f, Slate.Num() ? Slate[Slate.Num() * 99 / 100] : 0.f, M.UsedPhysical / 1048576.0, *Holds(GetWorld()), Long.IsEmpty() ? TEXT("") : *(TEXT("; long frames (ms):") + Long));
	UE_LOG(LogNefes, Display, TEXT("%s"), *Line);
	FFileHelper::SaveStringToFile(Line, *(FPaths::GetPath(File) / TEXT("times.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
	Took.Reset(); Drew.Reset(); Thought.Reset(); Slate.Reset(); Long.Empty();
}
void ANefesTape::Tick(float Dt)
{
	Super::Tick(Dt);
	if (At < 0)
	{
		if (++Warm < 5) return;
		FString Text; std::string Error;
		FFileHelper::LoadFileToString(Text, *File);
		Steps = nefes::Json::parse(TCHAR_TO_UTF8(*Text), Error);
		if (!Error.empty()) { Wrong(File, UNefesTown::Say(Error)); Steps = nefes::Json::array(); }
		Steps.push(nefes::Json::object().set("do", "quit"));
		GEngine->SetMaxFPS(0);
		FSlateApplication::Get().OnPreTick().AddWeakLambda(this, [this](float) { SlateFrom = FPlatformTime::Seconds(); });
		FSlateApplication::Get().OnPostTick().AddWeakLambda(this, [this](float) { if (Measure > 0) Slate.Add((FPlatformTime::Seconds() - SlateFrom) * 1000); });
		At = 0;
	}
	if (Measure > 0)
	{
		Took.Add(FApp::GetDeltaTime() * 1000); Drew.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles())); Thought.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
		if (Took.Last() > 60) Long += FString::Printf(TEXT(" %.0f before step %d"), Took.Last(), At);
		if ((Measure -= FApp::GetDeltaTime()) <= 0) Tell();
	}
	// Steps without a wait go together; a mouse or a key needs its own frame, or nobody would see it.
	if ((Wait -= Dt) > 0) return;
	for (bool bOn = true; bOn && Wait <= 0 && At < int32(Steps.size()); ++At) { const std::string& What = Steps[size_t(At)]["do"].str(); bOn = What != "mouse" && What != "key"; Do(Steps[size_t(At)]); }
}
