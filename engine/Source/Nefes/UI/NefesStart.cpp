#include "Async/Async.h"
#include "Async/ParallelFor.h"
#include "Core/Plan.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/NefesTown.h"
#include "UI/NefesPages.h"
#include "UI/NefesValley.h"
#include "UI/NefesBeside.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SEditableText.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

/** A new game, two pages of paper: who, and where (docs/BEGINNINGS.md, "The start, two pages"). The texts are in data/start.json. */
using namespace look;

static const nefes::Json& Told() { return Town()->Defs.file("start"); }
static const std::string& IdOf(nefes::Folk F) { static const std::string Id[5] = { "kor", "akar", "kaya", "esin", "ortak" }; return Id[int(F)]; }

// What has been chosen so far; it stays when one goes back a page.
static nefes::Folk Who = nefes::Folk::Kor;
static FString Word;
static int32 Place = 0, Hard = 1;

static void Side(int N, const std::function<void(int)>& F) { ParallelFor(N, [&](int32 I) { F(I); }); }
/** A sheet of paint as a brush. */
struct FPainting
{
	TStrongObjectPtr<UTexture2D> Kept;
	FSlateBrush Brush;
	explicit FPainting(const valley::Sheet& S)
	{
		UTexture2D* T = UTexture2D::CreateTransient(S.w, S.h, PF_B8G8R8A8);
		T->SRGB = true; T->LODGroup = TEXTUREGROUP_UI;
		FMemory::Memcpy(T->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE), S.bgra.data(), S.bgra.size());
		T->GetPlatformData()->Mips[0].BulkData.Unlock();
		T->UpdateResource();
		Kept.Reset(T);
		Brush.SetResourceObject(T); Brush.ImageSize = FVector2f(S.w, S.h); Brush.DrawAs = ESlateBrushDrawType::Image;
	}
};
/** Bare paper over the whole screen, the same under both pages. */
static TSharedRef<SWidget> Paper()
{
	const TSharedRef<FPainting> P = MakeShared<FPainting>(valley::bare(960, 540, Side));
	return SNew(SScaleBox).Stretch(EStretch::ScaleToFill)[SNew(SImage).Image_Lambda([P] { return &P->Brush; }).OnMouseButtonDown_Lambda([](const FGeometry&, const FPointerEvent&) { return FReply::Handled(); })];
}
static TSharedRef<SWidget> Back(const TCHAR* To)
{
	return SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(52, 0, 0, 40)[SNew(SPress).Padding(FMargin(14, 6)).OnPress_Lambda([To] { pages::Go(To); })[Words(TEXT("‹ Back"), Bold(22), Soft)]];
}

// ---------------------------------------------------------------- who
static TSharedRef<SWidget> Panel(nefes::Folk F)
{
	constexpr float Wide = 432, High = 648;
	const nefes::Json& J = Told()["who"][IdOf(F)];
	const bool bReady = J["ready"].yes();
	const FLinearColor Bright = bReady ? Cream : Ink, Pale = bReady ? Rgb(0xEAD9B8) : Soft;
	const TSharedRef<SVerticalBox> Under = SNew(SVerticalBox);
	auto Line = [&](const TCHAR* Head, const nefes::Json& What) { Under->AddSlot().AutoHeight().Padding(0, 3)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[SNew(SBox).WidthOverride(108)[Words(Head, Slant(18), Soft)]] + SHorizontalBox::Slot().AutoWidth()[Lines(Say(What.str()), Wide - 142, Text(18), bReady ? Ink : Soft)]]; };
	Line(TEXT("too much"), J["much"]); Line(TEXT("too little"), J["little"]); Line(TEXT("first winter"), J["winter"]);
	const FSlateBrush* Painted = Picture(TEXT("kim_") + Say(IdOf(F)));
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SPress).On(bReady).Grow(.012f).Sound(TEXT("kagit")).OnPress_Lambda([F] { Who = F; pages::Go(TEXT("baslik:yer")); })
			[
				SNew(SBox).WidthOverride(Wide).HeightOverride(High)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[Painted ? StaticCastSharedRef<SWidget>(SNew(SImage).Image(Painted)) : StaticCastSharedRef<SWidget>(SNew(SImage).Image(Soft_(12)).ColorAndOpacity(Mix(Folk(F), Rgb(0x1E130C), .3f)))]
					+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(26, 0, 20, 24)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[Words(FolkName(F), Title(40), Bright)]
						+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).MinDesiredHeight(54)[Lines(Say(J["sentence"].str()), Wide - 52, Slant(21), Pale)]]
					]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(26, 18, 0, 0)[bReady ? StaticCastSharedRef<SWidget>(Under) : StaticCastSharedRef<SWidget>(SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Under] + SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)[Words(Say(Told()["later"].str()), Slant(18), Copper)])];
}
TSharedRef<SWidget> pages::Who()
{
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	float Late = 0;
	for (const nefes::Folk F : { nefes::Folk::Kor, nefes::Folk::Kaya, nefes::Folk::Akar, nefes::Folk::Esin }) Row->AddSlot().AutoWidth().Padding(12, 0)[SNew(SAppear).Delay(Late).From(FVector2f(0, 30))[Panel(F)]], Late += .12f;
	return SNew(SOverlay)
		+ SOverlay::Slot()[Paper()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0, 0, 0, 24)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 14)[Words(TEXT("Who?"), look::Title(64))]
			+ SVerticalBox::Slot().AutoHeight()[Row]
		]
		+ SOverlay::Slot()[Back(TEXT("baslik"))];
}

