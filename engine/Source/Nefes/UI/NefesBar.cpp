#include "Core/Story.h"
#include "Algo/Count.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/NefesTown.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Layout/ArrangedChildren.h"
#include "Life/NefesMesh.h"
#include "UI/NefesPages.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "World/NefesCamera.h"

/** What is always there while playing: the dial, the purse of goods, the four bonds, the notes of who wishes something, the dock and the slips. */
using namespace look;

/** The painted wheel of day and night turns behind a copper ring; the hour is at the top. */
class SDial : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SDial) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(128, 128); }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const FVector2f S = G.GetLocalSize();
		const FLinearColor All = Style.GetColorAndOpacityTint();
		const float Turn = (12 - Town()->Town.hour()) / 24 * UE_TWO_PI;
		FSlateDrawElement::MakeRotatedBox(Out, Layer, G.ToPaintGeometry(S - 12, FSlateLayoutTransform(FVector2f(6, 6))), &Frame("kadran").Brush, ESlateDrawEffect::None, Turn, TOptional<FVector2f>(), FSlateDrawElement::RelativeToElement, All);
		DrawFrame(Out, Layer + 1, G, Frame("halka"), All);
		// The hand: a drop of copper hanging from the ring.
		FSlateDrawElement::MakeBox(Out, Layer + 2, G.ToPaintGeometry(FVector2f(12, 22), FSlateLayoutTransform(FVector2f(S.X / 2 - 6, 3)), FSlateRenderTransform(FQuat2f(UE_PI)), FVector2f(.5f, .5f)), &Frame("yaprak").Brush, ESlateDrawEffect::None, Rgb(0xFFE2B0) * All);
		return Layer + 2;
	}
};
/** Pause and one to three arrows. */
class SPace : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SPace) : _Kind(0) {}
		SLATE_ARGUMENT(int32, Kind)
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { Kind = A._Kind; SetVisibility(EVisibility::HitTestInvisible); }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(34, 30); }
	virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		const FVector2f M = G.GetLocalSize() / 2;
		const FLinearColor C = (Town()->Speed == (Kind ? float(1 << (Kind - 1)) : 0.f) ? Gold : Rgb(0xE9D6B4, .62f)) * Style.GetColorAndOpacityTint();
		if (!Kind) for (const float X : { -5.f, 5.f }) FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), TArray<FVector2f>{ M + FVector2f(X, -7), M + FVector2f(X, 7) }, ESlateDrawEffect::None, C, true, 4);
		for (int32 I = 0; I < Kind; ++I) { const float X = (I - (Kind - 1) / 2.f) * 8.5f; FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), TArray<FVector2f>{ M + FVector2f(X - 3.5f, -7), M + FVector2f(X + 3.5f, 0), M + FVector2f(X - 3.5f, 7) }, ESlateDrawEffect::None, C, true, 3.4f); }
		return Layer;
	}
	int32 Kind = 0;
};

static TSharedRef<STextBlock> OnWood(const FString& S, const FSlateFontInfo& F, const FLinearColor& C = Cream)
{
	const TSharedRef<STextBlock> T = Words(S, F, C);
	T->SetShadowOffset(FVector2D(0, 1.5)); T->SetShadowColorAndOpacity(Rgb(0x1A0E07, .7f));
	return T;
}

static TSharedRef<SWidget> Time()
{
	UNefesTown* T = Town();
	const TSharedRef<SHorizontalBox> Paces = SNew(SHorizontalBox);
	static const TCHAR* const Tell[4] = { TEXT("Let time stand still (Space)"), TEXT("Normal speed (1)"), TEXT("Twice as fast (2)"), TEXT("Four times as fast (3)") };
	for (int32 I = 0; I < 4; ++I)
		Paces->AddSlot().AutoWidth()[SNew(SPress).Sound(TEXT("zaman")).Grow(.16f).Tip(TextTip(FString(), Tell[I])).OnPress_Lambda([T, I] { T->Speed = I ? float(1 << (I - 1)) : 0; })[SNew(SPace).Kind(I)]];
	return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().VAlign(VAlign_Center).Padding(64, 0, 0, 0)
		[
			SNew(SPlate).Frame(TEXT("levha")).Padding(FMargin(82, 11, 24, 8))
			[
				SNew(SBox).MinDesiredWidth(150)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SLive).Sign([T] { return Mark(int32(T->Town.day)); }).Make([T]() -> TSharedRef<SWidget>
						{
							return SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()[OnWood(Tr(TEXT("Day {0}"), int32(T->Town.day) + 1), Title(28))]
								+ SHorizontalBox::Slot().FillWidth(1).HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(12, 0, 0, 0)[Icon(SeasonIcon[T->Town.season()], 28)];
						})
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, -3, 0, 2)
					[SNew(STextBlock).Font(Text(17)).ColorAndOpacity(Rgb(0xE9D6B4, .85f)).Text_Lambda([T] { return FText::FromString(Tr(SeasonName(T->Town.season())) + TEXT(", ") + Clock(T->Town.hour())); })]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(-8, 0, 0, 0)[Paces]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)[SNew(SDial)];
}

