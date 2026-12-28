#include "Audio/NefesSound.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/NefesTown.h"
#include "GameFramework/GameUserSettings.h"
#include "World/NefesCamera.h"
#include "HAL/FileManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Scalability.h"
#include "UI/NefesPages.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

/** The title over the living valley, the pause menu, the settings and the three save slots. */
using namespace look;

// ---------------------------------------------------------------- settings and saves
static const TCHAR* const Part = TEXT("Nefes.Arayuz");
static float Scale = 1;
static int32 Quality = 1, SlotNow = 1;
static void Keep() { GConfig->SetFloat(Part, TEXT("Boy"), Scale, GGameUserSettingsIni); GConfig->SetInt(Part, TEXT("Guzellik"), Quality, GGameUserSettingsIni); GConfig->SetInt(Part, TEXT("Vadi"), SlotNow, GGameUserSettingsIni); GConfig->Flush(false, GGameUserSettingsIni); }
float pages::UserScale() { return Scale; }
/** English is what the game is written in; each language is called by its own name. */
static const TCHAR* const Tongues[2] = { TEXT("English"), TEXT("T\u00FCrk\u00E7e") };
static void Speak(int32 I)
{
	if (I == int32(nefes::turkish())) return;
	GConfig->SetString(Part, TEXT("Dil"), I ? TEXT("tr") : TEXT("en"), GGameUserSettingsIni); Keep();
	pages::Go(I ? TEXT("dil:tr") : TEXT("dil:en"));
}
/** 0 light, 1 balanced, 2 beautiful. The sharpness of the picture counts most on a graphics chip that shares the memory. */
static void Beauty(int32 Q)
{
	Quality = Q;
	Scalability::FQualityLevels L = Scalability::GetQualityLevels();
	L.SetFromSingleQualityLevel(Q == 0 ? 0 : Q == 1 ? 1 : 2);
	L.ResolutionQuality = Q == 0 ? 67 : Q == 1 ? 85 : 100;
	Scalability::SetQualityLevels(L);
}
void pages::ApplySettings()
{
	GConfig->GetFloat(Part, TEXT("Boy"), Scale, GGameUserSettingsIni); GConfig->GetInt(Part, TEXT("Guzellik"), Quality, GGameUserSettingsIni); GConfig->GetInt(Part, TEXT("Vadi"), SlotNow, GGameUserSettingsIni);
	Scale = FMath::Clamp(Scale, .8f, 1.3f); SlotNow = FMath::Clamp(SlotNow, 1, 3); Quality = FMath::Clamp(Quality, 0, 2);
	int32 Was = 0;
	if (GConfig->GetInt(Part, TEXT("Guzellik"), Was, GGameUserSettingsIni)) Beauty(Quality);       // nobody chose: the configuration as it is
}
FString pages::Slot() { return FString::Printf(TEXT("vadi%d"), SlotNow); }
static FString SlotPath(int32 I) { return Town()->SavePath(FString::Printf(TEXT("vadi%d"), I)); }
static bool Full(int32 I) { return Town()->Saved(FString::Printf(TEXT("vadi%d"), I)); }
bool pages::AnySave()
{
	if (Full(SlotNow)) return true;
	for (int32 I = 1; I <= 3; ++I) if (Full(I)) { SlotNow = I; return true; }
	return false;
}
/** Beside every save lie four numbers for the slot's card (day, season, people, calm), so that the title need not read whole valleys. */
bool pages::Save()
{
	const nefes::Town& T = Town()->Town;
	if (!Town()->Save(Slot())) { UE_LOG(LogNefes, Error, TEXT("could not save to %s"), *SlotPath(SlotNow)); nefes::Notice N; N.kind = nefes::Notice::Refused; N.text = "The valley could not be saved. The disk may be full: make a little room and try again."; Slip(N); return false; }
	FFileHelper::SaveStringToFile(FString::Printf(TEXT("%d %d %d %d"), int32(T.day) + 1, T.season(), int32(T.people.size()), FMath::RoundToInt(T.calm())), *(SlotPath(SlotNow) + TEXT(".not")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	return true;
}

// ---------------------------------------------------------------- the title
static TSharedRef<STextBlock> OverWorld(const FString& S, const FSlateFontInfo& F, const FLinearColor& C = Cream)
{
	const TSharedRef<STextBlock> T = Words(S, F, C);
	T->SetShadowOffset(FVector2D(0, 3)); T->SetShadowColorAndOpacity(Rgb(0x1A0E07, .72f));
	return T;
}
/** Whoever comes back is told what the last evening letter promised. */
static void Remember()
{
	const nefes::Town& T = Town()->Town;
	for (auto L = T.letters.rbegin(); L != T.letters.rend() && int32(T.day) - L->day < 2; ++L)
	{
		const size_t From = L->title.rfind(" from "), Hook = L->text.rfind("\n\n");
		if (!L->title.starts_with("Evening letter") || From == std::string::npos) continue;
		if (Hook == std::string::npos) return;
		nefes::Notice N;
		N.title = "Where we left off"; N.text = L->text.substr(Hook + 2);
		for (const nefes::Person& P : T.people) if (P.name == L->title.substr(From + 6)) N.person = P.id;
		pages::Slip(N);
		return;
	}
}
static int32 SlotNew = 1;
/** What to look at first. The calm game has its hearth in the middle of the map; in the new one people land where the player wants: the Common Hearth if it stands, or else the people themselves. */
static FVector2f Heart()
{
	const nefes::Town& T = Town()->Town;
	if (!T.winter || T.people.empty()) return FVector2f(64, 64);
	for (const nefes::Building& B : T.buildings) if (const nefes::BuildingDef& D = T.defs->buildings[B.def]; B.built >= 1 && D.id == "ocak") return FVector2f(B.x + (B.turn & 1 ? D.d : D.w) * .5f, B.y + (B.turn & 1 ? D.w : D.d) * .5f);
	FVector2f Sum(0, 0); for (const nefes::Person& P : T.people) Sum += FVector2f(P.x, P.y);
	return Sum / float(T.people.size());
}
static void Enter(int32 I, bool bNew, uint32 Seed = 0, nefes::Folk People = nefes::Folk::Kor, int32 Landing = 0, int32 Hard = 1)
{
	SlotNow = I;
	if (bNew) Town()->Start(Seed, People, Landing, Hard);
	else if (!Town()->Load(pages::Slot())) Town()->Start(uint32(I));
	const std::string Says = bNew ? std::string() : Town()->LoadSays;
	if (!Says.empty()) Town()->PutAside(pages::Slot());
	Keep();
	pages::Go(TEXT("kapat_baslik"));
	if (const APlayerController* C = Town()->GetWorld()->GetFirstPlayerController())
		if (ANefesCamera* Eye = Cast<ANefesCamera>(C->GetPawn())) { const bool bNear = bNew && Town()->Town.winter; Eye->Goal = Heart() + FVector2f(0, bNear ? 2 : 0); Eye->FarGoal = bNear ? 33 : 56; Eye->PitchGoal = bNear ? 34 : 23; Eye->YawGoal = 360 * FMath::RoundToFloat(Eye->YawNow / 360) - 6; }      // from the round of the title to the hearth, or so near to those who have just landed that one can count them, all above the bar
	if (bNew && !Town()->Town.letters.empty()) pages::Go(TEXT("mektup"));               // the calm game begins with a letter
	else if (!bNew) Remember();
	// The title hears nothing. That a town is lost, or part of its last days, stands there until somebody has read it.
	if (!Says.empty() && Town()->bUnread) { nefes::Notice N; N.kind = nefes::Notice::Refused; N.text = Says; pages::Slip(N, true); }
	else pages::Do(Says, nullptr);
}
void pages::Begin(uint32 Seed, nefes::Folk People, int32 Landing, int32 Hard) { Enter(SlotNew, true, Seed, People, Landing, Hard); }
void pages::Again(bool bSame)
{
	const nefes::Town& T = Town()->Town;
	SlotNew = SlotNow;                                     // what has ended makes room, not another valley
	if (bSame) Enter(SlotNow, true, T.seed, T.folk, T.landing, T.hardness); else pages::Go(TEXT("baslik:kim"));
}
/** Where a new valley goes: the first empty slot, 0 when all are full. */
static int32 Free() { for (int32 I = 1; I <= 3; ++I) if (!Full(I)) return I; return 0; }
/** The three slots; an empty one starts a valley, a full one asks first when it would be written over. */
class SSlots : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSlots) : _New(false) {}
		SLATE_ARGUMENT(bool, New)
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { bNew = A._New; Lay(); }
private:
	void Lay()
	{
		const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
		V->AddSlot().AutoHeight().Padding(0, 0, 0, 10)[Words(bNew ? TEXT("Three valleys are full. Which one goes?") : TEXT("Which valley?"), Title(30))];
		for (int32 I = 1; I <= 3; ++I)
		{
			FString Note;
			const bool bFull = Full(I);
			FString Head = TEXT("Empty"), Body = TEXT("Nobody lives here yet.");
			if (bFull)
			{
				Head = TEXT("An older valley"); Body.Empty();
				TArray<FString> N;
				FFileHelper::LoadFileToString(Note, *(SlotPath(I) + TEXT(".not"))); Note.ParseIntoArrayWS(N);
				if (N.Num() == 4 && N[1].IsNumeric()) Head = Tr(TEXT("Day {0}, {1}"), N[0], SeasonName(FCString::Atoi(*N[1]) & 3)), Body = Many(FCString::Atoi(*N[2]), TEXT("person"), TEXT("people")) + Tr(TEXT(", calm {0}"), N[3]);
			}
			const bool bAsk = bNew && bFull && Asked == I;
			if (bAsk) { Head = TEXT("Start over here?"); Body = TEXT("This valley will be gone for good. Click again if you're sure."); }
			V->AddSlot().AutoHeight().Padding(0, 6)
			[
				SNew(SBox).WidthOverride(430)
				[
					SNew(SPress).Frame(TEXT("kart")).Tint(bAsk ? Rgb(0xF6D6BC) : FLinearColor::White).On(bNew || bFull).Padding(FMargin(22, 13)).Sound(TEXT("sec")).OnPress_Lambda([this, I, bFull] { if (bNew && bFull && Asked != I) { Asked = I; Lay(); } else if (bNew) SlotNew = I, pages::Go(TEXT("baslik:kim")); else Enter(I, false); })
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 18, 0)[Words(FString::FromInt(I), Title(40), Copper)]
						+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Words(Head, Bold(20))] + SVerticalBox::Slot().AutoHeight()[Lines(Body, 320, Text(17), Soft)]]
					]
				]
			];
		}
		ChildSlot[SNew(SPlate).Padding(FMargin(34, 26))[V]];
	}
	bool bNew = false;
	int32 Asked = 0;
};
/** docs/CREDITS.md on a sheet: headings, lines and tables, the links as plain words. In the finished game it lies beside the game's folder. */
static TSharedRef<SWidget> Credits()
{
	const FString Beside = FPaths::ProjectDir() / TEXT("../CREDITS.md");
	TArray<FString> All;
	FFileHelper::LoadFileToStringArray(All, *(IFileManager::Get().FileExists(*Beside) ? Beside : FPaths::ProjectDir() / TEXT("../docs/CREDITS.md")));
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	constexpr float Wide = 600;
	bool bTable = false;
	for (FString L : All)
	{
		for (int32 A, M, Z; (M = L.Find(TEXT("]("))) > 0 && (Z = L.Find(TEXT(")"), ESearchCase::CaseSensitive, ESearchDir::FromStart, M)) > 0 && (A = L.Find(TEXT("["), ESearchCase::CaseSensitive, ESearchDir::FromEnd, M)) >= 0;) L = L.Left(A) + L.Mid(A + 1, M - A - 1) + L.Mid(Z + 1);
		const bool bRow = L.StartsWith(TEXT("|")), bFirst = bRow && !bTable;
		bTable = bRow;
		if (L.IsEmpty() || L.StartsWith(TEXT("# ")) || L.StartsWith(TEXT("|--")) || bFirst) continue;
		if (L.StartsWith(TEXT("- "))) L = TEXT("•  ") + L.Mid(2);
		if (L.StartsWith(TEXT("## "))) V->AddSlot().AutoHeight().Padding(0, 20, 0, 4)[Words(L.Mid(3), look::Title(26))];
		else if (bRow)
		{
			TArray<FString> C;
			L.ParseIntoArray(C, TEXT("|"));
			for (FString& S : C) S.TrimStartAndEndInline();
			if (C.Num() < 2) continue;
			V->AddSlot().AutoHeight().Padding(0, 2)[Lines(C[0], Wide, Bold(17))];
			V->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[Lines(C.Num() > 2 ? C[1] + TEXT(", ") + C[2] : C[1], Wide, Text(16), Soft)];
		}
		else V->AddSlot().AutoHeight().Padding(0, 5)[Lines(L, Wide, Text(18))];
	}
	return SNew(SPlate).Padding(FMargin(40, 30, 28, 36))
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Words(TEXT("Credits"), look::Title(34))]
		+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).WidthOverride(Wide + 24).HeightOverride(400)[Scroll(V)]]
	];
}
TSharedRef<SWidget> pages::Title()
{
	const TSharedRef<SBox> Side = SNew(SBox);
	const TSharedRef<SVerticalBox> Menu = SNew(SVerticalBox);
	auto Add = [&](const TCHAR* Label, TFunction<void()> Then, bool bFirst = false) { Menu->AddSlot().AutoHeight().Padding(0, 9)[SNew(SBox).WidthOverride(330)[TextButton(Label, FSimpleDelegate::CreateLambda([Then] { Then(); }), bFirst ? TEXT("bakir") : TEXT("dugme"), true, 27)]]; };
	const bool bAny = AnySave();
	int32 Valleys = 0;
	for (int32 I = 1; I <= 3; ++I) Valleys += Full(I);
	auto Beside = [Side](TSharedRef<SWidget> W) { Side->SetContent(SNew(SAppear).From(FVector2f(-40, 0))[W]); };
	if (bAny) Add(TEXT("Continue"), [Beside, Valleys] { if (Valleys > 1) Beside(SNew(SSlots)); else Enter(SlotNow, false); }, true);
	Add(TEXT("New valley"), [Beside] { if (const int32 I = Free()) SlotNew = I, pages::Go(TEXT("baslik:kim")); else Beside(SNew(SSlots).New(true)); }, !bAny);
	Add(TEXT("Settings"), [Beside] { Beside(pages::Settings(false)); });
	Add(TEXT("Quit"), [] { UKismetSystemLibrary::QuitGame(Town(), nullptr, EQuitPreference::Quit, false); });
	Menu->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)[SNew(SPress).Padding(FMargin(14, 5, 14, 7)).OnPress_Lambda([Beside] { Beside(Credits()); })[OverWorld(TEXT("Credits"), Bold(20), Rgb(0xE9D6B4))]];
	const TSharedRef<SHorizontalBox> Speech = SNew(SHorizontalBox);
	for (int32 I = 0; I < 2; ++I) Speech->AddSlot().AutoWidth()[SNew(SPress).Padding(FMargin(14, 3, 14, 5)).OnPress_Lambda([I] { Speak(I); })[OverWorld(Tongues[I], Bold(20), I == int32(nefes::turkish()) ? Rgb(0xFFD88A) : Rgb(0xE9D6B4, .7f))]];
	Menu->AddSlot().AutoHeight().HAlign(HAlign_Center)[Speech];
	const TSharedRef<SHorizontalBox> Folks = SNew(SHorizontalBox);
	for (int32 I = 0; I < 4; ++I) Folks->AddSlot().AutoWidth().Padding(0, 0, 18, 0)[SNew(SAppear).Delay(.25f + I * .12f).From(FVector2f(0, 18))[Icon(TEXT("halk_") + FString(UTF8_TO_TCHAR(nefes::FolkIds[I])), 58, Folk(nefes::Folk(I)), FolkName(nefes::Folk(I)))]];
	return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		// Dusk at the left edge, so that the letters stand out over any valley.
		+ SOverlay::Slot().HAlign(HAlign_Left).Padding(-520, -260, 0, -260)[SNew(SBox).WidthOverride(1640)[SNew(SImage).Image(&Frame("golge").Brush).ColorAndOpacity(FLinearColor(1, 1, 1, .72f)).Visibility(EVisibility::HitTestInvisible)]]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(130, 0, 0, 40)
		[
			SNew(SVerticalBox).Visibility(EVisibility::SelfHitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight()[OverWorld(TEXT("Four Breaths"), look::Title(148))]
			+ SVerticalBox::Slot().AutoHeight().Padding(8, -14, 0, 22)[OverWorld(TEXT("One valley, four elements, and a winter on its way."), Slant(27), Rgb(0xF3DFBC))]
			+ SVerticalBox::Slot().AutoHeight().Padding(8, 0, 0, 34)[Folks]
			// Room for the tallest sheet from the beginning, so that nothing jumps when one opens.
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[SNew(SBox).HeightOverride(520)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Menu] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(56, 0, 0, 0)[Side]]]
		];
}
TSharedRef<SWidget> pages::Rest()
{
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().HAlign(HAlign_Center)[Words(TEXT("Paused"), look::Title(42))];
	V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 14)[Words(TEXT("The valley is catching its breath, too."), Slant(19), Soft)];
	auto Add = [&](const TCHAR* Label, TFunction<void()> Then, bool bFirst = false) { V->AddSlot().AutoHeight().Padding(0, 7)[SNew(SBox).WidthOverride(310)[TextButton(Label, FSimpleDelegate::CreateLambda([Then] { Then(); }), bFirst ? TEXT("bakir") : TEXT("dugme"), true, 24)]]; };
	Add(TEXT("Continue"), [] { pages::Go(TEXT("kapat")); }, true);
	Add(TEXT("Settings"), [] { pages::Go(TEXT("ayarlar")); });
	Add(TEXT("Back to title"), [] { pages::Go(TEXT("baslik")); });
	Add(TEXT("Save and quit"), [] { if (pages::Save()) UKismetSystemLibrary::QuitGame(Town(), nullptr, EQuitPreference::Quit, false); });
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SPlate).Padding(FMargin(48, 32, 48, 40))[V]];
}