// ---------------------------------------------------------------- where
struct FLanding { nefes::Spot At; FString Line; };
/** Everything the page knows about a valley. Worked out beside the game, never in its frame. */
struct FValley { uint32 Seed = 0; valley::Sheet Sheet; TArray<FLanding> Landings; TArray<TPair<nefes::Folk, nefes::Spot>> Names; };

static uint32 SeedOf(const FString& W) { return nefes::seedOf(TCHAR_TO_UTF8(*W)); }
/** The three places the land has for this people, and in one line what makes each of them different. */
static TArray<FLanding> LandingsOf(const nefes::Land& L, nefes::Folk F)
{
	TArray<const nefes::Landing*> All;
	for (const nefes::Landing& P : L.landings) if (P.folk == F) All.Add(&P);
	auto Most = [&All](const nefes::Landing* P, TFunctionRef<float(const nefes::Landing&)> Of, float Ahead) { for (const nefes::Landing* O : All) if (O != P && Of(*O) > Of(*P) - Ahead) return false; return true; };
	auto Way = [](int D) { return D < 9 ? TEXT("at the door") : D < 22 ? TEXT("down the path") : TEXT("far off"); };      // tiles on foot
	TArray<FLanding> Out;
	for (const nefes::Landing* P : All)
	{
		const bool bAllWarm = !All.ContainsByPredicate([](const nefes::Landing* O) { return O->warm >= 14; });      // then it tells nothing apart
		const TCHAR* const First = P->warm < 14 && !bAllWarm ? TEXT("Warm ground. ") : Most(P, [](const nefes::Landing& Q) { return Q.height; }, 4) ? TEXT("High ground. ") : Most(P, [](const nefes::Landing& Q) { return Q.soil * Q.strength; }, 20) ? TEXT("Good soil. ") : Most(P, [](const nefes::Landing& Q) { return Q.lee; }, .12f) ? TEXT("Out of the wind. ") : Most(P, [](const nefes::Landing& Q) { return Q.room; }, 1) ? TEXT("Room to grow. ") : TEXT("");
		const TCHAR* const Water = Way(P->water); const TCHAR* const Wood = Way(P->wood);
		Out.Add({ { P->x, P->y }, Tr(First) + (Water == Wood ? Tr(TEXT("Water and wood {0}."), Water) : P->wood < P->water ? Tr(TEXT("Wood {0}, water {1}."), Wood, Water) : Tr(TEXT("Water {0}, wood {1}."), Water, Wood)) });
	}
	return Out;
}
static TSharedRef<FValley> Survey(uint32 Seed, nefes::Folk F)
{
	const TSharedRef<FValley> V = MakeShared<FValley>();
	nefes::Land L;
	L.make(Seed);
	V->Seed = Seed;
	V->Sheet = valley::paint(L, 1920, 1080, Side);
	V->Landings = LandingsOf(L, F);
	for (FLanding& P : V->Landings) P.At = valley::on(L, P.At.x, P.At.y);
	for (int32 K = 0; K < 5; ++K)
	{
		double X = 0, Y = 0, N = 0;
		for (int32 I = 0; I < nefes::MapSize; ++I) for (int32 J = 0; J < nefes::MapSize; ++J) if (int(L.region[nefes::Land::at(J, I)]) == K) X += J, Y += I, ++N;
		if (N > 0) V->Names.Add({ nefes::Folk(K), valley::on(L, float(X / N), float(Y / N)) });
	}
	return V;
}