/** Goods somebody waits for: first what the wishes ask and the hand would cost, then what runs low although it is used, then the first of what is there. */
static std::vector<int> MattersNow()
{
	const nefes::Town& T = Town()->Town;
	std::vector<int> All;
	auto Add = [&](int G) { if (All.size() < 7 && std::find(All.begin(), All.end(), G) == All.end()) All.push_back(G); };
	if (Town()->Hand == ENefesHand::Build && Town()->HandDef >= 0) for (const nefes::Amount& A : T.defs->buildings[Town()->HandDef].cost) Add(A.good);
	for (const nefes::Wish& W : T.wishes) for (const nefes::Amount& A : W.goods) Add(A.good);
	for (const nefes::Building& B : T.buildings)
		if (const auto& R = T.def(B).recipes; B.recipe >= 0 && B.recipe < int(R.size())) for (const nefes::Amount& A : R[B.recipe].in) if (T.store[A.good] < A.n * 3) Add(A.good);
	for (size_t G = 0; G < T.store.size() && All.size() < 6; ++G) if (T.store[G] >= 1) Add(int(G));
	std::sort(All.begin(), All.end());
	return All;
}
/** Less than two days or nights of it. In spring an empty woodpile is what a day begins with (countSays): only in winter it is the end. */
static bool Red(float Days, bool bWood) { return Days < 2 && (!bWood || Town()->Town.season() == 3); }
/** The new game: not how much there is of everything, but how long it lasts. */
static TSharedRef<SWidget> Lasts()
{
	const nefes::Reckoning& R = Town()->Town.reckoning;
	const nefes::Json& Told = Town()->Defs.file("count");
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	auto Add = [&](const char* Id, float Days)
	{
		const nefes::Json& J = Told["piles"][Id];
		const int32 Left = FMath::FloorToInt32(Days);
		const bool bWood = std::string_view(Id) == "fuel", bLate = bWood && Town()->Town.season() != 3;
		if (Red(Days, bWood))
		{
			// People die of this within days: a red tag with a mark on it, and words instead of a number.
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0)
			[
				SNew(SPress).Padding(FMargin(0)).OnPress_Lambda([] { pages::Go(TEXT("sayim")); }).Tip(TextTip(Say(J["name"].str()), Say(Told["goal"].str()).Replace(TEXT("{n}"), *FString::FromInt(R.until))))
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[SNew(SImage).Image(Soft_(12)).ColorAndOpacity_Lambda([] { return FSlateColor(Mix(Rgb(0x9E1F16), Rgb(0xD8412C), .5f + .5f * FMath::Sin(float(FMath::Fmod(FPlatformTime::Seconds(), 1000.)) * 2.6f))); })]
					+ SOverlay::Slot().Padding(6, 3, 16, 3)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()[Icon(TEXT("mal_") + Say(J["good"].str()), 38)]
							+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)[SNew(SOverlay) + SOverlay::Slot()[SNew(SBox).WidthOverride(20).HeightOverride(20)[SNew(SImage).Image(Disc()).ColorAndOpacity(Cream)]] + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Words(TEXT("!"), Bold(18), Rgb(0x9E1F16))]]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(9, 0, 0, 0)[OnWood(Say(J["last"].list[size_t(FMath::Max(0, Left))].str()), Bold(21), Rgb(0xFFF4E2))]
					]
				]
			];
			return;
		}
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SPress).Padding(FMargin(6, 2, 12, 2)).OnPress_Lambda([] { pages::Go(TEXT("sayim")); }).Tip(TextTip(Say(J["name"].str()), Say(Told["goal"].str()).Replace(TEXT("{n}"), *FString::FromInt(R.until))))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(TEXT("mal_") + Say(J["good"].str()), 34)]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(7, 0, 0, 0)[OnWood(bLate && Left < 1 ? Say(J["late"].str()) : Tr(Days >= R.sees ? TEXT("over {0}") : TEXT("{0}"), Counted(Left, Say(J["unit"].str()))), Bold(20), Left < R.until ? Rgb(0xF2A65A) : Cream)]
			]
		];
	};
	Add("fuel", R.fuelNights); Add("food", R.foodDays);
	if (!R.water.empty() && R.waterDays < R.until) Add("water", R.waterDays);
	return Row;
}
static TSharedRef<SWidget> Purse()
{
	UNefesTown* T = Town();
	return SNew(SPlate).Frame(TEXT("levha")).Padding(FMargin(16, 5, 14, 6))
	[
		SNew(SLive).Every(.4f).Sign([T]
		{
			const nefes::Reckoning& R = T->Town.reckoning;
			if (T->Town.winter && !R.fuel.empty()) return Mark(2, int(R.fuelNights), int(R.foodDays), int(R.waterDays), R.until, R.sees, T->Town.season());
			uint32 H = 1; for (int G : MattersNow()) H = Mark(H, G, int(T->Town.store[G])); return H;
		}).Make([T]() -> TSharedRef<SWidget>
		{
			if (T->Town.winter && !T->Town.reckoning.fuel.empty()) return Lasts();
			const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
			for (int G : MattersNow())
			{
				Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SPress).Padding(FMargin(5, 2, 7, 2)).OnPress_Lambda([] { pages::Go(TEXT("ambar")); }).Tip([G]() -> TSharedRef<SWidget> { return GoodTip(G); })
					[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[GoodIcon(G, 34)] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 0, 0)[OnWood(Count(T->Town.store[G]), Bold(20), T->Town.store[G] < 1 ? Rgb(0xE9D6B4, .5f) : Cream)]]
				];
			}
			return Row;
		})
	];
}

static TSharedRef<SWidget> Hearts()
{
	UNefesTown* T = Town();
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	if (T->Town.winter)
	{
		// One word says how the town stands to its Keeper, and it can be asked why.
		const nefes::Json& J = T->Defs.file("count")["trust"];
		auto Word = [T, &J] { const float K = T->Town.trust; return Say(J["words"].list[K > 75 ? 0 : K >= 40 ? 1 : K >= 25 ? 2 : 3].str()); };
		auto Add = [&](const TCHAR* Picture, const nefes::Json& Name, const nefes::Json& Why, TFunction<FString()> Value, TFunction<void()> Then, const FString& Before = FString(), bool bLeads = false, TFunction<bool()> Bad = [] { return false; })
		{
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SPress).Padding(FMargin(4, 2, 12, 2)).Tip(TextTip(Say(Name.str()), Say(Why.str()))).OnPress_Lambda([Then] { Then(); })
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[Icon(Picture, 36)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(Before.IsEmpty() ? 0 : 6, 0, 0, 0)[OnWood(Before, Text(18), Rgb(0xE9D6B4, .85f))]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)[SNew(SLive).Every(.5f).Sign([Value, Bad] { return Mark(Value(), Bad()); }).Make([Value, Bad]() -> TSharedRef<SWidget>
					{
						if (!Bad()) return OnWood(Value(), Bold(20));
						return SNew(SOverlay) + SOverlay::Slot()[SNew(SImage).Image(Soft_(12)).ColorAndOpacity(Rgb(0x9E1F16))] + SOverlay::Slot().Padding(9, 1, 10, 1)[OnWood(Value(), Bold(20), Rgb(0xFFF4E2))];
					})]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(bLeads ? 8 : 0, 0, 0, 2)[OnWood(bLeads ? TEXT("\u203A") : TEXT(""), Bold(24), Gold)]
				]
			];
		};
		Add(TEXT("si_huzur"), J["name"], J["text"], Word, [T, &J] { pages::Why(Say(J["why"].str()), T->Town.why("trust"), FSlateApplication::Get().GetCursorPos()); }, Say(J["short"].str()), false, [T] { return T->Town.trust < 35; });      // below 25 a house packs, above 35 it unpacks (Core/Lives.cpp)
		Add(TEXT("si_insan"), T->Defs.file("count")["people"]["name"], T->Defs.file("count")["people"]["text"], [T] { return FString::FromInt(int32(T->Town.people.size())); }, [] { pages::Go(TEXT("sayim:kisiler")); }, Say(T->Defs.file("count")["people"]["name"].str()), true);
		// Those nobody sends anywhere any more (Core/Work.cpp: appoint), "Too ill to work" on the page. Measured: red from .35 on would be lit 40 of 100 hours in winters where nobody dies, this 26.
		auto Weak = [T] { return int32(std::count_if(T->Town.people.begin(), T->Town.people.end(), [](const nefes::Person& P) { return P.body.strength < .3f; })); };
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[SNew(SLive).Every(.5f).Sign([Weak] { return Mark(Weak()); }).Make([T, Weak]() -> TSharedRef<SWidget>
		{
			if (!Weak()) return SNullWidget::NullWidget;
			const nefes::Json& P = T->Defs.file("count")["people"];
			return SNew(SPress).Padding(FMargin(0)).OnPress_Lambda([] { pages::Go(TEXT("sayim:kisiler")); }).Tip(TextTip(Say(P["name"].str()), Say(P["text"].str())))
			[
				SNew(SOverlay)
				+ SOverlay::Slot()[SNew(SImage).Image(Soft_(12)).ColorAndOpacity(Rgb(0x9E1F16))]
				+ SOverlay::Slot().Padding(6, 1, 12, 1)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Icon(Say(P["ails"].list[0]["icon"].str()), 32)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 0, 0)[OnWood(Say(T->Defs.file("count")["bar"].str()).Replace(TEXT("{n}"), *FString::FromInt(Weak())), Bold(20), Rgb(0xFFF4E2))]
				]
			];
		})];
		return SNew(SPlate).Frame(TEXT("levha")).Padding(FMargin(16, 5, 14, 6))[Row];
	}
	auto Number = [&](const TCHAR* Picture, const FString& Name, const FString& Why, TFunction<int32()> Value)
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SPress).Padding(FMargin(4, 2, 12, 2)).Sound(nullptr).Tip(TextTip(Name, Why))
			[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Icon(Picture, 36)] + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 0, 0)[SNew(SLive).Sign([Value] { return Mark(Value()); }).Make([Value]() -> TSharedRef<SWidget> { return OnWood(FString::FromInt(Value()), Bold(22)); })]]
		];
	};
	Number(TEXT("si_huzur"), TEXT("Calm"), TEXT("The mood of the whole valley. When it rises, work goes faster and more people move in."), [T] { return FMath::RoundToInt(T->Town.calm()); });
	Number(TEXT("si_insan"), TEXT("People"), TEXT("Everyone who lives here. Click one of them to say hello."), [T] { return int32(T->Town.people.size()); });
	for (int32 I = 0; I < 4; ++I)
	{
		const nefes::Folk F = nefes::Folk(I);
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(3, 0)
		[
			SNew(SPress).Grow(.1f).OnPress_Lambda([I] { pages::Go(TEXT("insa:") + FString(UTF8_TO_TCHAR(nefes::FolkIds[I]))); }).Tip([T, I, F]() -> TSharedRef<SWidget>
			{
				// What the next step of the bond will open.
				const nefes::BuildingDef* Next = nullptr;
				for (const nefes::BuildingDef& D : T->Defs.buildings) if (D.folk == F && D.bond > T->Town.bond[I] && D.bond <= 100 && (!Next || D.bond < Next->bond)) Next = &D;
				return SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[Words(Tr(TEXT("{0}, bond {1}"), FolkName(F), int32(T->Town.bond[I])), Title(23))]
					+ SVerticalBox::Slot().AutoHeight()[Lines(Next ? Tr(TEXT("Next at {0}: {1}"), Next->bond, Say(Next->name)) : FString(TEXT("There are no closed doors left between you.")), 320, Text(18), Soft)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)[Lines(TEXT("Grows with granted wishes, gifts, happy homes and every first building of its kind."), 320, Text(17), Soft)]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)[T->Town.chapter < 2 ? SNullWidget::NullWidget : StaticCastSharedRef<SWidget>(Lines(Say(nefes::storyWaits(T->Town, I)), 320, Slant(18)))];
			})
			[
				SNew(SOverlay)
				+ SOverlay::Slot().Padding(7)[Icon(TEXT("halk_") + FString(UTF8_TO_TCHAR(nefes::FolkIds[I])), 44, Folk(F), FolkName(F))]
				+ SOverlay::Slot()[SNew(SGauge).Size(58).Thick(5).Color(Mix(Folk(F), Rgb(0xFFE3AE), .38f)).Value_Lambda([T, I] { return T->Town.bond[I] / 100; })]
			]
		];
	}
	return SNew(SPlate).Frame(TEXT("levha")).Padding(FMargin(16, 5, 14, 6))[Row];
}

