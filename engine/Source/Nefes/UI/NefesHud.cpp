#include "UI/NefesHud.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/NefesTown.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "UI/NefesPages.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SInvalidationPanel.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "World/NefesCamera.h"

FString pages::Open;

static bool bTape = false;
void ANefesHud::BeginPlay()
{
	bTape = FString(FCommandLine::Get()).Contains(TEXT("NefesTape="));
	Super::BeginPlay();
	UNefesTown* T = UNefesTown::Get(this);
	look::Open(T, &Kept);
	pages::ApplySettings();
	Lay();
	T->Page.AddUObject(this, &ANefesHud::Go);
	T->Noticed.AddUObject(this, &ANefesHud::Heard);
	T->Renewed.AddWeakLambda(this, [this] { LastDay = -1; EndIn = 0; pages::ForgetBench(); pages::ForgetSlips(); });
	// A tape starts in the open valley; a player at the title, over the valley that was left last.
	if (!bTape) { if (pages::AnySave()) T->Load(pages::Slot()); Go(TEXT("baslik")); }
	// Whoever closes the window is out at once, without EndPlay. When the valley cannot be saved the window stays, the first time.
	GetWorld()->GetGameViewport()->OnWindowCloseRequested().BindWeakLambda(this, [this, bTold = false]() mutable { const bool bGo = Is(TEXT("baslik")) || pages::Save() || bTold; bTold = true; return bGo; });
}
void ANefesHud::Lay()
{
	UNefesTown* T = UNefesTown::Get(this);
	if (Root) GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Root.ToSharedRef());
	Sheet.Reset(); Leaving.Reset();
	const TSharedRef<SOverlay> All = SAssignNew(Layer, SOverlay).Visibility_Lambda([T] { return T->bPhoto ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })
		+ SOverlay::Slot()[pages::Reach()]
		+ SOverlay::Slot()[pages::BrushLine()]
		+ SOverlay::Slot()[pages::PlaceNames()]
		+ SOverlay::Slot()[SAssignNew(Play, SOverlay).Visibility(EVisibility::SelfHitTestInvisible) + SOverlay::Slot()[pages::Bar()] + SOverlay::Slot()[pages::Cards()] + SOverlay::Slot()[pages::HereCard()] + SOverlay::Slot()[pages::Calls()]]
		+ SOverlay::Slot()[SAssignNew(Shade, SImage).Image(FCoreStyle::Get().GetBrush("WhiteBrush")).ColorAndOpacity(look::Rgb(0x1C1009, .46f)).OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })]
		+ SOverlay::Slot().ZOrder(40)[SAssignNew(Veil, SScaleBox).Stretch(EStretch::ScaleToFill).Visibility(EVisibility::Collapsed)[SNew(SImage).Image(look::Picture(TEXT("acilis")))]]
		+ SOverlay::Slot().ZOrder(90)[pages::Whys()]
		+ SOverlay::Slot().ZOrder(80)[pages::Slips()]
		+ SOverlay::Slot().ZOrder(100)[SNew(STips)];
	const TSharedRef<STextBlock> Back = look::Words(TEXT("F or Esc brings you back"), look::Text(20), look::Cream);
	Back->SetShadowOffset(FVector2D(0, 2)); Back->SetShadowColorAndOpacity(look::Rgb(0x1A0E07, .8f));
	Back->SetVisibility(TAttribute<EVisibility>::CreateLambda([T] { return T->bPhoto && !bTape ? EVisibility::HitTestInvisible : EVisibility::Collapsed; }));
	Back->SetRenderOpacity(0);
	PhotoHint = Back;
	Root = SNew(SDPIScaler).DPIScale_Static(&pages::UserScale).Visibility(EVisibility::SelfHitTestInvisible)
	[
		SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot()[All]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 40)[Back]
	];
	Shade->SetVisibility(EVisibility::Collapsed);
	GetWorld()->GetGameViewport()->AddViewportWidgetContent(Root.ToSharedRef(), 10);
}
void ANefesHud::EndPlay(const EEndPlayReason::Type Reason)
{
	if (!Is(TEXT("baslik"))) pages::Save();
	if (Root && GetWorld()->GetGameViewport()) GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Root.ToSharedRef());
	Root.Reset(); Veil.Reset(); PhotoHint.Reset(); Play.Reset(); Shade.Reset(); Layer.Reset(); Sheet.Reset(); Leaving.Reset();
	look::Close();
	Super::EndPlay(Reason);
}