/** A wooden die: it turns while a valley is being painted. */
class SDie : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SDie) {}
		SLATE_ATTRIBUTE(bool, Rolls)
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { Rolls = A._Rolls; SetCanTick(true); SetVisibility(EVisibility::HitTestInvisible); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(62, 62); }
	virtual void Tick(const FGeometry&, const double, const float Dt) override
	{
		if (Rolls.Get() && Turn.Rests(Goal)) Goal += 90, Face = 1 + FMath::RandHelper(6);
		Turn.To(Goal, Dt, 160, 17);
	}
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const FLinearColor All = Style.GetColorAndOpacityTint();
		auto Box = [&](FVector2f At, float Size, const FSlateBrush* B, const FLinearColor& C, int32 L) { FSlateDrawElement::MakeRotatedBox(Out, L, G.ToPaintGeometry(FVector2f(Size, Size), FSlateLayoutTransform(At - Size / 2)), B, ESlateDrawEffect::None, FMath::DegreesToRadians(Turn.X), FVector2f(31, 31) - (At - Size / 2), FSlateDrawElement::RelativeToElement, C * All); };
		Box({ 33, 35 }, 50, Soft_(12), Rgb(0x2A190F, .35f), Layer); Box({ 31, 31 }, 50, Soft_(12), Rgb(0x6B4027), Layer + 1); Box({ 31, 31 }, 45, Soft_(12), Rgb(0xC79763), Layer + 2);
		static const int32 Pips[7] = { 0, 16, 68, 84, 325, 341, 365 };     // nine places, row by row, as bits
		for (int32 I = 0; I < 9; ++I) if (Pips[Face] >> I & 1) Box({ 31 + (I % 3 - 1) * 12.f, 31 + (I / 3 - 1) * 12.f }, 8, Disc(), Rgb(0x3A2114), Layer + 3);
		return Layer + 3;
	}
private:
	TAttribute<bool> Rolls;
	FSpring Turn;
	float Goal = 0;
	int32 Face = 5;
};
/** A pennant stuck into the map. */
class SFlag : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFlag) {}
		SLATE_ATTRIBUTE(bool, Chosen)
		SLATE_ARGUMENT(FLinearColor, Color)
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { Chosen = A._Chosen; Color = A._Color; SetCanTick(true); SetVisibility(EVisibility::HitTestInvisible); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(40, 58); }
	virtual void Tick(const FGeometry&, const double T, const float Dt) override { Up.To(Chosen.Get() ? 1 : 0, Dt, 180, 16); Now = float(FMath::Fmod(T, 1000.)); Invalidate(EInvalidateWidgetReason::Paint); }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const FLinearColor All = Style.GetColorAndOpacityTint();
		const float Foot = 54, Top = Foot - 30 - 16 * Up.X;
		auto Line = [&](TArray<FVector2f> P, const FLinearColor& C, float Thick, int32 L) { FSlateDrawElement::MakeLines(Out, L, G.ToPaintGeometry(), MoveTemp(P), ESlateDrawEffect::None, C * All, true, Thick); };
		DrawArc(Out, Layer, G, FVector2f(8, Foot), 5, 0, 1, Ink.CopyWithNewOpacity(.75f), 2);
		Line({ FVector2f(8, Foot), FVector2f(8, Top) }, Ink, 2.6f, Layer + 1);
		for (float Y = 0; Y <= 15; Y += 1.5f)
		{
			const float Long = 26 * (1 - FMath::Abs(Y - 7.5f) / 8.5f) + 3;
			TArray<FVector2f> P;
			for (int32 K = 0; K <= 4; ++K) { const float X = Long * K / 4; P.Add(FVector2f(9 + X, Top + 1 + Y + FMath::Sin(Now * 3.2f - X * .22f) * X * .07f)); }
			Line(MoveTemp(P), Mix(Mix(Color, Rgb(0xF3E8D0), .35f), Color, FMath::Clamp(Up.X, 0.f, 1.f)), 2.4f, Layer + 2);
		}
		return Layer + 2;
	}