/** The notes of those who wish something, one over the other at the edge. */
static TSharedRef<SWidget> Notes()
{
	UNefesTown* T = Town();
	return SNew(SLive).Every(.5f).Sign([T] { uint32 H = 1; for (const nefes::Wish& W : T->Town.wishes) H = Mark(H, W.id, nefes::storyCan(T->Town, W)); return H; }).Make([T]() -> TSharedRef<SWidget>
	{
		const TSharedRef<SVerticalBox> Col = SNew(SVerticalBox).Visibility(EVisibility::SelfHitTestInvisible);
		int32 N = 0;
		for (const nefes::Wish& W : T->Town.wishes)
		{
			if (++N > 6) { Col->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0, 6, 18, 0)[TextButton(FString::Printf(TEXT("+%d"), int32(T->Town.wishes.size()) - 6), FSimpleDelegate::CreateLambda([] { pages::Go(TEXT("istekler")); }), TEXT("fis"), true, 18)]; break; }
			const nefes::Person* P = T->Town.person(W.person);
			const bool bCan = nefes::storyCan(T->Town, W);
			const int32 Id = W.id;
			Col->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0, 5)
			[
				SNew(SPress).Frame(TEXT("fis")).Grow(.08f).Padding(FMargin(12, 8, 26, 8)).OnPress_Lambda([Id] { pages::Go(FString::Printf(TEXT("istekler:%d"), Id)); }).Tip(TextTip(Say(W.title), bCan ? TEXT("You have everything. Go and make somebody's day.") : Say(W.need)))
				[
					SNew(SOverlay)
					+ SOverlay::Slot()[P ? Face(*P, 54) : Icon(W.story ? TEXT("si_odul") : TEXT("si_istek"), 54)]
					+ SOverlay::Slot().Padding(-4)[SNew(SGauge).Size(62).Thick(4).Color(bCan ? Rgb(0x7DB04E) : Gold).Track(FLinearColor::Transparent).Value(bCan || W.story ? 1.f : 0.f)]
					+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(-10, 0, 0, -8)[bCan ? StaticCastSharedRef<SWidget>(SNew(SAppear)[SNew(SOverlay) + SOverlay::Slot()[SNew(SBox).WidthOverride(34).HeightOverride(34)[SNew(SImage).Image(Disc()).ColorAndOpacity(Rgb(0x7DB04E))]] + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Icon(TEXT("si_hediye"), 28)]]) : SNullWidget::NullWidget]
				]
			];
		}
		return Col;
	});
}