// ---------------------------------------------------------------- the settings page
/** A groove with a copper bead. */
class SSlide : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSlide) : _Value(0) {}
		SLATE_ARGUMENT(float, Value)
		SLATE_ARGUMENT(TFunction<void(float)>, Moved)
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { Value = A._Value; Moved = A._Moved; SetCanTick(false); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(290, 44); }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const FVector2f S = G.GetLocalSize();
		const FLinearColor All = Style.GetColorAndOpacityTint();
		const float X = 18 + (S.X - 36) * Value;
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2f(S.X - 12, 12), FSlateLayoutTransform(FVector2f(6, S.Y / 2 - 6))), Soft_(6), ESlateDrawEffect::None, Rgb(0x4A3226, .35f) * All);
		FSlateDrawElement::MakeBox(Out, Layer + 1, G.ToPaintGeometry(FVector2f(X - 6, 12), FSlateLayoutTransform(FVector2f(6, S.Y / 2 - 6))), Soft_(6), ESlateDrawEffect::None, Copper * All);
		constexpr float B = 38;
		FSlateDrawElement::MakeBox(Out, Layer + 2, G.ToPaintGeometry(FVector2f(B, B), FSlateLayoutTransform(FVector2f(X - B / 2, S.Y / 2 - B / 2))), &Frame("yuvarlak").Brush, ESlateDrawEffect::None, All);
		return Layer + 2;
	}
	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override { To(G, E); return FReply::Handled().CaptureMouse(AsShared()); }
	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override { if (!HasMouseCapture()) return FReply::Unhandled(); To(G, E); return FReply::Handled(); }
	virtual FReply OnMouseButtonUp(const FGeometry&, const FPointerEvent&) override { if (HasMouseCapture()) Sound(TEXT("tik")); return FReply::Handled().ReleaseMouseCapture(); }