private:
	TAttribute<bool> Chosen;
	FLinearColor Color;
	FSpring Up;
	float Now = 0;
};
class SWhere : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SWhere) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&)
	{
		SetCanTick(true);
		if (Word.IsEmpty()) Word = Another();
		const TSharedRef<SHorizontalBox> Ways = SNew(SHorizontalBox);
		int32 I = 0;
		for (const nefes::Json& J : Told()["hard"].list)
		{
			const TSharedRef<STextBlock> W = Words(Say(J["name"].str()), Bold(19));
			W->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([I] { return FSlateColor(Hard == I ? Ink : Rgb(0x6B5444, .62f)); }));
			Ways->AddSlot().AutoWidth()[SNew(SPress).Padding(FMargin(11, 5)).Sound(TEXT("sec")).Tip(TextTip(Say(J["name"].str()), Say(J["text"].str()))).OnPress_Lambda([I] { Hard = I; })
			[
				SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[W]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 1, 0, 0)[SNew(SBox).HeightOverride(2.5f)[SNew(SImage).Image(Soft_(6)).ColorAndOpacity_Lambda([I] { return FSlateColor(Hard == I ? Copper : FLinearColor::Transparent); })]]
			]];
			++I;
		}
		ChildSlot
		[
			SNew(SOverlay)
			+ SOverlay::Slot()[Paper()]
			+ SOverlay::Slot()[SNew(SScaleBox).Stretch(EStretch::ScaleToFill)[SNew(SBox).WidthOverride(1920).HeightOverride(1080)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[SAssignNew(Under, SImage).Visibility(EVisibility::HitTestInvisible)]
				+ SOverlay::Slot()[SAssignNew(Over, SImage).Visibility(EVisibility::HitTestInvisible)]
				+ SOverlay::Slot()[SAssignNew(Marks, SBox)]
			]]]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 22, 0, 0)[Words(TEXT("Where?"), look::Title(56))]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 24)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[SNew(SPress).Grow(.08f).Tip(TextTip(TEXT("Another valley"), TEXT("Every word is a valley, the same one for everybody."))).OnPress_Lambda([this] { Word = Another(); Field->SetText(FText::FromString(Word)); Ask(0); })[SNew(SDie).Rolls_Lambda([this] { return Wait >= 0 || Work.IsValid(); })]]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(18, 0, 62, 4)
				[
					SNew(SBox).MinDesiredWidth(270)[SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Quiet(SAssignNew(Field, SEditableText).Font(look::Title(40)).ColorAndOpacity(Ink).Text(FText::FromString(Word)).SelectAllTextWhenFocused(true).HintText(FText::FromString(Tr(TEXT("any word"))))
						.OnTextChanged_Lambda([this](const FText& S) { const FString W = S.ToString().TrimStartAndEnd().Left(40); if (!W.IsEmpty() && W != Word) { Word = W; Ask(.7f); } }))]
					+ SVerticalBox::Slot().AutoHeight()[SNew(SBox).HeightOverride(2)[SNew(SImage).Image(Soft_(6)).ColorAndOpacity(Rgb(0x6B5444, .5f))]]]
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(0, 0, 60, 34)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 26, 0)[Ways]
				+ SHorizontalBox::Slot().AutoWidth()[TextButton(TEXT("Begin"), FSimpleDelegate::CreateLambda([this] { if (Shown && Shown->Seed == SeedOf(Word)) pages::Begin(Shown->Seed, Who, Place, Hard); }), TEXT("bakir"), TAttribute<bool>::CreateLambda([this] { return Shown && Shown->Seed == SeedOf(Word); }), 28)]
			]
			+ SOverlay::Slot()[Back(TEXT("baslik:kim"))]
		];
		Ask(0);
	}
	virtual void Tick(const FGeometry& G, const double T, const float Dt) override
	{
		SCompoundWidget::Tick(G, T, Dt);
		if (Wait >= 0 && (Wait -= Dt) < 0 && Work.IsValid()) Wait = .05f;       // one valley after the other
		else if (Wait < 0 && Wait > -1)
		{
			Wait = -1;
			if (const uint32 S = SeedOf(Word); !Shown || S != Shown->Seed) Work = Async(EAsyncExecution::Thread, [S, F = Who] { return Survey(S, F); });
		}
		if (Work.IsValid() && Work.IsReady())
		{
			Shown = Work.Get(); Work.Reset();
			Old = New; New = MakeShared<FPainting>(Shown->Sheet); Shown->Sheet = {};
			Under->SetImage(Old ? &Old->Brush : nullptr); Under->SetRenderOpacity(Old ? 1 : 0); Over->SetImage(&New->Brush); Dry = 0;
			Place = FMath::Clamp(Place, 0, FMath::Max(0, Shown->Landings.Num() - 1));
			Marks->SetContent(Flags());
		}
		if (Dry < 1) Dry = FMath::Min(1.f, Dry + FMath::Min(Dt, .05f) * .9f), Over->SetRenderOpacity(FMath::SmoothStep(0.f, 1.f, Dry));
		else if (Old) Under->SetImage(nullptr), Under->SetRenderOpacity(0), Old.Reset();
	}