// ---------------------------------------------------------------- what to do next
FString pages::Lead;
static FString Step;                                       // the step of the beginning it speaks of
static bool bStep = false;                                 // the advice is a step of the beginning: its button wears a ring
/** The line at the lower edge; when nobody is left, the way back to the page that says so. */
static std::string Advice() { const nefes::Town& T = Town()->Town; return T.ending.day >= 0 ? T.ending.title : nefes::storyNow(T); }
static void Look()
{
	static const TMap<FString, const TCHAR*> Pages = { { TEXT("ev"), TEXT("insa:kor") }, { TEXT("yol"), TEXT("insa:yol") }, { TEXT("is"), TEXT("insa:kor=is") }, { TEXT("zanaat"), TEXT("insa:ortak") }, { TEXT("el"), TEXT("zanaat") }, { TEXT("sokak"), TEXT("yapi:sus") }, { TEXT("birlesim"), TEXT("insa:kor=is") },
		{ TEXT("iskele"), TEXT("insa:ortak") }, { TEXT("konuk"), TEXT("mektup") }, { TEXT("golge"), TEXT("defter:bilesikler") }, { TEXT("sus"), TEXT("insa:kor=sus") }, { TEXT("kalip"), TEXT("yapi:is") }, { TEXT("kalabalik"), TEXT("insa:kor") } };
	const nefes::Town& T = Town()->Town;
	bStep = false; pages::Lead.Empty(); Step.Empty();
	if (T.ending.day >= 0) { pages::Lead = TEXT("ende"); return; }
	if (T.winter) { pages::Lead = Say(nefes::storyAdvice(T).open); bStep = !pages::Lead.IsEmpty(); return; }
	const std::string S = Advice();
	if (S.empty()) return;
	if (const nefes::Lesson L = nefes::storyLesson(T); L.stage) { bStep = true; pages::Lead = L.stage == 3 ? TEXT("cagri:") + Say(T.defs->callings[L.calling].id) : FString(TEXT("gel")); return; }
	for (const nefes::Json& J : T.defs->file("story")["steps"].list)
		if (J["text"].str() == S) { if (const TCHAR* const* P = Pages.Find(Say(J["key"].str()))) pages::Lead = *P, Step = Say(J["key"].str()), bStep = true; return; }
	for (const nefes::Wish& W : T.wishes) if (nefes::storyCan(T, W) && S.find(W.title) != std::string::npos) { bStep = true; pages::Lead = FString::Printf(TEXT("istekler:%d"), W.id); return; }
	pages::Lead = !T.festival.empty() ? TEXT("ocak") : T.visitor.here ? TEXT("takas") : TEXT("defter:bilesikler");
}
static void Follow()
{
	UNefesTown* T = Town();
	if (pages::Lead == TEXT("gel")) { pages::Come(); return; }
	if (pages::Lead.StartsWith(TEXT("cagri:"))) pages::See(T->Town.land.hearthX + 2.5f, T->Town.land.hearthY + 2.5f);      // everything the first ones need is around the hearth
	if (pages::Lead == TEXT("ocak")) { pages::See(T->Town.land.hearthX + 2.5f, T->Town.land.hearthY + 2.5f); return; }      // the feast is around the hearth
	if (Step == TEXT("birlesim")) pages::See(47, 71);         // both are done at the shore: the drawer alone would not say where that is
	if (Step == TEXT("iskele")) pages::See(38, 84);
	if (!pages::Lead.StartsWith(TEXT("yapi:"))) { if (!pages::Lead.IsEmpty()) pages::Go(pages::Lead); return; }
	const bool bShow = pages::Lead.EndsWith(TEXT("sus"));
	// A pattern wants somebody who can make such a thing.
	if (!bShow)
		for (const nefes::Building& B : T->Town.buildings)
			for (const nefes::Item& I : T->Town.items)
				if (const std::vector<int>& By = T->Craft.blueprints[I.blueprint].makers; B.built >= 1 && B.pattern < 0 && I.person < 0 && std::find(By.begin(), By.end(), B.def) != By.end()) { pages::See(B.x + .5f, B.y + .5f); T->PickedPerson = -1; T->PickedBuilding = B.id; return; }
	for (const nefes::Building& B : T->Town.buildings)
		if (const nefes::BuildingDef& D = T->Town.def(B); B.built >= 1 && D.kind == (bShow ? "sus" : "is") && (bShow ? B.show : B.pattern) < 0) { pages::See(B.x + .5f, B.y + .5f); T->PickedPerson = -1; T->PickedBuilding = B.id; return; }
	pages::Go(bShow ? TEXT("insa:kor=sus") : TEXT("insa:kor=is"));
}
static TAttribute<bool> Ring(const TCHAR* Page) { return TAttribute<bool>::CreateLambda([Page] { return bStep && pages::Lead.StartsWith(Page); }); }

/** The row of the winter: every button with its name under it. What one needs all the time is large and stands first. */
static TSharedRef<SWidget> Row()
{
	UNefesTown* T = Town();
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox).Visibility(EVisibility::SelfHitTestInvisible);
	auto Button = [](const FString& Picture, const FString& Name, const FString& Key, const FString& Why, const FString& Page, float Size, TAttribute<bool> Chosen) -> TSharedRef<SWidget>
	{
		FSlateFontInfo F = Bold(Size > 80 ? 19 : 16);
		F.OutlineSettings = FFontOutlineSettings(2, Rgb(0x2A170C, .88f));
		return SNew(SBox).MinDesiredWidth(Size + 22).Visibility(EVisibility::SelfHitTestInvisible)
		[
			SNew(SVerticalBox).Visibility(EVisibility::SelfHitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[RoundButton(Picture, Size, FSimpleDelegate::CreateLambda([Page] { pages::Go(Page); }), TextTip(Key.IsEmpty() ? Name : Name + TEXT(" (") + Key + TEXT(")"), Why), Chosen)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(4, 1, 4, 0)[Words(Name, F, Cream)]
		];
	};
	auto Add = [&](const TCHAR* Picture, const FString& Name, const TCHAR* Key, const FString& Why, const TCHAR* Page, float Size, TAttribute<bool> Chosen) { Row->AddSlot().AutoWidth().VAlign(VAlign_Bottom)[Button(Picture, Name, Key, Why, Page, Size, Chosen)]; };
	auto Leads = [](bool bLand) { return TAttribute<bool>::CreateLambda([bLand] { return bStep && pages::Lead.StartsWith(TEXT("insa")) && bLand == pages::Lead.StartsWith(TEXT("insa:yard=")); }); };
	const nefes::Json& People = T->Defs.file("count")["people"];
	Add(TEXT("si_insa"), TEXT("Build"), TEXT("B"), TEXT("Homes, workplaces and paths."), TEXT("insa"), 92, Leads(false));
	Add(TEXT("kalip_orak"), Say(T->Defs.file("yards")["land"].str()), TEXT("L"), TEXT("Fields, woods and yards. Draw where people shall work."), TEXT("insa:land"), 92, Leads(true));
	Add(TEXT("si_insan"), Say(People["name"].str()), TEXT("P"), Say(People["text"].str()), TEXT("sayim:kisiler"), 92, TAttribute<bool>::CreateLambda([] { return bStep && pages::Lead == TEXT("sayim:kisiler"); }));
	Row->AddSlot().AutoWidth()[SNew(SBox).WidthOverride(22)];
	Add(TEXT("si_zanaat"), TEXT("Workshop"), TEXT("C"), TEXT("Pick something up and see what it turns into."), TEXT("zanaat"), 70, Ring(TEXT("zanaat")));
	Row->AddSlot().AutoWidth().VAlign(VAlign_Bottom)[SNew(SLive).Every(.5f).Sign([T] { return nefes::storyLesson(T->Town).stage || Algo::AnyOf(T->Town.callings, [](const nefes::Known& K) { return K.known; }) ? 1 : 2; }).Make([T, Button]() -> TSharedRef<SWidget>
	{
		if (!nefes::storyLesson(T->Town).stage && Algo::NoneOf(T->Town.callings, [](const nefes::Known& K) { return K.known; })) return SNullWidget::NullWidget;
		return SNew(SAppear)[Button(TEXT("cagri"), TEXT("Call"), TEXT("V"), TEXT("Fire, water, stone and wind come along if you ask."), TEXT("cagri"), 70, Ring(TEXT("cagri")))];
	})];
	Add(TEXT("si_defter"), TEXT("Notebook"), TEXT("J"), TEXT("Everything you've found, and the shadows of what you haven't."), TEXT("defter"), 70, Ring(TEXT("defter")));
	Add(TEXT("si_zaman"), Say(T->Defs.file("count")["name"].str()), TEXT(""), TEXT("How long the wood and the food will last."), TEXT("sayim"), 70, TAttribute<bool>::CreateLambda([] { return bStep && pages::Lead.StartsWith(TEXT("sayim")) && pages::Lead != TEXT("sayim:kisiler"); }));
	Add(TEXT("si_ambar"), TEXT("Storehouse"), TEXT(""), TEXT("What we have and what we're out of."), TEXT("ambar"), 70, Ring(TEXT("ambar")));
	Row->AddSlot().AutoWidth().VAlign(VAlign_Bottom)[SNew(SLive).Every(.5f).Sign([T] { return Mark(T->Town.letters.size(), T->Town.visitor.here); }).Make([T, Button]() -> TSharedRef<SWidget>
	{
		// Only there when there is something to read or somebody to meet.
		const TSharedRef<SHorizontalBox> R = SNew(SHorizontalBox).Visibility(EVisibility::SelfHitTestInvisible);
		if (!T->Town.letters.empty()) R->AddSlot().AutoWidth()[Button(TEXT("si_mektup"), TEXT("Letters"), FString(), Say(T->Town.letters.back().title), TEXT("mektup"), 70, Ring(TEXT("mektup")))];
		if (T->Town.visitor.here) R->AddSlot().AutoWidth()[SNew(SAppear)[Button(TEXT("si_takas"), TEXT("Guest"), FString(), TEXT("A guest, with things to trade."), TEXT("takas"), 70, Ring(TEXT("takas")))]];
		return R;
	})];
	return Row;
}
static TSharedRef<SWidget> Dock()
{
	UNefesTown* T = Town();
	if (T->Town.winter) return Row();
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox).Visibility(EVisibility::SelfHitTestInvisible);
	auto Add = [&](const TCHAR* Picture, const TCHAR* Name, const TCHAR* Why, const TCHAR* Page, float Size = 84) { Row->AddSlot().AutoWidth().VAlign(VAlign_Bottom).Padding(8, 0)[RoundButton(Picture, Size, FSimpleDelegate::CreateLambda([Page] { pages::Go(Page); }), TextTip(Name, Why), Ring(Page))]; };
	Add(TEXT("si_insa"), TEXT("Build (B)"), TEXT("Homes, workplaces, paths and pretty corners."), TEXT("insa"));
	Add(TEXT("si_zanaat"), TEXT("Workshop (C)"), TEXT("Pick something up and see what it turns into."), TEXT("zanaat"), 104);
	// Not there before the first elder has written: it comes as something new.
	Row->AddSlot().AutoWidth().VAlign(VAlign_Bottom)[SNew(SLive).Every(.5f).Sign([T] { return nefes::storyLesson(T->Town).stage || Algo::AnyOf(T->Town.callings, [](const nefes::Known& K) { return K.known; }) ? 1 : 2; }).Make([T]() -> TSharedRef<SWidget>
	{
		if (!nefes::storyLesson(T->Town).stage && Algo::NoneOf(T->Town.callings, [](const nefes::Known& K) { return K.known; })) return SNullWidget::NullWidget;
		return SNew(SAppear)[SNew(SBox).Padding(8, 0)[RoundButton(TEXT("cagri"), 84, FSimpleDelegate::CreateLambda([] { pages::Go(TEXT("cagri")); }), TextTip(TEXT("Call (V)"), TEXT("Fire, water, stone and wind come along if you ask.")), Ring(TEXT("cagri")))]];
	})];
	Add(TEXT("si_defter"), TEXT("Notebook (J)"), TEXT("Everything you've found, and the shadows of what you haven't."), TEXT("defter"));
	Add(TEXT("si_istek"), TEXT("Wishes (K)"), TEXT("Who is hoping for what?"), TEXT("istekler"));
	Add(TEXT("si_ambar"), TEXT("Storehouse"), TEXT("What we have and what we're out of."), TEXT("ambar"));
	Row->AddSlot().AutoWidth().VAlign(VAlign_Bottom).Padding(8, 0)[SNew(SLive).Every(.5f).Sign([T] { return Mark(T->Town.letters.size(), T->Town.visitor.here); }).Make([T]() -> TSharedRef<SWidget>
	{
		// Only there when there is something to read or somebody to meet.
		const TSharedRef<SHorizontalBox> R = SNew(SHorizontalBox).Visibility(EVisibility::SelfHitTestInvisible);
		if (!T->Town.letters.empty()) R->AddSlot().AutoWidth().Padding(0, 0, 8, 0)[RoundButton(TEXT("si_mektup"), 70, FSimpleDelegate::CreateLambda([] { pages::Go(TEXT("mektup")); }), TextTip(TEXT("Letters"), Say(T->Town.letters.back().title)), Ring(TEXT("mektup")))];
		if (T->Town.visitor.here) R->AddSlot().AutoWidth().Padding(8, 0)[SNew(SAppear)[RoundButton(TEXT("si_takas"), 70, FSimpleDelegate::CreateLambda([] { pages::Go(TEXT("takas")); }), TextTip(Say(T->Town.visitor.name), TEXT("A guest, with things to trade.")))]];
		return R;
	})];
	return Row;
}