private:
	void To(const FGeometry& G, const FPointerEvent& E) { Value = FMath::Clamp((float(G.AbsoluteToLocal(E.GetScreenSpacePosition()).X) - 18) / (G.GetLocalSize().X - 36), 0.f, 1.f); Moved(Value); Invalidate(EInvalidateWidgetReason::Paint); }
	float Value = 0;
	TFunction<void(float)> Moved;
};
static TSharedRef<SWidget> Choice(std::initializer_list<const TCHAR*> Names, TFunction<int32()> Now, TFunction<void(int32)> Then)
{
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	int32 I = 0;
	for (const TCHAR* N : Names)
	{
		Row->AddSlot().AutoWidth().Padding(0, 0, 10, 0)[SNew(SPress).Frame(TEXT("kart")).Padding(FMargin(16, 8)).Sound(TEXT("sec")).Chosen_Lambda([Now, I] { return Now() == I; }).OnPress_Lambda([Then, I] { Then(I); })[Words(N, Bold(18))]];
		++I;
	}
	return Row;
}
TSharedRef<SWidget> pages::Settings(bool bClose)
{
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight().Padding(0, 0, 0, 12)[Words(TEXT("Settings"), look::Title(34))];
	auto Line = [&](const TCHAR* Name, TSharedRef<SWidget> W) { V->AddSlot().AutoHeight().Padding(0, 9)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SBox).WidthOverride(190)[Words(Name, Text(20))]] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[W]]; };
	auto Loud = [&](const TCHAR* Name, ENefesVolume Which) { Line(Name, SNew(SSlide).Value(ANefesSound::Volume(Which)).Moved([Which](float F) { ANefesSound::SetVolume(Which, F); })); };
	Line(TEXT("Language"), Choice({ Tongues[0], Tongues[1] }, [] { return int32(nefes::turkish()); }, &Speak));
	Loud(TEXT("Music"), ENefesVolume::Music); Loud(TEXT("Sounds"), ENefesVolume::Sound); Loud(TEXT("Nature"), ENefesVolume::Place);
	Line(TEXT("Graphics"), Choice({ TEXT("Light"), TEXT("Balanced"), TEXT("Beautiful") }, [] { return Quality; }, [](int32 I) { Beauty(I); Keep(); }));
	Line(TEXT("Text size"), Choice({ TEXT("Small"), TEXT("Medium"), TEXT("Large") }, [] { return Scale < .95f ? 0 : Scale > 1.05f ? 2 : 1; }, [](int32 I) { Scale = I == 0 ? .88f : I == 1 ? 1 : 1.15f; Keep(); }));
	Line(TEXT("Display"), Choice({ TEXT("Window"), TEXT("Full screen") }, [] { return GEngine->GetGameUserSettings()->GetFullscreenMode() == EWindowMode::Windowed ? 0 : 1; }, [](int32 I)
	{
		UGameUserSettings* S = GEngine->GetGameUserSettings();
		S->SetFullscreenMode(I ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed); S->SetScreenResolution(I ? S->GetDesktopResolution() : S->GetDesktopResolution().X > 1600 ? FIntPoint(1600, 900) : FIntPoint(1120, 630)); S->ApplyResolutionSettings(false); S->SaveSettings();
	}));
	const TSharedRef<SWidget> Sheet = SNew(SPlate).Padding(FMargin(40, 30, 40, 36))[V];
	return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[SNew(SOverlay) + SOverlay::Slot()[Sheet] + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, -8, -8, 0)[bClose ? CloseButton() : SNullWidget::NullWidget]];
}
