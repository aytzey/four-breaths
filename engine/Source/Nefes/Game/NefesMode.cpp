#include "Game/NefesMode.h"
#include "Audio/NefesSound.h"
#include "Core/Here.h"
#include "Core/Yards.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/NefesTape.h"
#include "Game/NefesSow.h"
#include "Game/NefesTown.h"
#include "GameFramework/GameUserSettings.h"
#include "Life/NefesLife.h"
#include "Life/NefesMesh.h"
#include "Life/NefesPiles.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Slate/SceneViewport.h"
#include "UI/NefesHud.h"
#include "Widgets/SViewport.h"
#include "World/NefesCamera.h"
#include "World/NefesLand.h"

#if IS_MONOLITHIC
extern "C" struct SDL_Window* SDL_GetKeyboardFocus();
#endif

ANefesMode::ANefesMode()
{
	DefaultPawnClass = ANefesCamera::StaticClass();
	PlayerControllerClass = ANefesController::StaticClass();
	HUDClass = ANefesHud::StaticClass();
}
void ANefesMode::StartPlay()
{
	Super::StartPlay();
#if IS_MONOLITHIC
	// Unreal on Linux believes to be in the background until somebody clicks into its window: after Alt-Tab it stayed mute. SDL knows better.
	FApp::SetHasFocusFunction([] { return SDL_GetKeyboardFocus() != nullptr; });
#endif
	UWorld* W = GetWorld();
	W->SpawnActor<ANefesLand>();
	W->SpawnActor<ANefesLife>();
	W->SpawnActor<ANefesSound>();
	if (FString Tape; FParse::Value(FCommandLine::Get(), TEXT("NefesTape="), Tape)) W->SpawnActor<ANefesTape>()->File = Tape;
}