/** Something the bar shows in red. */
static bool Alarm()
{
	const nefes::Town& T = Town()->Town;
	const nefes::Reckoning& R = T.reckoning;
	return T.winter && T.ending.day < 0 && !R.fuel.empty() && (Red(R.foodDays, false) || Red(R.fuelNights, true) || (!R.water.empty() && R.waterDays < R.until && Red(R.waterDays, false)));
}
/** One slip of paper that says what happened. */
class SSlips : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSlips) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&)
	{
		SetVisibility(EVisibility::SelfHitTestInvisible); SetCanTick(true); Now = SharedThis(this);
		ChildSlot[SNew(SVerticalBox).Visibility(EVisibility::SelfHitTestInvisible) + SVerticalBox::Slot().AutoHeight()[SAssignNew(Col, SVerticalBox).Visibility(EVisibility::SelfHitTestInvisible)] + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(TAttribute<FMargin>::CreateLambda([] { return FMargin(0, Read() ? 0 : 60, 0, 0); }))[SAssignNew(Head, SBox)]];
	}
	void Add(const nefes::Notice& N)
	{
		using E = nefes::Notice;
		if (N.kind == E::Season || N.kind == E::Festival || N.kind == E::Source || N.kind == E::Called || (N.kind == E::Say && !Calling(N).IsEmpty())) Banner(N);      // an elder who shows a calling, and who has just seen it done
		else if (N.kind == E::Refused) { for (FOne& O : All) if (O.bNo) O.Left = 0; Show(N); }
		else if (N.kind == E::Made && pages::Open == TEXT("zanaat")) return;                 // it had its small feast
		else if (N.kind == E::Discovery && pages::Open == TEXT("zanaat")) { FString Name = Say(N.title); Name.RemoveFromStart(Tr(TEXT("New trait: {0}"), FString())); Noted.Add(Name); }      // seen there; one line about it in the valley will do
		else
		{
			// What opens while such a slip still waits goes on the same slip.
			if (N.kind == E::Unlock) if (nefes::Notice* W = Waiting.FindByPredicate([](const nefes::Notice& O) { return O.kind == E::Unlock; }))
			{
				TArray<FString> All_ = Opened(*W);
				All_.Append(Opened(N));
				W->title = nefes::tr("{0} new things to make", All_.Num());
				W->text = TCHAR_TO_UTF8(*(Listed(All_, TEXT("and")) + TEXT(".")));
				return;
			}
			// Whoever has just got what he wished for is heard at once.
			if (N.kind == E::WishDone) { Waiting.Insert(FWait{ N, Town()->Town.day }, 0); Pause = 0; return; }
			// That a house is finished one sees; what somebody says about it comes first.
			auto House = [](const nefes::Notice& W) { return W.kind == E::Built; };
			if (House(N)) Waiting.RemoveAll(House);
			Waiting.Insert(FWait{ N, Town()->Town.day }, Waiting.Num() - (!House(N) && Waiting.Num() && House(Waiting.Last())));
			if (Waiting.Num() > 6) Waiting.RemoveAt(0);
		}
	}
	/** Another valley: what happened in the last one is not news there. */
	void Forget() { Waiting.Reset(); Late.Reset(); Noted.Reset(); for (FOne& O : All) O.Left = 0; if (HeadLeft > 0 && !HeadGoes) HeadLeft = .01f; }
	virtual void Tick(const FGeometry&, const double, const float Dt) override
	{
		const int32 Passing = int32(Algo::CountIf(All, [](const FOne& O) { return !O.bStays; }));
		if (!Passing && HeadLeft <= 0) ChildSlot.SetVerticalAlignment(Read() ? VAlign_Bottom : VAlign_Top);      // the last slip leaves from where it stood
		const bool bNobody = pages::Open == TEXT("baslik") || Town()->Town.ending.day >= 0, bAlarm = Alarm();      // where nobody is, nobody tells anything
		if (Read() && HeadLeft > 0 && !HeadGoes) { if (HeadLeft > 2) Late = Head_; HeadLeft = Dt; }      // whoever opened a page before reading it sees it again afterwards
		if (Late && !Read()) { const nefes::Notice N = *Late; Late.Reset(); Banner(N); }
		if (bNobody) { Waiting.Reset(); Late.Reset(); if (HeadLeft > 0 && !HeadGoes) HeadLeft = Dt; }
		if (Noted.Num() && pages::Open != TEXT("zanaat"))
		{
			nefes::Notice N; N.kind = nefes::Notice::Discovery; N.title = "New in the notebook";
			const int32 More = Noted.Num() > 5 ? Noted.Num() - 4 : 0;
			if (More) { Noted.SetNum(4); Noted.Add(Tr(TEXT("{0} more"), More)); }
			N.text = TCHAR_TO_UTF8(*Listed(Noted, TEXT("and")));
			Noted.Reset(); Add(N);
		}
		if (pages::Open == TEXT("mektup")) Waiting.RemoveAll([](const nefes::Notice& N) { return N.kind == nefes::Notice::Letter; });      // it is being read
		for (int32 I = All.Num() - 1; I >= 0; --I)
		{
			FOne& O = All[I];
			// While a page is open only an answer to what is pressed on it is shown, and below it, so that it covers nothing there.
			if (O.bStays) { if (O.Left <= 0 && !O.bGoes) O.bGoes = true, O.W->Leave(); else if (!O.bGoes) O.W->SetVisibility(bNobody || Read() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible); }
			else if ((!O.bNo && (bNobody || Read())) || (O.bNo && Read() != O.bRead) || (bAlarm && O.bQuiet)) O.Left = 0;
			if (!O.bStays && (!O.W->IsHovered() || O.Left <= 0) && (O.Left -= Dt) <= 0 && !O.bGoes) O.bGoes = true, O.W->Leave();
			if (O.W->Gone()) { Col->RemoveSlot(O.W.ToSharedRef()); All.RemoveAt(I); }
		}
		// Letters and wishes lie in their own place as well: half a day later they are no news any more.
		Waiting.RemoveAll([](const FWait& W) { return (W.kind == nefes::Notice::Letter || W.kind == nefes::Notice::WishNew) && Town()->Town.day - W.Day > .5; });
		// While the bar is red only the town itself speaks in the middle.
		const int32 Next = bAlarm ? Waiting.IndexOfByPredicate([](const FWait& W) { return !Quiet(W.kind); }) : Waiting.Num() ? 0 : INDEX_NONE;
		if (Next != INDEX_NONE && Passing < (Waiting.Num() > 3 ? 2 : 1) && !Read() && (Pause -= Dt) <= 0) { Show(Waiting[Next]); Waiting.RemoveAt(Next); Pause = 1.2f; }
		if (HeadLeft > 0 && (HeadLeft -= Dt) <= 0) { if (HeadGoes) Head->SetContent(SNullWidget::NullWidget), HeadW.Reset(); else HeadGoes = true, HeadLeft = .5f, HeadW->Leave(); }
	}
	static TWeakPtr<SSlips> Now;