void ANefesHud::Go(const FString& Page)
{
	UNefesTown* T = UNefesTown::Get(this);
	FString Name = Page, With;
	Page.Split(TEXT(":"), &Name, &With);
	if (Name == TEXT("kapat") && Now == TEXT("zanaat") && pages::EndFeast()) return;
	if (Name == TEXT("kapat") && pages::Asking()) { pages::EndWhy(); return; }
	if (Name == TEXT("kapat") && pages::Ringing()) { pages::Ring(false); return; }
	if (Name == TEXT("cagri"))
	{
		// The ring, or one calling straight into the hand.
		if (Is(TEXT("baslik"))) return;
		if (!Now.IsEmpty()) Go(TEXT("kapat"));
		if (With.IsEmpty()) pages::Ring(!pages::Ringing(), PlayerOwner && PlayerOwner->IsInputKeyDown(EKeys::V));
		else for (size_t I = 0; I < T->Defs.callings.size(); ++I) if (T->Defs.callings[I].id == TCHAR_TO_UTF8(*With)) pages::Hold(int32(I));
		return;
	}
	if (Name == TEXT("neden")) { pages::WhyOf(With); return; }
	if (Name == TEXT("dil")) { Tongue = With == TEXT("tr") ? With : FString(); return; }
	if (Name == TEXT("yard"))
	{
		// "yard:12": the card of that yard, or of the building with that number, and the camera goes there.
		const int32 Id = FCString::Atoi(*With);
		const nefes::Yard* Y = T->Town.yard(Id);
		const nefes::Building* B = T->Town.building(Id);
		if ((!B && (!Y || Y->tiles.empty())) || Is(TEXT("baslik"))) return;
		FVector2f At(0, 0);
		if (B) At = FVector2f(B->x + nefes::Town::width(T->Town.def(*B), B->turn) / 2.f, B->y + nefes::Town::depth(T->Town.def(*B), B->turn) / 2.f);
		else for (const int I : Y->tiles) At += FVector2f(I % nefes::MapSize + .5f, I / nefes::MapSize + .5f) / float(Y->tiles.size());
		if (!Now.IsEmpty()) Go(TEXT("kapat"));
		T->Hand = ENefesHand::Look; T->PickedBuilding = Id; T->PickedPerson = -1;
		pages::See(At.X, At.Y);
		return;
	}
	pages::Ring(false); pages::EndWhy();
	// Escape turns the leaves of a new game back.
	if (Name == TEXT("kapat") && Is(TEXT("baslik")) && !Leaf.IsEmpty()) Name = TEXT("baslik"), With = Leaf == TEXT("yer") ? TEXT("kim") : TEXT("");
	const bool bTurn = Name == TEXT("baslik") && Is(TEXT("baslik")) && With != Leaf;
	const bool bClose = !bTurn && (Name == TEXT("kapat") || (Name == Now && With.IsEmpty()));
	if (Name == TEXT("kapat") && Now.IsEmpty())
	{
		// Escape with nothing open: first the card, then the pause menu.
		if (T->PickedBuilding >= 0 || T->PickedPerson >= 0 || T->PickedSpot.Tile >= 0) { T->PickedBuilding = T->PickedPerson = -1; T->PickedSpot = {}; return; }
		Name = TEXT("mola");
	}
	else if (bClose && Now == TEXT("baslik")) return;
	else if (bClose) Name.Empty();
	if (Name == TEXT("baslik") && !bTurn && !Now.IsEmpty() && !pages::Save()) return;      // behind the title the valley would be lost
	if (Sheet) { Sheet->Leave(); Leaving.Add(Sheet); Sheet.Reset(); }
	const bool bWas = !Now.IsEmpty();
	Now = Name; Leaf = Name == TEXT("baslik") ? With : TEXT("");
	if (Name.IsEmpty()) { if (bWas) look::Sound(TEXT("kapat")); }
	else if (Name != TEXT("baslik") || bTurn) look::Sound(TEXT("kagit"));
	TSharedPtr<SWidget> W;
	FVector2f From(0, 40);
	if (Name == TEXT("baslik")) { if (Veil && VeilLeft == 0) VeilLeft = 5; T->PickedBuilding = T->PickedPerson = T->Follow = -1; W = Leaf == TEXT("kim") ? pages::Who() : Leaf == TEXT("yer") ? pages::Where() : pages::Title(); From = Leaf.IsEmpty() ? FVector2f(-60, 0) : FVector2f(0, 0); }
	else if (Name == TEXT("mola")) W = pages::Rest();
	else if (Name == TEXT("ayarlar")) W = pages::Settings();
	else if (Name == TEXT("insa")) { W = pages::Build(With); From = FVector2f(0, 160); }
	else if (Name == TEXT("istekler")) { W = pages::Wishes(With); From = FVector2f(120, 0); }
	else if (Name == TEXT("ambar")) W = pages::Store();
	else if (Name == TEXT("takas")) W = pages::Trade();
	else if (Name == TEXT("mektup")) W = pages::Letter(With);
	else if (Name == TEXT("esya") && T->Town.item(FCString::Atoi(*With))) W = pages::Item(With);
	else if (Name == TEXT("zanaat"))
	{
		// The bench stands in a house.
		if (Algo::AnyOf(T->Town.buildings, [T](const nefes::Building& B) { return B.built >= 1 && T->Town.def(B).kind == "zanaat"; })) W = pages::Bench(With);
		else { Now.Empty(); pages::Open.Empty(); pages::Do(nefes::tr("First, a {0}. You'll find it here, under Commons.", T->Defs.buildings[T->Defs.building("zanaat")].name), nullptr); Go(TEXT("insa:ortak")); return; }
	}
	else if (Name == TEXT("defter")) W = pages::Book(With);
	else if (Name == TEXT("sayim")) W = pages::TheCount(With);
	else if (Name == TEXT("ende") && T->Town.ending.day >= 0) { W = pages::Ending(); From = FVector2f(120, 0); EndIn = -1; }
	else Now.Empty();
	pages::Open = Now;
	bLand = Now == TEXT("insa") && With == TEXT("land");
	bPath = With == TEXT("yol") || With == TEXT("tasi") || With.StartsWith(TEXT("yard=")) || With.StartsWith(TEXT("put="));
	if (W) Layer->AddSlot(50)[SAssignNew(Sheet, SAppear).From(From)[SNew(SInvalidationPanel).Visibility(EVisibility::SelfHitTestInvisible)[W.ToSharedRef()]]];      // a page is painted anew only where something moves
	// Wherever one reads or tries things out, time waits.
	static const TCHAR* const Still[] = { TEXT("zanaat"), TEXT("defter"), TEXT("mola"), TEXT("ayarlar"), TEXT("mektup"), TEXT("takas"), TEXT("esya"), TEXT("sayim"), TEXT("ende") };
	if (!Now.IsEmpty()) T->PickedBuilding = T->PickedPerson = -1, T->PickedSpot = {};
	T->bPaused = Algo::AnyOf(Still, [&](const TCHAR* S) { return Now == S; });
	if (T->bPaused || Is(TEXT("baslik"))) T->Hand = ENefesHand::Look;
	FSlateApplication::Get().SetAllUserFocusToGameViewport();
}
void ANefesHud::Heard(const nefes::Notice& N) { if (!Is(TEXT("baslik"))) pages::Slip(N); }