private:
	static FString Another()
	{
		const std::vector<nefes::Json>& A = Told()["front"].list; const std::vector<nefes::Json>& B = Told()["back"].list;
		return Say(A[size_t(FMath::RandHelper(int32(A.size())))].str() + B[size_t(FMath::RandHelper(int32(B.size())))].str());
	}
	void Ask(float In) { Wait = In; }
	TSharedRef<SWidget> Flags()
	{
		const TSharedRef<SConstraintCanvas> C = SNew(SConstraintCanvas);
		auto Put = [&](const valley::Box& B, TSharedRef<SWidget> W) { C->AddSlot().Anchors(FAnchors(0, 0)).Alignment(FVector2D::ZeroVector).AutoSize(true).Offset(FMargin(B.x, B.y, 0, 0))[W]; };
		auto Sized = [](nefes::Spot At, SWidget& W) { W.SlatePrepass(1); const FVector2f D(W.GetDesiredSize()); return valley::Box{ At.x * 1920, At.y * 1080, D.X, D.Y }; };
		// The edges of the sheet, the headline and what stands along the bottom.
		std::vector<valley::Box> Taken = { { 0, 0, 60, 1080 }, { 1870, 0, 50, 1080 }, { 800, 0, 320, 110 }, { 0, 960, 240, 120 }, { 690, 950, 480, 130 }, { 1400, 950, 520, 130 } }, Feet;
		TArray<TSharedRef<STextBlock>> Sentences;
		for (const FLanding& L : Shown->Landings)
		{
			FSlateFontInfo Font = Bold(19); Font.OutlineSettings = FFontOutlineSettings(3, Rgb(0xF3E8D0, .88f));
			Sentences.Add(Lines(L.Line, 250, Font));
			Feet.push_back(Sized(L.At, *Sentences.Last()));
		}
		const std::vector<valley::Box> Beside = valley::beside(Feet, Taken);
		for (int32 I = 0; I < Sentences.Num(); ++I)
		{
			const TSharedRef<STextBlock>& W = Sentences[I];
			W->SetJustification(Beside[I].x < Feet[I].x ? ETextJustify::Right : ETextJustify::Left);
			W->SetColorAndOpacity(TAttribute<FSlateColor>::CreateLambda([I] { return FSlateColor(Place == I ? Ink : Rgb(0x5A4436)); }));
			// Flag and words are pressed each for itself: between them there may be room for the flag of another.
			auto Press = [I](TSharedRef<SWidget> What) { return SNew(SAppear).Delay(.8f + I * .18f).From(FVector2f(0, -26))[SNew(SPress).Grow(.05f).Sound(TEXT("sec")).OnPress_Lambda([I] { Place = I; })[What]]; };
			Put(Beside[I], Press(W));
			Put(valley::flagAt(Feet[I]), Press(SNew(SFlag).Color(Folk(Who)).Chosen_Lambda([I] { return Place == I; })));
			Taken.push_back(Beside[I]); Taken.push_back(valley::flagAt(Feet[I]));
		}
		// The names of the lands give way to them.
		for (const auto& [F, At] : Shown->Names)
		{
			FSlateFontInfo Font = Slant(F == Who ? 30 : 25); Font.OutlineSettings = FFontOutlineSettings(3, Rgb(0xF3E8D0, .5f));
			const TSharedRef<STextBlock> W = Words(Say(Told()["lands"][IdOf(F)].str()), Font, Rgb(0x3B2A20, F == Who ? .95f : .72f));
			valley::Box B = Sized(At, *W);
			B.x -= B.w / 2; B.y -= B.h / 2;
			Taken.push_back(valley::clear(B, Taken));
			Put(Taken.back(), SNew(SAppear).Delay(.5f)[W]);
		}
		return C;
	}
	TSharedPtr<SEditableText> Field;
	TSharedPtr<SImage> Under, Over;
	TSharedPtr<SBox> Marks;
	TSharedPtr<FPainting> Old, New;
	TSharedPtr<FValley> Shown;
	TFuture<TSharedRef<FValley>> Work;
	float Wait = -1, Dry = 1;                              // until the next valley is begun; how far the paint has dried
};
TSharedRef<SWidget> pages::Where() { return SNew(SWhere); }