private:
	/** What a notice opens: "New building: Kiln", or "New buildings: Kiln, Mine. New technique: Dry.", or what was put together from such. */
	static TArray<FString> Opened(const nefes::Notice& N)
	{
		FString One, S = Say(N.title);
		TArray<FString> Parts, All;
		if (!S.Split(TEXT(": "), nullptr, &One)) One = Say(N.text).Replace(*Tr(TEXT(" and ")), TEXT(", "));
		One.ParseIntoArray(Parts, TEXT(". "));
		for (FString& P : Parts) { P.RemoveFromEnd(TEXT(".")); P.Split(TEXT(": "), nullptr, &P); TArray<FString> Names; P.ParseIntoArray(Names, TEXT(", ")); All.Append(Names); }
		return All;
	}
	static bool Read() { return Town()->bPaused || pages::Open == TEXT("ambar") || pages::Choosing(); }
	static bool Quiet(nefes::Notice::Kind K) { return K != nefes::Notice::Say && K != nefes::Notice::Refused && K != nefes::Notice::Removed; }
	struct FWait : nefes::Notice { double Day = 0; };      // Town::day when it came
	struct FOne { TSharedPtr<SAppear> W; float Left = 0; bool bNo = false, bGoes = false, bQuiet = false, bRead = false, bStays = false; };
public:
	void Show(const nefes::Notice& N, bool bStays = false)
	{
		using E = nefes::Notice;
		static const TCHAR* const Pictures[] = { TEXT("si_insa"), TEXT("si_kaldir"), TEXT("si_zanaat"), TEXT("si_insan"), TEXT("si_huzur"), TEXT("si_istek"), TEXT("si_odul"), TEXT("si_mektup"), TEXT("si_ara"), TEXT("si_kilit"), TEXT("si_yaz"), TEXT("si_can"), TEXT("si_seyir"), TEXT("si_odul"), TEXT("si_huzur"), TEXT("si_levha"), TEXT("cagri"), TEXT("si_seyir"), TEXT("tomar") };
		static_assert(UE_ARRAY_COUNT(Pictures) == E::Scroll + 1);
		UNefesTown* T = Town();
		const nefes::Person* P = T->Town.person(N.person);
		const bool bNo = N.kind == E::Refused && !bStays;
		FString Own;                                           // an old neighbor shows its face
		if (N.kind == E::OldOne) for (int32 F = 0; F < 4; ++F) if (T->Defs.file("lessons")["old"][nefes::FolkIds[F]]["name"].str() == N.title) Own = FString(TEXT("yuz_")) + UTF8_TO_TCHAR(nefes::FolkIds[F]) + TEXT("_eski");
		FString Body = Say(N.text);
		const std::vector<nefes::Amount> Goods = TakeGoods(Body);
		Body.ReplaceInline(TEXT("\n\n"), TEXT("\n"));
		if (N.kind == E::Letter || N.kind == E::WishNew)
		{
			// Only how it begins; the rest is read where it lies.
			for (int32 I = 0; I + 1 < Body.Len(); ++I) if (FCString::Strchr(TEXT(".!?"), Body[I]) && FChar::IsWhitespace(Body[I + 1])) { Body = Body.Left(I + 1); break; }
		}
		if (int32 Cut; Body.Len() > (N.kind == E::OldOne ? 260 : 180)) { Body = Body.Left(170); if (Body.FindLastChar(TEXT(' '), Cut)) Body = Body.Left(Cut); Body += TEXT("…"); }
		const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
		if (!N.title.empty() && !bNo) V->AddSlot().AutoHeight()[Words(N.kind == E::Built ? Tr(TEXT("Finished: {0}"), Say(N.title)) : Say(N.title), Title(22))];
		if (!N.text.empty()) V->AddSlot().AutoHeight()[Lines(Body, 400, Text(18), N.title.empty() || bNo ? Ink : Soft)];
		if (N.kind == E::WishNew) for (const nefes::Wish& W : T->Town.wishes) if (W.title == N.title && !W.need.empty()) V->AddSlot().AutoHeight()[Lines(Say(W.need), 400, Bold(17))];
		if (!Goods.empty()) V->AddSlot().AutoHeight().Padding(0, 5, 0, 0)[Amounts(Goods, 28)];
		const float X = N.x, Y = N.y;
		const E::Kind Kind = N.kind;
		const bool bPattern = Say(N.title).StartsWith(Tr(TEXT("New blueprint: {0}"), FString()));
		if (bStays) V->AddSlot().AutoHeight().Padding(0, 4, 0, 0)[Lines(TEXT("Click here once you've read it."), 400, Slant(17), Soft)];
		FOne O;
		O.bStays = bStays; O.bNo = bNo; O.bRead = Read(); O.bQuiet = Quiet(N.kind); O.Left = (bNo ? 2.f : 5.5f) + Body.Len() * .03f;
		Col->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4)
		[
			SAssignNew(O.W, SAppear).From(FVector2f(0, -26))
			[
				SNew(SPress).Frame(TEXT("fis")).Grow(.02f).Padding(FMargin(18, 9, 26, 10)).OnPress_Lambda([this, bStays, X, Y, Kind, bPattern] { if (bStays) { for (FOne& One : All) if (One.bStays) One.Left = 0; } else if (Kind == E::Letter || Kind == E::Scroll) pages::Go(TEXT("mektup")); else if (Kind == E::WishNew) pages::Go(TEXT("istekler")); else if (Kind == E::Visitor) pages::Go(TEXT("takas")); else if (Kind == E::Discovery && X < 0) pages::Go(TEXT("defter")); else if (Kind == E::Unlock) pages::Go(bPattern ? TEXT("defter:kaliplar") : TEXT("insa")); else if (X >= 0) pages::See(X, Y); })
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[P ? Face(*P, 46) : Icon(Own.IsEmpty() ? FString(Pictures[N.kind]) : Own, bNo ? 30 : Own.IsEmpty() ? 42 : 64)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)[V]
				]
			]
		];
		All.Add(MoveTemp(O));
	}