ANefesController::ANefesController() { bShowMouseCursor = true; }
void ANefesController::BeginPlay()
{
	Super::BeginPlay();
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
	UNefesTown::Get(this)->Renewed.AddWeakLambda(this, [this] { Done.Empty(); });
}
/** Whether a panel or a button lies between the mouse and the world. */
bool ANefesController::OnInterface() const
{
	const UGameViewportClient* View = GetWorld()->GetGameViewport();
	if (Played.X >= 0 || !View || !FSlateApplication::IsInitialized()) return false;
	FSlateApplication& S = FSlateApplication::Get();
	const FWidgetPath Path = S.LocateWindowUnderMouse(S.GetCursorPos(), S.GetInteractiveTopLevelWindows(), true);
	return Path.IsValid() && Path.Widgets.Last().Widget != StaticCastSharedPtr<SWidget>(View->GetGameViewportWidget());
}
/** How far along the ray a building is met; -1: not at all. Its shape comes from data/nokta.json, "wide": eight slices from the ground up. */
static double Meets(const FVector& From, const FVector& Way, const FVector& Foot, const FVector& Half, double High, bool bTurned, const nefes::Json& Book, const std::string& Mesh)
{
	const FBox Room(Foot - FVector(Half.X, Half.Y, 60), Foot + FVector(Half.X, Half.Y, High));
	double In = 0, Out = 1e9;
	for (int32 I = 0; I < 3; ++I)
	{
		if (FMath::Abs(Way[I]) < 1e-9) { if (From[I] < Room.Min[I] || From[I] > Room.Max[I]) return -1; continue; }
		const double A = (Room.Min[I] - From[I]) / Way[I], B = (Room.Max[I] - From[I]) / Way[I];
		In = FMath::Max(In, FMath::Min(A, B)); Out = FMath::Min(Out, FMath::Max(A, B));
	}
	if (In > Out) return -1;
	const nefes::Json& Shape = Book[Mesh]["wide"];
	for (int32 I = 0; I <= 32; ++I)
	{
		const double D = FMath::Lerp(In, Out, I / 32.0);
		const FVector P = From + Way * D - Foot;
		// Without a model it is a block; a thin mast or post still gives the hand something to hold.
		auto Wide = [&](size_t Side) { return FMath::Max(.25, double(Shape[Side][size_t(FMath::Clamp(P.Z / High * 8, 0., 7.))].num(1))); };
		if (FMath::Abs(P.X) <= Half.X * Wide(bTurned) + 1 && FMath::Abs(P.Y) <= Half.Y * Wide(!bTurned) + 1) return D;
	}
	return -1;
}
void ANefesController::Point()
{
	UNefesTown* T = UNefesTown::Get(this);
	T->Under = FIntPoint(-1, -1); T->OverBuilding = T->OverPerson = -1;
	int32 W = 0, H = 0; GetViewportSize(W, H);
	FVector2D Mouse = Played * FVector2D(W, H);
	if (OnInterface() || (Played.X < 0 && !GetMousePosition(Mouse.X, Mouse.Y)) || !DeprojectScreenPositionToWorld(Mouse.X, Mouse.Y, From, Way)) return;
	// The ground is a height field: step along the ray until it is below, then halve.
	double A = 0, B = 0;
	auto Below = [&](double D) { const FVector P = From + Way * D; const FVector2f Q = UNefesTown::Tiles(P); return P.Z < FMath::Max(T->Town.land.heightAt(Q.X, Q.Y), 0.f) * 100; };
	while (B < 100000 && !Below(B)) A = B, B += 150;
	if (B < 100000)
	{
		for (int32 I = 0; I < 12; ++I) { const double M = (A + B) / 2; (Below(M) ? B : A) = M; }
		T->UnderExact = UNefesTown::Tiles(From + Way * B);
		const FIntPoint P(FMath::FloorToInt(T->UnderExact.X), FMath::FloorToInt(T->UnderExact.Y));
		if (nefes::Land::inside(P.X, P.Y)) T->Under = P;
	}
	if (T->Hand != ENefesHand::Look && T->Hand != ENefesHand::Remove && T->Hand != ENefesHand::ShowItem) return;
	double Near = B + 100;
	const nefes::Json& Book = T->Defs.file("nokta");
	for (const nefes::Building& H_ : T->Town.buildings)
	{
		const nefes::BuildingDef& D = T->Town.def(H_);
		const FTransform At = FNefesHouses::Spot(D, H_.x, H_.y, H_.turn, H_.height);
		const double D_ = Meets(From, Way, At.GetLocation(), FVector(nefes::Town::depth(D, H_.turn) * 97, nefes::Town::width(D, H_.turn) * 97, 0), NefesMesh::High(D) * 100, H_.turn & 1, Book, D.mesh);
		if (D_ >= 0 && D_ < Near) Near = D_, T->OverBuilding = H_.id;
	}
	if (T->Hand != ENefesHand::Look) return;
	// A person is small: near the figure on the screen is good enough.
	double Best = 1, Stands = Near;
	for (const nefes::Person& P : T->Town.people)
	{
		if (P.inside) continue;
		const FVector Feet = UNefesTown::Place(P.x, P.y, T->Town.feet(P)); const double High = P.look == 2 ? 120 : 190, Far = (Feet - From) | Way;
		if (Far < 100 || Far > Near + 250) continue;
		FVector2D Low, Top;
		if (!ProjectWorldLocationToScreen(Feet, Low) || !ProjectWorldLocationToScreen(Feet + FVector(0, 0, High), Top)) continue;
		const double Off = FMath::Sqrt(FMath::PointDistToSegmentSquared(FVector(Mouse, 0), FVector(Low, 0), FVector(Top, 0))) / FMath::Max(H * .013, (Low - Top).Size() * .34);
		if (Off < Best) Best = Off, Stands = Far, T->OverPerson = P.id;
	}
	if (T->OverPerson >= 0) T->OverBuilding = -1;
	// A tree hides whoever stands behind it, and the house there.
	if (double Tree; T->Town.winter && (T->OverPerson >= 0 || T->OverBuilding >= 0))
		if (const FNefesSpot S = Touched(&Tree); S.Plant >= 0 && Tree + 100 < Stands && nefes::tree(T->Town.land.plants[size_t(S.Plant)]) && !T->Town.land.plants[size_t(S.Plant)].gone) T->OverPerson = T->OverBuilding = -1;
}
/** Says why not, where the mouse is; true when it was done. */
bool ANefesController::Answer(const std::string& Why, const TCHAR* Sound)
{
	UNefesTown* T = UNefesTown::Get(this);
	if (Why.empty()) { if (Sound) ANefesSound::Play(this, Sound); return true; }
	nefes::Notice N; N.kind = nefes::Notice::Refused; N.text = Why; N.x = T->UnderExact.X; N.y = T->UnderExact.Y;
	T->Noticed.Broadcast(N);
	return false;
}
void ANefesController::Undo()
{
	UNefesTown* T = UNefesTown::Get(this);
	while (!Done.IsEmpty())
	{
		const FDone D = Done.Pop();
		if (D.Building >= 0 && !T->Town.building(D.Building)) continue;       // gone already
		// In winter a house that stands costs days of work and its people's beds: it is only taken down on its card, where it asks first.
		if (T->Town.winter && D.Building >= 0 && D.Was.X < 0 && T->Town.building(D.Building)->built >= 1) { Done.Empty(); ANefesSound::Play(this, TEXT("yok")); return; }
		if (D.Gone)
		{
			if (Answer(valley::giveBack(T->Town, D.Gone->Yard, D.Gone->Stood), TEXT("geri"))) for (FDone& Before : Done) if (Before.Into == D.Gone->Yard.id) Before.Into = T->Town.yards.back().id;
		}
		else if (D.Yard) Answer(D.Yard > 0 ? T->Town.rub(D.Tiles) : T->Town.draw(D.Kind, D.Tiles, D.Into), TEXT("geri"));
		else if (D.Called >= 0) Answer(T->Town.uncall(D.Called), TEXT("geri"));
		else if (D.Was.X >= 0) Answer(T->Town.move(D.Building, D.Was.X, D.Was.Y, D.Was.Z), TEXT("geri"));
		else if (D.Building >= 0) Answer(T->Town.remove(D.Building), TEXT("geri"));
		else { for (const auto& [At, Kind] : D.Paths) T->Town.layPath(At.X, At.Y, Kind); ANefesSound::Play(this, TEXT("geri")); }
		return;
	}
}
std::string ANefesController::Away(int32 Place)
{
	nefes::Town& Town = UNefesTown::Get(this)->Town;
	const nefes::Yard* Y = Town.yard(Place);
	if (!Y) return Town.remove(Place);
	FDone D; D.Tiles = Y->tiles; D.Gone = MakeShared<FGone>(); D.Gone->Yard = *Y;
	for (const int I : Y->tiles)
	{
		if (Town.sown[size_t(I)].name >= 0) return "There are names here. It stays a burial ground.";
		D.Gone->Stood.push_back(Town.sown[size_t(I)]);
	}
	const std::string Why = Town.rub(D.Tiles);
	if (Why.empty()) Done.Add(MoveTemp(D));
	return Why;
}
/** The tree, bush, stone or heap the mouse touches as one sees it, crown and trunk, nearer than the ground behind it; else the tile of the ground. */
FNefesSpot ANefesController::Touched(double* Far) const
{
	const UNefesTown* T = UNefesTown::Get(this);
	const nefes::Land& Land = T->Town.land;
	const nefes::Json& Book = T->Defs.file("nokta");
	FNefesSpot Spot;
	double Near = 1e9;
	if (T->Under.X >= 0) Spot.Tile = int32(nefes::Land::at(T->Under.X, T->Under.Y)), Near = (T->OnGround(T->UnderExact.X, T->UnderExact.Y) - From) | Way;
	auto Take = [&](double D, FVector2f At, int32 Plant, int32 Pile) { if (D >= 0 && D < Near && nefes::Land::inside(At.X, At.Y)) Near = D, Spot = { int32(nefes::Land::at(At.X, At.Y)), Plant, Pile }; };
	// What stands between the eye and what it looks at sinks into the ground, and snow lies on what is lower than the knee: nobody means what he doesn't see (NefesAside and NefesUnder in Shaders/Valley.ush).
	const ANefesCamera* Look = Cast<ANefesCamera>(GetPawn());
	const FVector2D Plan = FVector2D(Way).GetSafeNormal(), Eye(PlayerCameraManager->GetCameraLocation()), Ahead = FVector2D(PlayerCameraManager->GetCameraRotation().Vector()).GetSafeNormal();
	auto Shows = [&](const FVector& Foot)
	{
		const FVector2D D = FVector2D(Foot) - Eye; const double Sees = Look ? Look->Far * 100 : 0;
		return FMath::Max(FMath::SmoothStep(330., 560., FMath::Abs(D ^ Ahead)), FMath::SmoothStep(Sees * .72, Sees * .86, D | Ahead));
	};
	for (size_t I = 0; I < Land.plants.size(); ++I)
	{
		const nefes::Plant& P = Land.plants[I];
		if (P.gone || FMath::Abs((FVector2D(UNefesTown::Place(P.x, P.y, 0)) - FVector2D(From)) ^ Plan) > 800) continue;      // no crown is wider
		const nefes::Json& Shape = Book[P.mesh];
		if (Shape["high"].num() <= 0 || (Shape["high"].num() < .9 && nefes::Land::inside(int32(P.x), int32(P.y)) && T->Town.fields.snow[nefes::Land::at(int32(P.x), int32(P.y))] > .07f)) continue;
		// A plant is turned by any angle: the ray turns the other way instead.
		const FRotator Back(0, -P.turn, 0);
		const FVector Foot = UNefesTown::Place(P.x, P.y, FMath::Max(Land.heightAt(P.x, P.y), P.mesh.starts_with("doga_buz") ? -.35f : -100.f));
		const double Size = 100 * P.size * Shows(Foot);
		if (Size > 25) Take(Meets(Back.RotateVector(From - Foot), Back.RotateVector(Way), FVector::ZeroVector, FVector(Shape["half"][0].num(), Shape["half"][1].num(), 0) * Size, Shape["high"].num() * Size, false, Book, P.mesh), FVector2f(P.x, P.y), int32(I), -1);
	}
	for (const nefes::Felled& F : T->Town.felled)
		if (const nefes::Plant& P = Land.plants[size_t(F.plant)]; nefes::stump(T->Town, F)) Take(Meets(From, Way, UNefesTown::Place(P.x, P.y, Land.heightAt(P.x, P.y)), FVector(50, 50, 0) * F.size, 60 * F.size, false, Book, ""), FVector2f(P.x, P.y), F.plant, -1);
	for (const FNefesPiles::FLies& L : FNefesPiles::Heaps) Take(Meets(From, Way, L.At, FVector(L.Half, 0), 60, false, Book, ""), UNefesTown::Tiles(L.At), -1, L.Pile);
	if (Far) *Far = Near;
	return Spot;
}
void ANefesController::Click()
{
	UNefesTown* T = UNefesTown::Get(this);
	nefes::Town& Town = T->Town;
	const size_t Tile = T->Under.X >= 0 ? nefes::Land::at(T->Under.X, T->Under.Y) : 0;
	switch (T->Hand)
	{
	case ENefesHand::Build:
		if (T->Under.X < 0 || T->HandDef < 0 || !Answer(Town.place(T->HandDef, T->Under.X, T->Under.Y, T->HandTurn), TEXT("temel"))) return;
		Done.Add({ Town.taken[Tile] });
		if (T->Defs.buildings[T->HandDef].once || !(IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift))) T->Hand = ENefesHand::Look;
		return;
	case ENefesHand::Move:
		if (const nefes::Building* B = Town.building(T->HandId); B && T->Under.X >= 0)
			if (const FIntVector Was(B->x, B->y, B->turn); Answer(Town.move(T->HandId, T->Under.X, T->Under.Y, T->HandTurn), TEXT("koy"))) { Done.Add({ T->HandId, {}, Was }); T->Hand = ENefesHand::Look; T->HandId = -1; }
		return;
	case ENefesHand::ShowItem:
		if (T->OverBuilding >= 0 && Answer(Town.showItem(T->HandId, T->OverBuilding), TEXT("koy"))) { T->PickedBuilding = T->OverBuilding; T->Hand = ENefesHand::Look; T->HandId = -1; }
		return;
	case ENefesHand::Remove:
		if (T->OverBuilding >= 0) Answer(Town.remove(T->OverBuilding), nullptr);       // the notice has its own sound
		else if (T->Under.X >= 0 && Town.path[Tile]) { Done.Add({ -1, { { T->Under, Town.path[Tile] } } }); Answer(Town.layPath(T->Under.X, T->Under.Y, 0), TEXT("al")); }
		return;
	case ENefesHand::Look:
		if ((T->OverPerson >= 0 && T->OverPerson != T->PickedPerson) || (T->OverBuilding >= 0 && T->OverBuilding != T->PickedBuilding)) ANefesSound::Play(this, TEXT("sec"));
	{
		const int32 Was = T->PickedBuilding;
		const FNefesSpot Open = T->PickedSpot;
		T->PickedPerson = T->OverPerson; T->PickedBuilding = T->OverBuilding; T->PickedSpot = {};
		if (T->PickedPerson < 0 && T->PickedBuilding < 0 && Town.winter)
		{
			// The tree or the heap one sees, then the yard, then the ground; what is small and grows in a yard is its ground, until the card of the yard is open.
			const FNefesSpot Spot = Touched();
			const int32 Yard = Spot.Tile >= 0 && size_t(Spot.Tile) < Town.yardOf.size() ? Town.yardOf[size_t(Spot.Tile)] : -1;
			const bool bThing = Spot.Pile >= 0 || (Spot.Plant >= 0 && nefes::tree(Town.land.plants[size_t(Spot.Plant)]));
			if (Yard >= 0 && Was != Yard && !bThing) T->PickedBuilding = Yard;
			else if (nefes::hereAt(Town, Spot.Tile, Spot.Plant, Spot.Pile).what != nefes::Here::Nothing) { T->PickedSpot = Spot; if (!(Spot == Open)) ANefesSound::Play(this, TEXT("sec")); }
		}
		if (T->PickedPerson < 0 && T->PickedBuilding < 0) T->TapFrom = From, T->TapWay = Way, ++T->Taps;
		return;
	}
	default: return;
	}
}
void ANefesController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	UNefesTown* T = UNefesTown::Get(this);
	if (!T) return;
	// While another window is in front the valley goes on, but the laptop may rest. (A tape has no window, and no limit.)
	static const bool bTape = FCString::Strstr(FCommandLine::Get(), TEXT("NefesTape=")) != nullptr;
	if (FApp::HasFocus() && !FSlateApplication::Get().IsActive()) FSlateApplication::Get().ProcessApplicationActivationEvent(true);
	if (const float Most = FApp::HasFocus() ? GEngine->GetGameUserSettings()->GetFrameRateLimit() : 12; !bTape && GEngine->GetMaxFPS() != Most) GEngine->SetMaxFPS(Most);
	Point();
	nefes::Town& Town = T->Town;
	const bool bOn = !OnInterface(), bHeld = IsInputKeyDown(EKeys::LeftMouseButton), bControl = IsInputKeyDown(EKeys::LeftControl) || IsInputKeyDown(EKeys::RightControl);
	if (WasInputKeyJustPressed(EKeys::R)) { T->HandTurn = (T->HandTurn + 1) & 3; if (T->Hand == ENefesHand::Build || T->Hand == ENefesHand::Move) ANefesSound::Play(this, TEXT("tik")); }
	if (WasInputKeyJustPressed(EKeys::SpaceBar)) T->Speed = T->Speed > 0 ? 0 : 1;
	if (bControl && WasInputKeyJustPressed(EKeys::Z)) Undo();
	if (WasInputKeyJustPressed(EKeys::F)) T->bPhoto = !T->bPhoto;
	auto LetGo = [&] { T->Hand = ENefesHand::Look; T->HandId = -1; Start = FIntPoint(-1, -1); T->Drawn.clear(); };
	if (WasInputKeyJustPressed(EKeys::Escape)) { if (T->bPhoto) T->bPhoto = false; else if (T->Hand != ENefesHand::Look) LetGo(); else T->Page.Broadcast(TEXT("kapat")); }
	const ANefesCamera* Camera = Cast<ANefesCamera>(GetPawn());
	if (WasInputKeyJustReleased(EKeys::RightMouseButton) && bOn && !T->Drawing && !(Camera && Camera->bDragged)) { if (T->Hand != ENefesHand::Look) LetGo(); else T->PickedBuilding = T->PickedPerson = -1, T->PickedSpot = {}; }

	PullYard(bOn);
	if (T->Hand != ENefesHand::Look || T->PickedBuilding >= 0 || T->PickedPerson >= 0) T->PickedSpot = {};
	T->HandWhy.clear();
	if (T->Hand == ENefesHand::Move && T->HandDef < 0) if (const nefes::Building* B = Town.building(T->HandId)) { T->HandDef = B->def; T->HandTurn = B->turn; }
	if ((T->Hand == ENefesHand::Build || T->Hand == ENefesHand::Move) && T->Under.X >= 0 && T->HandDef >= 0)
	{
		// The cursor holds the middle of the building.
		const nefes::BuildingDef& D = T->Defs.buildings[T->HandDef];
		const int32 W = nefes::Town::width(D, T->HandTurn), E = nefes::Town::depth(D, T->HandTurn);
		T->Under = FIntPoint(FMath::Clamp(FMath::RoundToInt(T->UnderExact.X - W / 2.f), 0, nefes::MapSize - W), FMath::Clamp(FMath::RoundToInt(T->UnderExact.Y - E / 2.f), 0, nefes::MapSize - E));
		T->HandWhy = T->Hand == ENefesHand::Build ? Town.mayPlace(T->HandDef, T->Under.X, T->Under.Y, T->HandTurn) : Town.mayMove(T->HandId, T->Under.X, T->Under.Y, T->HandTurn);
	}
	if (T->Hand == ENefesHand::Path)
	{
		if (WasInputKeyJustPressed(EKeys::LeftMouseButton) && bOn && T->Under.X >= 0) Start = T->Under;
		if (Start.X >= 0 && T->Under.X >= 0)
		{
			// First along the longer way, then along the other; a hand that shakes by one tile still draws straight.
			T->Stroke.Reset();
			FIntPoint To = T->Under; const FIntPoint Off = To - Start, Far(FMath::Abs(Off.X), FMath::Abs(Off.Y));
			const bool bX = Far.X >= Far.Y; const int32 Long = FMath::Max(Far.X, Far.Y), Short = FMath::Min(Far.X, Far.Y);
			if (Short <= FMath::Max(1, Long / 6) && Long > 1) (bX ? To.Y : To.X) = bX ? Start.Y : Start.X;
			FIntPoint P = Start; T->Stroke.Add(P);
			auto Go = [&](int32& A, int32 B) { while (A != B) { A += FMath::Sign(B - A); T->Stroke.Add(P); } };
			if (bX) { Go(P.X, To.X); Go(P.Y, To.Y); } else { Go(P.Y, To.Y); Go(P.X, To.X); }
		}
		if (!bHeld && Start.X >= 0)
		{
			FDone D; std::string Why; int32 Laid = 0;
			for (const FIntPoint& P : T->Stroke)
			{
				const uint8 Was = Town.path[nefes::Land::at(P.X, P.Y)]; const int32 Kind = bControl ? 0 : T->PathKind;
				if (Was == Kind) continue;
				if (std::string No = Town.layPath(P.X, P.Y, Kind); No.empty()) { D.Paths.Add({ P, Was }); ++Laid; } else Why = No;
			}
			if (Laid) { Done.Add(D); Answer("", TEXT("yol")); } else if (!Why.empty()) Answer(Why, nullptr);
			Start = FIntPoint(-1, -1);
		}
	}
	if (Start.X < 0) T->Stroke.Reset();
	if (T->Hand != ENefesHand::Call || T->HandCalling < 0) T->Drawn.clear();
	else if (const nefes::Spot At{ float(T->UnderExact.X), float(T->UnderExact.Y) }; T->Under.X >= 0 || !T->Drawn.empty())
	{
		if (WasInputKeyJustPressed(EKeys::LeftMouseButton) && bOn && T->Under.X >= 0) { if (Town.mayCall(T->HandCalling, { At }).empty()) T->Drawn = { At }; else ANefesSound::Play(this, TEXT("yok")); }      // why not stands at the cursor (UI/NefesCall.cpp)
		else if (bHeld && T->Under.X >= 0 && !T->Drawn.empty() && FMath::Square(At.x - T->Drawn.back().x) + FMath::Square(At.y - T->Drawn.back().y) > .25f)
		{
			float Long = 0; for (size_t I = 1; I < T->Drawn.size(); ++I) Long += FMath::Sqrt(FMath::Square(T->Drawn[I].x - T->Drawn[I - 1].x) + FMath::Square(T->Drawn[I].y - T->Drawn[I - 1].y));
			if (Long < T->Defs.callings[T->HandCalling].length) T->Drawn.push_back(At);
		}
		T->HandWhy = Town.mayCall(T->HandCalling, T->Drawn.empty() ? std::vector<nefes::Spot>{ At } : T->Drawn);
		if (!bHeld && !T->Drawn.empty())
		{
			if (Answer(Town.call(T->HandCalling, T->Drawn), nullptr))
			{
				if (!Town.changed.empty() && Town.changed.back().id == Town.called.back().id) { FDone D; D.Called = Town.changed.back().id; Done.Add(D); }
				T->Hand = ENefesHand::Look;                                // it rests now
			}
			T->Drawn.clear();
		}
	}
	if (WasInputKeyJustPressed(EKeys::LeftMouseButton) && bOn) Click();
	if (Done.Num() > 100) Done.RemoveAt(0);
}