void ANefesHud::Keys()
{
	UNefesTown* T = UNefesTown::Get(this);
	const APlayerController* C = PlayerOwner;
	if (!C || Is(TEXT("baslik")) || T->bPhoto) return;
	auto Hit = [&](const FKey& K) { return C->WasInputKeyJustPressed(K); };
	if (Hit(EKeys::B)) { if (bLand) Go(TEXT("kapat")); Go(TEXT("insa")); }
	if (Hit(EKeys::L)) Go(bLand ? TEXT("kapat") : TEXT("insa:land"));
	if (Hit(EKeys::P)) Go(Is(TEXT("sayim")) ? TEXT("kapat") : TEXT("sayim:kisiler"));
	if (Hit(EKeys::C)) Go(TEXT("zanaat"));
	if (Hit(EKeys::J)) Go(TEXT("defter"));
	if (Hit(EKeys::K)) Go(TEXT("istekler"));
	if (Hit(EKeys::V)) Go(TEXT("cagri"));
	if (Hit(EKeys::Delete)) pages::TakeDown();
	if (C->WasInputKeyJustReleased(EKeys::V)) pages::RingLet();
	if (Hit(EKeys::Tab)) { T->bBreathView = !T->bBreathView; look::Sound(TEXT("tik")); }
	const FKey Speeds[3] = { EKeys::One, EKeys::Two, EKeys::Three };
	const FKey Folks[4] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
	if (pages::Ringing()) { for (int32 I = 0; I < 4; ++I) if (Hit(Folks[I])) { pages::RingPick(I); break; } return; }
	for (int32 I = 0; I < 3; ++I) if (Hit(Speeds[I])) { T->Speed = float(1 << I); look::Sound(TEXT("zaman")); }
}
void ANefesHud::Tick(float Dt)
{
	Super::Tick(Dt);
	UNefesTown* T = UNefesTown::Get(this);
	if (!T || !Layer) return;
	if (Tongue)
	{
		// Everything is written anew: the data, the town that lies on it, the interface over both.
		const FString Page = Leaf.IsEmpty() ? Now : Now + TEXT(":") + Leaf, To = *Tongue;
		Tongue.Reset(); Now.Empty(); Leaf.Empty();
		T->Speak(To); Lay();
		Layer->RemoveSlot(Veil.ToSharedRef()); Veil.Reset();
		if (!Page.IsEmpty()) Go(Page);
	}
	const bool bTitle = Is(TEXT("baslik"));
	Keys();
	Light.Tick(*T, Dt);
	PhotoFor = T->bPhoto ? PhotoFor + Dt : 0;
	PhotoHint->SetRenderOpacity(FMath::Clamp(FMath::Min(PhotoFor * 3, 3.4f - PhotoFor), 0.f, 1.f));
	// Who came for the path alone, or to move something, does not want the drawer afterwards; who has just laid a house wants to see it, and the next advice.
	const bool bHolds = T->Hand != ENefesHand::Look; const size_t Stand = T->Town.buildings.size();
	if (Is(TEXT("insa")) && !bHolds && (bPath || (bHeld && Stand > Stood))) Go(TEXT("kapat"));
	bHeld = bHolds; Stood = Stand;
	if (!Now.IsEmpty() && (T->PickedBuilding >= 0 || T->PickedPerson >= 0 || T->PickedSpot.Tile >= 0) && !bTitle) { const int32 B = T->PickedBuilding, P = T->PickedPerson; const FNefesSpot S = T->PickedSpot; Go(TEXT("kapat")); T->PickedBuilding = B; T->PickedPerson = P; T->PickedSpot = S; }      // one thing at a time
	Leaving.RemoveAll([this](const TSharedPtr<SAppear>& S) { if (S->Gone()) Layer->RemoveSlot(S.ToSharedRef()); return S->Gone(); });
	// The bar steps back while a whole page is read, and the world darkens a little behind it.
	const bool bWhole = Is(TEXT("zanaat")) || Is(TEXT("defter")) || Is(TEXT("ende")), bShade = T->bPaused && !Is(TEXT("ende"));
	const float K = 1 - FMath::Exp(-Dt * 9);
	ShadeIn += ((bShade ? 1 : 0) - ShadeIn) * K; PlayIn += ((bWhole || bTitle ? 0 : 1) - PlayIn) * K;
	Shade->SetVisibility(ShadeIn < .01f ? EVisibility::Collapsed : bShade ? EVisibility::Visible : EVisibility::HitTestInvisible); Shade->SetRenderOpacity(ShadeIn);
	Play->SetVisibility(PlayIn < .02f ? EVisibility::Collapsed : bWhole || bTitle ? EVisibility::HitTestInvisible : EVisibility::SelfHitTestInvisible); Play->SetRenderOpacity(PlayIn);
	if (VeilLeft > 0 && Veil)
	{
		// The painting of the valley gives way to the valley itself.
		VeilLeft = bTitle ? VeilLeft - FMath::Min(Dt, .1f) : 0;
		Veil->SetRenderOpacity(FMath::SmoothStep(0.f, 2.f, VeilLeft)); Veil->SetVisibility(EVisibility::HitTestInvisible);
		if (VeilLeft <= 0) { Layer->RemoveSlot(Veil.ToSharedRef()); Veil.Reset(); }
	}
	if (bTitle)
		if (ANefesCamera* C = Cast<ANefesCamera>(PlayerOwner ? PlayerOwner->GetPawn() : nullptr))
		{
			// A slow round over the valley.
			const float A = GetWorld()->GetRealTimeSeconds() * .02f;
			C->Goal = FVector2f(64 + FMath::Cos(A) * 13, 62 + FMath::Sin(A) * 11); C->YawGoal = A * 40; C->FarGoal = 74 + FMath::Sin(A * 1.7f) * 22; C->PitchGoal = 27;
		}
	// The last one is gone: some seconds of silence, then the page. A save of such a town opens it as well.
	if (T->Town.ending.day < 0) EndIn = 0;
	else if (EndIn >= 0 && !bTitle && !T->bPaused && (EndIn += Dt) > 4) Go(TEXT("ende"));
	const int32 Day = int32(T->Town.day);
	if (LastDay >= 0 && Day != LastDay && !bTitle) pages::Save();
	LastDay = Day;
}