private:
	/** The picture of the calling a notice speaks of, by its name or by the title of its lesson. */
	static FString Calling(const nefes::Notice& N)
	{
		for (const nefes::CallingDef& D : Town()->Defs.callings) if (D.name == N.title || Town()->Defs.file("lessons")["lessons"][D.id]["title"].str() == N.title) return TEXT("cagri_") + Say(D.id);
		return {};
	}
	/** A new season, a feast, a source that wakes: large letters over the valley, for a breath. */
	void Banner(const nefes::Notice& N)
	{
		if (Read()) { Late = N; return; }                    // it waits until the page is closed
		Head_ = N;
		auto Big = [](const FString& S, const FSlateFontInfo& F) { const TSharedRef<STextBlock> T = Words(S, F, Cream); T->SetShadowOffset(FVector2D(0, 3)); T->SetShadowColorAndOpacity(Rgb(0x1A0E07, .75f)); T->SetJustification(ETextJustify::Center); return T; };
		HeadLeft = 5.5f + FMath::Max(0.f, N.text.size() - 60.f) * .035f; HeadGoes = false;
		FString Icon_ = TEXT("si_can");
		if (N.kind == nefes::Notice::Season) Icon_ = SeasonIcon[Town()->Town.season()];
		if (N.kind == nefes::Notice::Called) Icon_ = TEXT("si_huzur");
		if (const FString C = Calling(N); !C.IsEmpty()) Icon_ = C;
		const nefes::Person* P = Town()->Town.person(N.person);
		const TSharedRef<STextBlock> Under = Lines(P ? TEXT("“") + Say(N.text) + TEXT("”") : Say(N.text), 980, P ? Slant(26) : Text(26), Cream);
		Under->SetJustification(ETextJustify::Center); Under->SetShadowOffset(FVector2D(0, 2)); Under->SetShadowColorAndOpacity(Rgb(0x1A0E07, .75f));
		Head->SetContent(SAssignNew(HeadW, SAppear).From(FVector2f(0, 30))
		[
			SNew(SVerticalBox).Visibility(EVisibility::HitTestInvisible)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth()[Icon(Icon_, 84, Copper, Say(N.title))] + SHorizontalBox::Slot().AutoWidth().Padding(P ? 10 : 0, 0, 0, 0)[P ? Face(*P, 84) : SNullWidget::NullWidget]]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Big(Say(N.title), Title(74))]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[SNew(SOverlay) + SOverlay::Slot()[SNew(SImage).Image(Soft_(12)).ColorAndOpacity(Rgb(0x1A0E07, .6f))] + SOverlay::Slot().Padding(22, 5, 22, 8)[Under]]
		]);
	}
	TSharedPtr<SVerticalBox> Col;
	TSharedPtr<SBox> Head;
	TSharedPtr<SAppear> HeadW;
	TArray<FOne> All;
	TArray<FWait> Waiting;
	TArray<FString> Noted;                                 // what was found at the bench
	TOptional<nefes::Notice> Late;                         // large letters that wait behind an open page
	nefes::Notice Head_;                                   // those that stand there now
	float Pause = 0, HeadLeft = 0;
	bool HeadGoes = false;
};
TWeakPtr<SSlips> SSlips::Now;

TSharedRef<SWidget> pages::Slips() { return SNew(SBox).HAlign(HAlign_Center).Padding(0, 88, 0, 2).Visibility(EVisibility::SelfHitTestInvisible)[SNew(SSlips)]; }
void pages::Slip(const nefes::Notice& N, bool bStays) { if (const TSharedPtr<SSlips> S = SSlips::Now.Pin()) { if (bStays) S->Show(N, true); else S->Add(N); } }
void pages::ForgetSlips() { if (const TSharedPtr<SSlips> S = SSlips::Now.Pin()) S->Forget(); }
void pages::Go(const FString& Page) { Town()->Page.Broadcast(Page); }
bool pages::Do(const std::string& Why, const TCHAR* Noise)
{
	if (Why.empty()) { if (Noise) Sound(Noise); return true; }
	nefes::Notice N;
	N.kind = nefes::Notice::Refused; N.text = Why;
	Town()->Noticed.Broadcast(N);
	return false;
}
void pages::See(float X, float Y)
{
	if (const APlayerController* C = Town()->GetWorld()->GetFirstPlayerController())
		if (ANefesCamera* Eye = Cast<ANefesCamera>(C->GetPawn())) { Eye->Goal = FVector2f(X, Y); Eye->FarGoal = FMath::Min(Eye->FarGoal, 55.f); Town()->Follow = -1; }
}

/** The name over the house or the person the mouse points at. */
class SOver : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOver) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); SetCanTick(true); }
	virtual void Tick(const FGeometry&, const double, const float Dt) override
	{
		UNefesTown* T = Town();
		const int32 P = T->OverPerson, B = P >= 0 ? -1 : T->OverBuilding;
		const bool bNew = P != Person || B != House;
		if (bNew) { Person = P; House = B; Wait = P >= 0 || B >= 0 ? .12f : 0; Told.Empty(); ChildSlot[SNullWidget::NullWidget]; }
		const APlayerController* C = T->GetWorld()->GetFirstPlayerController();
		if ((P < 0 && B < 0) || !C) return;
		FVector Top;
		if (const nefes::Person* Q = T->Town.person(P)) Top = T->OnGround(Q->x, Q->y) + FVector(0, 0, Q->look == 2 ? 140 : 210);
		else if (const nefes::Building* H = T->Town.building(B))
		{
			const nefes::BuildingDef& D = T->Town.def(*H);
			Top = T->OnGround(H->x + nefes::Town::width(D, H->turn) / 2.f, H->y + nefes::Town::depth(D, H->turn) / 2.f) + FVector(0, 0, NefesMesh::High(D) * 100);
		}
		else return;
		FVector2D On;
		int32 W = 1, High = 1;
		C->GetViewportSize(W, High);
		if (C->ProjectWorldLocationToScreen(Top, On)) At = FVector2f(On / FVector2D(W, High));
		if (Wait > 0 && (Wait -= Dt) <= 0) ChildSlot[SNew(SAppear).From(FVector2f(0, 8))[SNew(SPlate).Frame(TEXT("fis")).Solid(false).Padding(FMargin(16, 6, 16, 8))[SAssignNew(Box, SBox)]]];
		if (FString Name, Line; Wait <= 0 && Box) if (Tell(Name, Line); Name + Line != Told) { Told = Name + Line; Box->SetContent(Label(Name, Line)); }
		Invalidate(EInvalidateWidgetReason::Layout);
	}
	virtual void OnArrangeChildren(const FGeometry& G, FArrangedChildren& Out) const override
	{
		const TSharedRef<SWidget> C = ChildSlot.GetWidget();
		if (C == SNullWidget::NullWidget) return;
		const FVector2f Room = G.GetLocalSize(), Size = C->GetDesiredSize();
		Out.AddWidget(G.MakeChild(C, Size, FSlateLayoutTransform(FVector2f(FMath::Clamp(At.X * Room.X - Size.X / 2, 8.f, FMath::Max(8.f, Room.X - Size.X - 8)), FMath::Clamp(At.Y * Room.Y - Size.Y - 6, 100.f, FMath::Max(100.f, Room.Y - Size.Y - 130))))));
	}
private:
	void Tell(FString& Name, FString& Line) const
	{
		const nefes::Town& T = Town()->Town;
		if (const nefes::Person* P = T.person(Person)) { Name = Say(P->name); Line = Say(P->nature); }
		else if (const nefes::Building* B = T.building(House))
		{
			const nefes::BuildingDef& D = T.def(*B);
			Name = Say(D.name);
			Line = B->built < 1 ? FString(TEXT("being built")) : !B->says.empty() ? Say(B->says) : D.homes ? Many(int32(B->people.size()), TEXT("person lives here"), TEXT("people live here")) : FString();
		}
	}
	static TSharedRef<SWidget> Label(const FString& Name, const FString& Line)
	{
		const TSharedRef<SVerticalBox> V = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Words(Name, look::Title(22))];
		if (!Line.IsEmpty()) V->AddSlot().AutoHeight().HAlign(HAlign_Center)[Lines(Line, 300, Text(16), Soft)];
		return V;
	}
	int32 Person = -1, House = -1;
	float Wait = 0;
	FString Told;
	TSharedPtr<SBox> Box;
	FVector2f At = FVector2f(.5f, .5f);
};
/** What the colours of the breath view mean, and what blows where the mouse is. */
static TSharedRef<SWidget> Winds()
{
	UNefesTown* T = Town();
	return SNew(SLive).Every(.05f).Sign([T] { return !T->bBreathView ? 0 : Mark(1, T->Under.X, T->Under.Y); }).Make([T]() -> TSharedRef<SWidget>
	{
		if (!T->bBreathView) return SNullWidget::NullWidget;
		const nefes::Breath B = T->Under.X >= 0 ? T->Town.breath[nefes::Land::at(T->Under.X, T->Under.Y)] : nefes::Breath{};
		const nefes::Union U = nefes::unionOf(B);
		const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
		for (int32 I = 0; I < 4; ++I)
		{
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[Icon(ElementIcon[I], 34)];
			Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(5, 0, 18, 0)[SNew(SBox).MinDesiredWidth(20)[OnWood(FString::FromInt(FMath::FloorToInt(B[I])), Bold(21), B[I] >= 1 ? Cream : Rgb(0xE9D6B4, .5f))]];
		}
		return SNew(SPlate).Frame(TEXT("levha")).Padding(FMargin(20, 9, 20, 11))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Row]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[OnWood(U == nefes::Union::None ? FString(TEXT("Two breaths meet where both of them reach 2.")) : FString(UnionName(U)) + TEXT(". ") + UnionWhy(U), Text(17), U == nefes::Union::None ? Rgb(0xE9D6B4, .7f) : Mix(Union(U), Cream, .5f))]
		];
	});
}
/** Built anew when the other of the two games begins: the calm one or the new one. Where nobody is left there is nothing to count, to trust or to build. */
static TSharedRef<SWidget> EitherGame(TSharedRef<SWidget> (*Make)()) { return SNew(SLive).Every(.5f).Sign([] { const nefes::Town& T = Town()->Town; return T.ending.day >= 0 ? 3u : T.winter ? 1u : 2u; }).Make([Make] { return Town()->Town.ending.day >= 0 ? SNullWidget::NullWidget : Make(); }); }
TSharedRef<SWidget> pages::Bar()
{
	UNefesTown* T = Town();
	return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot()[SNew(SOver)]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(20, 16)[Time()]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24, 166)[Winds()]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 22)[EitherGame(&Purse)]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(20, 20)[EitherGame(&Hearts)]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 118, -14, 0)[SNew(SBox).Visibility_Lambda([] { return pages::Open == TEXT("istekler") ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })[SNew(SVerticalBox).Visibility(EVisibility::SelfHitTestInvisible) + SVerticalBox::Slot().AutoHeight()[pages::Requests()] + SVerticalBox::Slot().AutoHeight()[Notes()]]]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 18)
		[
			// The drawer lies where the dock is.
			SNew(SVerticalBox).Visibility_Lambda([] { return pages::Open == TEXT("insa") ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 14)
			[
				SNew(SBox).Visibility_Lambda([] { return pages::Open.IsEmpty() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
				[
					SNew(SLive).Every(.5f).Sign([T] { Look(); return Mark(Advice()); }).Make([T]() -> TSharedRef<SWidget>
					{
						// Press the advice and it shows where that is done. It is so wide that it ends beside an open card.
						const std::string S = Advice();
						if (S.empty()) return SNullWidget::NullWidget;
						const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Lines(Say(S), 780, Slant(20))];
						if (!pages::Lead.IsEmpty()) Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 0, 4)[Words(TEXT("›"), look::Title(30), Copper)];
						return SNew(SAppear).From(FVector2f(0, 14))[SNew(SPress).Frame(TEXT("fis")).Grow(.015f).Sound(TEXT("sec")).On(!pages::Lead.IsEmpty()).Padding(FMargin(26, 9, 22, 11)).OnPress_Static(&Follow)[Row]];
					})
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[EitherGame(&Dock)]
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(22, 20)
		[
			SNew(SHorizontalBox).Visibility_Lambda([] { return pages::Open == TEXT("insa") ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible; })
			+ SHorizontalBox::Slot().AutoWidth().Padding(6, 0)[RoundButton(TEXT("si_seyir"), 60, FSimpleDelegate::CreateLambda([T] { T->bPhoto = true; }), TextTip(TEXT("Photo mode (F)"), TEXT("The buttons go, the valley stays. Get yourself a coffee.")))]
			+ SHorizontalBox::Slot().AutoWidth().Padding(6, 0)[RoundButton(TEXT("si_ayar"), 60, FSimpleDelegate::CreateLambda([] { pages::Go(TEXT("mola")); }), TextTip(TEXT("Pause (Esc)"), TEXT("Settings, title, quit.")))]
		];
}
