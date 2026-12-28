#include "UI/NefesWidgets.h"
#include "Audio/NefesSound.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Core/Yards.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Game/NefesTown.h"
#include "Layout/ArrangedChildren.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/DrawElements.h"
#include "Styling/SlateTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace look
{
void DrawFrame(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, const FPanel& F, const FLinearColor& Tint)
{
	if (F.Brush.DrawAs == ESlateBrushDrawType::NoDrawType) return;
	const FVector2f S = G.GetLocalSize();
	// Slate keeps the edges of a nine-slice one texel to a unit; ours have two, and more where the thing is smaller than its edges. A picture grows and shrinks as a whole.
	const bool bBox = F.Brush.DrawAs == ESlateBrushDrawType::Box;
	// Where next to nothing would be left between the corners they take it all: a strip that thin is drawn from a coarse mip level and shows as a seam.
	const float Room = FMath::Min(S.X, S.Y) / (2 * (F.Edge - F.Pad)), K = bBox ? (Room < 1.3f ? Room : 1) : S.X / (float(F.Brush.ImageSize.X) - F.Pad * 2), Unit = bBox ? K / 2 : 1;
	FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry((S + F.Pad * K * 2) / Unit, FSlateLayoutTransform(Unit, FVector2f(-F.Pad * K))), &F.Brush, ESlateDrawEffect::None, Tint);
}
void DrawArc(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, FVector2f Middle, float Radius, float From, float To, const FLinearColor& Color, float Thick)
{
	if (To - From < .002f) return;
	const int32 N = FMath::Max(2, FMath::CeilToInt((To - From) * FMath::Clamp(Radius * 1.4f, 24.f, 96.f)));
	TArray<FVector2f> P;
	P.Reserve(N + 1);
	for (int32 I = 0; I <= N; ++I) { const float A = (From + (To - From) * I / N) * UE_TWO_PI; P.Emplace(Middle.X + FMath::Sin(A) * Radius, Middle.Y - FMath::Cos(A) * Radius); }
	FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), MoveTemp(P), ESlateDrawEffect::None, Color, true, Thick);
}
const FSlateBrush* Disc() { static const FSlateRoundedBoxBrush B(FLinearColor::White); return &B; }
const FSlateBrush* Soft_(float Radius)
{
	static const FSlateRoundedBoxBrush A(FLinearColor::White, 6.f), B(FLinearColor::White, 12.f), C(FLinearColor::White, 20.f);
	return Radius < 9 ? &A : Radius < 16 ? &B : &C;
}

/** The data is typed with straight apostrophes; on paper they are curled. Every text goes through here, so it is here that a whole text gets its Turkish (Core/Tongue.h). */
static FText Curled(const FString& S)
{
	if (!nefes::turkish()) return FText::FromString(S.Replace(TEXT("'"), TEXT("’")));
	const FString Said = Tr(S);
	UE_CLOG(Said == S, LogNefes, Verbose, TEXT("no Turkish: %s"), *S);
	return FText::FromString(Said.Replace(TEXT("'"), TEXT("’")));
}
TSharedRef<STextBlock> Words(const FString& S, const FSlateFontInfo& Font, const FLinearColor& Color) { return SNew(STextBlock).Text(Curled(S)).Font(Font).ColorAndOpacity(Color); }
TSharedRef<STextBlock> Lines(const FString& S, float Width, const FSlateFontInfo& Font, const FLinearColor& Color) { return SNew(STextBlock).Text(Curled(S)).Font(Font).ColorAndOpacity(Color).WrapTextAt(Width).LineHeightPercentage(.98f); }

TSharedRef<SWidget> Icon(const FString& Picture_, float Size, const FLinearColor& Color, const FString& Name)
{
	if (const FSlateBrush* B = Picture(Picture_)) return SNew(SBox).WidthOverride(Size).HeightOverride(Size).Visibility(EVisibility::HitTestInvisible)[SNew(SImage).Image(B)];
	const bool bPale = Color.GetLuminance() > .35f;
	return SNew(SBox).WidthOverride(Size).HeightOverride(Size).Padding(Size * .06f).Visibility(EVisibility::HitTestInvisible)
	[
		SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SImage).Image(Disc()).ColorAndOpacity(Mix(Color, Rgb(0x1E130C), .45f))]
		+ SOverlay::Slot().Padding(Size * .045f)[SNew(SImage).Image(Disc()).ColorAndOpacity(Color)]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Words(Name.Left(1), Title(Size * .46f), bPale ? Ink : Cream)]
	];
}
TSharedRef<SWidget> GoodIcon(int32 Good, float Size)
{
	const nefes::Good& G = Town()->Defs.goods[Good];
	// A matter somebody found looks as it did on the bench.
	if (G.compound >= 0 && !Picture(TEXT("mal_") + Say(G.id))) return SNew(SBox).WidthOverride(Size).HeightOverride(Size).Visibility(EVisibility::HitTestInvisible)[SNew(SMatter).Of(Town()->Craft.compounds[G.compound].sample)];
	return Icon(TEXT("mal_") + Say(G.id), Size, Rgb(G.color), Say(G.name));
}
TSharedRef<SWidget> ItemIcon(const nefes::Item& I, float Size)
{
	const nefes::Blueprint& B = Town()->Craft.blueprints[I.blueprint];
	// Its own colour glows behind it, so that two lanterns are never the same lantern.
	return SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot().Padding(Size * .04f)[SNew(SImage).Image(Disc()).ColorAndOpacity(Rgb(I.color, .34f))]
		+ SOverlay::Slot()[Icon(TEXT("kalip_") + Say(B.id), Size, Rgb(I.color), Say(B.name))];
}
const FSlateBrush* FacePicture(const nefes::Person& P) { return Picture(TEXT("yuz_") + (P.elder.empty() ? FString::Printf(TEXT("%s_%d"), UTF8_TO_TCHAR(nefes::FolkIds[int(P.folk)]), P.look) : Say(P.elder))); }
TSharedRef<SWidget> Face(const nefes::Person& P, float Size)
{
	const FSlateBrush* B = FacePicture(P);
	return SNew(SBox).WidthOverride(Size).HeightOverride(Size).Visibility(EVisibility::HitTestInvisible)
	[
		SNew(SOverlay)
		+ SOverlay::Slot().Padding(Size * .05f)[SNew(SImage).Image(Disc()).ColorAndOpacity(Folk(P.folk))]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(B ? Size * .07f : 0)[B ? StaticCastSharedRef<SWidget>(SNew(SImage).Image(B).DesiredSizeOverride(FVector2D(Size * .86f))) : StaticCastSharedRef<SWidget>(Words(Say(P.name).Left(1), Title(Size * .48f), P.folk == nefes::Folk::Esin ? Ink : Cream))]
		+ SOverlay::Slot()[SNew(SImage).Image(&Frame("halka").Brush)]
	];
}
TSharedRef<SWidget> ListenButton(int32 Item)
{
	const nefes::Item* I = Town()->Town.item(Item);
	if (!I || I->parts.empty() || Town()->Craft.blueprints[I->blueprint].voice.empty()) return SNullWidget::NullWidget;
	return TextButton(TEXT("Listen"), FSimpleDelegate::CreateLambda([Item] { if (const nefes::Item* Q = Town()->Town.item(Item)) ANefesSound::Ring(Town(), *Q); }), TEXT("dugme"), true, 19, nullptr);
}
TSharedRef<SWidget> BuildingIcon(const nefes::BuildingDef& D, float Size) { return Icon(TEXT("yapi_") + Say(D.mesh), Size, Folk(D.folk), Say(D.name)); }

std::vector<nefes::Amount> TakeGoods(FString& Text)
{
	const FString Head = TEXT("\n\n") + Tr(TEXT("Into the storehouse: {0}."), FString()).LeftChop(1);
	const int32 At = Text.Find(Head);
	if (At < 0) return {};
	const nefes::Defs& D = Town()->Defs;
	const nefes::Json& Many = D.file("story")["words"]["many"];
	std::vector<nefes::Amount> All;
	TArray<FString> Parts;
	Text.Mid(At + Head.Len()).LeftChop(1).ParseIntoArray(Parts, TEXT(", "));
	for (const FString& P : Parts)
	{
		FString N, Name;
		P.Split(TEXT(" "), &N, &Name);
		size_t G = 0;
		while (G < D.goods.size() && !Name.Equals(Say(D.goods[G].name), ESearchCase::IgnoreCase) && Name != Say(nefes::lowered(D.goods[G].name)) && Name != Say(Many[D.goods[G].id].str())) ++G;
		if (G == D.goods.size()) return {};            // a word nobody knows: the sentence stays as it is
		All.push_back({ int(G), FCString::Atof(*N) });
	}
	Text.LeftInline(At);
	return All;
}
/** It looks over the ground around the hearth: once an hour is enough, and whenever something was laid, drawn or staffed. */
static const nefes::Source& SourceNow(int32 Good)
{
	static uint32 Was = 0;
	static TMap<int32, nefes::Source> Known;
	const nefes::Town& T = Town()->Town;
	uint32 Is = Mark(int(nefes::turkish()), T.seed, int(T.day * 24), T.version, T.yards.size());
	for (const nefes::Building& B : T.buildings) Is = Mark(Is, B.done, B.hands);
	if (Is != Was) Was = Is, Known.Reset();
	if (const nefes::Source* S = Known.Find(Good)) return *S;
	return Known.Add(Good, nefes::sourceOf(T, Good));
}
TSharedRef<STextBlock> Price(const nefes::Amount& A, const FSlateFontInfo& Font, const FLinearColor& Color, bool bThere)
{
	const nefes::Town& T = Town()->Town;
	const float There = T.store[A.good];
	if (There >= A.n) return Words(Count(A.n), Font, Color);
	const nefes::Source::How How = T.winter ? SourceNow(A.good).how : nefes::Source::Nowhere;
	const TCHAR* const Sign = !T.winter || How == nefes::Source::Comes ? TEXT("") : How == nefes::Source::Asks ? TEXT("?") : TEXT("!");
	return Words((bThere ? Count(There) + TEXT("/") : FString()) + Count(A.n) + Sign, Font, How == nefes::Source::Nowhere ? Mix(Ember, Color, .15f) : Color);
}
bool Whence(SVerticalBox& V, const std::vector<nefes::Amount>& Cost, float Wide)
{
	const nefes::Town& T = Town()->Town;
	bool bSaid = false;
	if (T.winter) for (const nefes::Amount& A : Cost) if (T.store[A.good] < A.n)
	{
		const nefes::Source& S = SourceNow(A.good);
		V.AddSlot().AutoHeight().Padding(0, 6, 0, 0)
		[
			SNew(SHorizontalBox) + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(0, 0, 8, 0)[GoodIcon(A.good, 26)]
			+ SHorizontalBox::Slot().AutoWidth()[Lines(Say(S.says), Wide - 34, Text(17), S.how == nefes::Source::Nowhere ? Mix(Ember, Ink, .15f) : Ink)]
		];
		bSaid = true;
	}
	return bSaid;
}
TSharedRef<SWidget> Amounts(const std::vector<nefes::Amount>& All, float Size, bool bHave, const FLinearColor& Color)
{
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (const nefes::Amount& A : All)
	{
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[GoodIcon(A.good, Size)];
		Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 12, 0)[bHave ? Price(A, Bold(Size * .68f), Color, true) : Words(Count(A.n), Bold(Size * .68f), Color)];
	}
	return Row;
}
TSharedRef<SWidget> Chip(const FString& S, const FLinearColor& Color, float Size)
{
	return SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot()[SNew(SImage).Image(Soft_(12)).ColorAndOpacity(Color.CopyWithNewOpacity(.24f))]
		+ SOverlay::Slot().Padding(Size * .7f, Size * .22f)[Words(S, Bold(Size), Mix(Color, Ink, .62f))];
}
TSharedRef<SWidget> Rule(float Width) { return SNew(SBox).WidthOverride(Width).HeightOverride(2).HAlign(HAlign_Fill)[SNew(SImage).Image(Soft_(6)).ColorAndOpacity(Rgb(0x7A5A3C, .32f))]; }

FMake TextTip(const FString& Head, const FString& Body)
{
	return [Head, Body]() -> TSharedRef<SWidget>
	{
		const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
		if (!Head.IsEmpty()) V->AddSlot().AutoHeight()[Words(Head, Title(23))];
		if (!Body.IsEmpty()) V->AddSlot().AutoHeight().Padding(0, 2, 0, 0)[Lines(Body, 330, Text(18), Soft)];
		return V;
	};
}
FString GoodFrom(int32 Good)
{
	const nefes::Town& T = Town()->Town;
	if (const int32 K = T.defs->goods[Good].compound; K >= 0) return T.foundCompounds[K] ? TEXT("You know how to make it in the Workshop.") : TEXT("A find for the Workshop. The notebook has a riddle about it.");
	if (T.winter) return Say(SourceNow(Good).says);
	const nefes::BuildingDef* From = nullptr;
	bool bStands = false;
	auto Rank = [&](const nefes::BuildingDef& D) { return T.openBuildings[&D - T.defs->buildings.data()] ? 0 : D.bond; };
	for (const nefes::BuildingDef& D : T.defs->buildings)
		for (const nefes::Recipe& R : D.recipes)
			if (std::any_of(R.out.begin(), R.out.end(), [&](const nefes::Amount& A) { return A.good == Good; }))
			{
				if (D.id == "ocak") return TEXT("Free hands gather it all over the valley by day.");
				const bool bHere = std::any_of(T.buildings.begin(), T.buildings.end(), [&](const nefes::Building& B) { return &T.def(B) == &D; });
				if (!From || (bHere && !bStands) || (bHere == bStands && Rank(D) < Rank(*From))) From = &D, bStands = bHere;
			}
	if (!From) return TEXT("Only guests and letters bring it.");
	const FString Name = Say(From->name);
	return bStands ? Tr(TEXT("Comes from the {0}."), Name) : !Rank(*From) ? Tr(TEXT("Comes from the {0}. None here yet."), Name) : Tr(TEXT("Comes from the {0}, open from bond {1} with the {2}."), Name, From->bond, FolkName(From->folk));
}
TSharedRef<SWidget> GoodTip(int32 Good)
{
	const nefes::Good& G = Town()->Defs.goods[Good];
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Words(Say(G.name), Title(24))]
		+ SVerticalBox::Slot().AutoHeight()[Words(Tr(TEXT("{0} in store"), Count(Town()->Town.store[Good])), Text(17), Soft)];
	if (!G.note.empty()) V->AddSlot().AutoHeight().Padding(0, 4)[Lines(Say(G.note), 250, Slant(18), Soft)];
	V->AddSlot().AutoHeight()[Lines(GoodFrom(Good), 250, Text(17))];
	// Where it goes, or a shelf that empties by itself stays a riddle.
	TArray<FString> Users;
	for (const nefes::Building& B : Town()->Town.buildings)
		if (const nefes::BuildingDef& D = Town()->Town.def(B); B.done && B.pattern < 0 && B.recipe >= 0 && B.recipe < int32(D.recipes.size()) && !B.people.empty())
			for (const nefes::Amount& A : D.recipes[B.recipe].in) if (A.good == Good) Users.AddUnique(Say(D.name));
	if (Users.Num()) V->AddSlot().AutoHeight()[Lines(Tr(TEXT("Goes into the {0}. Any workplace can take a break."), Listed(Users, TEXT("and"))), 250, Text(17))];
	if (!G.family.empty() && G.bench)
	{
		V->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4, 0, 0)[SNew(SFlower).Radius(72).Now(G.props)];
		V->AddSlot().AutoHeight().HAlign(HAlign_Center)[Words(FormName(G.form), Text(17), Soft)];
	}
	return V;
}
TSharedRef<SWidget> ItemTip(int32 Item)
{
	const nefes::Item* I = Town()->Town.item(Item);
	if (!I) return SNullWidget::NullWidget;
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox) + SVerticalBox::Slot().AutoHeight()[Lines(Say(I->name), 270, Title(24))]
		+ SVerticalBox::Slot().AutoHeight()[Words(Tr(TEXT("{0}, {1}"), Say(nefes::gradeOf(I->quality)), FMath::RoundToInt(I->quality)), Text(17), Soft)];
	const TSharedRef<SWrapBox> Traits = SNew(SWrapBox).PreferredSize(270).InnerSlotPadding(FVector2D(5, 5));
	for (int T : I->traits) Traits->AddSlot()[Chip(Say(Town()->Craft.traits[T].name), Gold)];
	V->AddSlot().AutoHeight().Padding(0, 6, 0, 0)[Traits];
	return V;
}
}
using namespace look;

// ---------------------------------------------------------------- plate and press
void SPlate::Construct(const FArguments& A)
{
	Frame = &look::Frame(A._Frame); Tint = A._Tint;
	SetVisibility(A._Solid ? EVisibility::Visible : EVisibility::SelfHitTestInvisible);
	ChildSlot.Padding(A._Padding)[A._Content.Widget];
}
int32 SPlate::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const
{
	DrawFrame(Out, Layer, G, *Frame, Tint * Style.GetColorAndOpacityTint());
	return SCompoundWidget::OnPaint(Args, G, Cull, Out, Layer + 1, Style, bOn);
}

void SPress::Construct(const FArguments& A)
{
	Frame = A._Frame.IsNone() ? nullptr : &look::Frame(A._Frame); Tint = A._Tint; Grow = A._Grow; On = A._On; Chosen = A._Chosen; Noise = A._Sound; Tip = A._Tip; Press = A._OnPress; Right = A._OnRight; Over = A._OnOver; DragOff = A._OnDragOff;
	SetRenderTransformPivot(FVector2D(.5, .5));
	SetCanTick(true);
	ChildSlot.Padding(A._Padding)[A._Content.Widget];
}
SPress::~SPress() { STips::Hide(this); }
int32 SPress::OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bOn) const
{
	const bool bUse = On.Get();
	const FLinearColor All = Style.GetColorAndOpacityTint();
	if (Frame)
	{
		const float B = bUse ? 1 + Lift.X * .16f : .72f;
		DrawFrame(Out, Layer, G, *Frame, FLinearColor(Tint.R * B, Tint.G * B, Tint.B * B, Tint.A) * All);
	}
	else if (Lift.X > .01f && bUse) FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(), Soft_(12), ESlateDrawEffect::None, Rgb(0xAE7550, .20f * FMath::Min(Lift.X, 1.f)) * All);
	if (Chosen.Get())
	{
		static const FSlateRoundedBoxBrush Line(FLinearColor::Transparent, 12.f, Rgb(0xB9824F), 3.f);
		FSlateDrawElement::MakeBox(Out, Layer + 1, G.ToPaintGeometry(), &Line, ESlateDrawEffect::None, Rgb(0xFFF1D0, .4f) * All);
	}
	FWidgetStyle Inner = Style;
	if (!bUse) Inner.BlendOpacity(.55f);
	return SCompoundWidget::OnPaint(Args, G, Cull, Out, Layer + 2, Inner, bOn);
}
void SPress::Tick(const FGeometry&, const double, const float Dt)
{
	const bool bUse = On.Get(), bMarked = Chosen.Get();
	const float L = IsHovered() && bUse ? 1 : 0, S = bDown ? 1 : 0;
	const bool bRests = Lift.Rests(L) && Sink.Rests(S);
	if (!bRests || bUse != bWasOn || bMarked != bWasChosen) Invalidate(EInvalidateWidgetReason::Paint);
	bWasOn = bUse; bWasChosen = bMarked;
	if (bRests) return;
	Lift.To(L, Dt); Sink.To(S, Dt, 900, 40);
	SetRenderTransform(FSlateRenderTransform(1 + Grow * Lift.X - .05f * Sink.X));
}
FReply SPress::OnMouseButtonDown(const FGeometry&, const FPointerEvent& E)
{
	if (E.GetEffectingButton() == EKeys::RightMouseButton && Right.IsBound()) { const TSharedRef<SWidget> Me = AsShared(); Sound(TEXT("geri")); Right.Execute(); return FReply::Handled(); }
	if (E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
	if (!On.Get()) { Sound(TEXT("yok"), .5f); return FReply::Handled(); }
	bDown = true; DownAt = FVector2f(E.GetScreenSpacePosition());
	return FReply::Handled().CaptureMouse(AsShared());
}
FReply SPress::OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E)
{
	if (!bDown || E.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
	bDown = false;
	const TSharedRef<SWidget> Me = AsShared();                      // what it does may take it off the page
	if (G.IsUnderLocation(E.GetScreenSpacePosition()) && On.Get()) { if (Noise) Sound(Noise); Press.ExecuteIfBound(); }
	return FReply::Handled().ReleaseMouseCapture();
}
FReply SPress::OnMouseMove(const FGeometry&, const FPointerEvent& E)
{
	if (!bDown || !DragOff.IsBound() || FVector2f::Distance(DownAt, FVector2f(E.GetScreenSpacePosition())) < 9) return FReply::Unhandled();
	bDown = false;
	const TSharedPtr<SWidget> To = DragOff.Execute(E);
	return To ? FReply::Handled().CaptureMouse(To.ToSharedRef()) : FReply::Handled().ReleaseMouseCapture();
}
void SPress::OnMouseEnter(const FGeometry& G, const FPointerEvent& E)
{
	SCompoundWidget::OnMouseEnter(G, E);
	if (Tip) STips::Show(AsShared(), Tip);
	Over.ExecuteIfBound(true);
}
void SPress::OnMouseLeave(const FPointerEvent& E)
{
	SCompoundWidget::OnMouseLeave(E);
	STips::Hide(this);
	Over.ExecuteIfBound(false);
}

// ---------------------------------------------------------------- live, appear
void SLive::Construct(const FArguments& A)
{
	Sign = A._Sign; Make = A._Make; Every = A._Every; Wait = FMath::FRand() * Every;
	SetVisibility(EVisibility::SelfHitTestInvisible); SetCanTick(true);
	Last = Sign(); ChildSlot[Make()];
}
void SLive::Tick(const FGeometry& G, const double, const float Dt)
{
	if ((Wait -= Dt) > 0) return;
	// A button inside is just being pressed: made anew now, it would never hear of the release, and the click would be lost.
	for (TSharedPtr<SWidget> W = FSlateApplication::Get().GetCursorUser()->GetCursorCaptor(); W; W = W->GetParentWidget()) if (W.Get() == this) return;
	Wait = Every;
	if (const uint32 S = Sign(); S != Last) { Last = S; ChildSlot[Make()]; ChildSlot.GetWidget()->SlatePrepass(G.Scale); }       // measured at once: it is painted in this very frame
}

void SNotches::To(const FGeometry& G, const FPointerEvent& E)
{
	const int32 I = FMath::Clamp(FMath::RoundToInt32((float(G.AbsoluteToLocal(E.GetScreenSpacePosition()).X) - Side) / (G.GetLocalSize().X - Side * 2) * (Names.Num() - 1)), 0, Names.Num() - 1);
	if (I == At) return;
	At = I; Sound(TEXT("tik")); Moved(I);
	Invalidate(EInvalidateWidgetReason::Paint);
}
int32 SNotches::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const FLinearColor All = Style.GetColorAndOpacityTint();
	const float Long = G.GetLocalSize().X - Side * 2, Step = Long / FMath::Max(1, Names.Num() - 1), Y = 22;
	auto Line = [&](FVector2f A, FVector2f B, const FLinearColor& C, float Thick) { FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), TArray<FVector2f>{ A, B }, ESlateDrawEffect::None, C * All, true, Thick); };
	Line(FVector2f(Side, Y), FVector2f(Side + Long, Y), Ink.CopyWithNewOpacity(.55f), 2);
	for (int32 I = 0; I < Names.Num(); ++I)
	{
		const float X = Side + I * Step;
		Line(FVector2f(X, Y - 7), FVector2f(X, Y + 7), Ink.CopyWithNewOpacity(.55f), 2);
		const FSlateFontInfo F = I == At ? Bold(18) : Text(18);
		const FVector2f Z(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Names[I], F));
		FSlateDrawElement::MakeText(Out, Layer + 1, G.ToPaintGeometry(Z, FSlateLayoutTransform(FVector2f(X - Z.X / 2, 44))), Names[I], F, ESlateDrawEffect::None, (I == At ? Ink : Soft) * All);
	}
	constexpr float B = 36;
	FSlateDrawElement::MakeBox(Out, Layer + 2, G.ToPaintGeometry(FVector2f(B, B), FSlateLayoutTransform(FVector2f(Side + Knob.X * Step - B / 2, Y - B / 2))), &Frame("yuvarlak").Brush, ESlateDrawEffect::None, All);
	return Layer + 2;
}

void SAppear::Construct(const FArguments& A)
{
	From = A._From; Delay = A._Delay; Small = A._Small;
	SetVisibility(EVisibility::SelfHitTestInvisible); SetCanTick(true); SetRenderOpacity(0); SetRenderTransformPivot(FVector2D(.5, .1));
	ChildSlot[A._Content.Widget];
}
void SAppear::Tick(const FGeometry&, const double, const float Dt)
{
	if ((Delay -= Dt) > 0) return;
	Fade = FMath::Clamp(Fade + FMath::Min(Dt, .05f) * (bLeaving ? -8 : 6), 0.f, 1.f);
	const float K = In.To(1, Dt, 260, 26);
	SetRenderOpacity(Fade);
	SetRenderTransform(FSlateRenderTransform(FScale2f(1, Small + (1 - Small) * K), From * (1 - K)));
	if (!bLeaving && Fade >= 1 && In.Rests(1)) { SetRenderTransform(TOptional<FSlateRenderTransform>()); SetCanTick(false); }
}

// ---------------------------------------------------------------- gauge, flower
int32 SGauge::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const FVector2f S = G.GetLocalSize();
	const float R = FMath::Min(S.X, S.Y) / 2 - Thick * .6f;
	DrawArc(Out, Layer, G, S / 2, R, 0, 1, Track * Style.GetColorAndOpacityTint(), Thick);
	DrawArc(Out, Layer + 1, G, S / 2, R, 0, FMath::Clamp(Shown, 0.f, 1.f), Color * Style.GetColorAndOpacityTint(), Thick);
	return Layer + 1;
}

void SFlower::Construct(const FArguments& A)
{
	Radius = A._Radius; Core = A._Core; bNames = A._Names; Color = A._Color; Font = A._Font; Now = A._Now;
	SetVisibility(EVisibility::HitTestInvisible); SetCanTick(true);
}
void SFlower::Tick(const FGeometry&, const double, const float Dt)
{
	bool bRests = FMath::Abs((bSoon ? 1 : 0) - SoonIn) < 1e-3f && FMath::Abs((bWant ? 1 : 0) - WantIn) < 1e-3f;
	for (int32 I = 0; I < 8; ++I) bRests = bRests && Petal[I].Rests(Now[I] / 10) && Ghost[I].Rests((bSoon ? Next : Now)[I] / 10);
	if (bRests) return;
	Invalidate(EInvalidateWidgetReason::Paint);
	for (int32 I = 0; I < 8; ++I) { Petal[I].To(Now[I] / 10, Dt, 160, 15); Ghost[I].To((bSoon ? Next : Now)[I] / 10, Dt, 260, 24); }
	const float K = 1 - FMath::Exp(-Dt * 14);
	SoonIn += ((bSoon ? 1 : 0) - SoonIn) * K; WantIn += ((bWant ? 1 : 0) - WantIn) * K;
}
int32 SFlower::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	const FVector2f M = G.GetLocalSize() / 2;
	const FLinearColor All = Style.GetColorAndOpacityTint();
	auto Leaf_ = [&](int32 At, int32 I, float V, const FPanel& F, const FLinearColor& C)
	{
		const float L = Core * .35f + FMath::Max(V, 0.f) * (Radius - Core), W = FMath::Min(L * .62f, (Core + L * .55f) * .74f);
		if (V < .02f) return;
		const FVector2f Size(W, L), Root(M.X, M.Y);
		// The petal stands on the edge of the core and turns about the middle of the flower.
		FSlateDrawElement::MakeBox(Out, At, G.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2f(Root.X - W / 2, Root.Y - Core * .65f - L)), FSlateRenderTransform(FQuat2f(FMath::DegreesToRadians(45.f * I))), FVector2f(.5f, 1 + Core * .65f / L)), &F.Brush, ESlateDrawEffect::None, C * All);
	};
	for (const float R : { .5f, 1.f }) DrawArc(Out, Layer, G, M, Core * .65f + Core * .35f + (Radius - Core) * R, 0, 1, Color.CopyWithNewOpacity(.13f) * All, 1.2f);
	const FPanel &Full = Frame("yaprak"), &Edge = Frame("iz");
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	for (int32 I = 0; I < 8; ++I)
	{
		const FLinearColor C = Prop(I);
		if (SoonIn > .02f) Leaf_(Layer + 1, I, Ghost[I].X, Full, C.CopyWithNewOpacity(.42f * SoonIn));
		Leaf_(Layer + 2, I, Petal[I].X, Full, C);
		if (SoonIn > .02f && FMath::Abs(Next[I] - Now[I]) > .15f) Leaf_(Layer + 3, I, Ghost[I].X, Edge, Cream.CopyWithNewOpacity(SoonIn));
		if (WantIn > .02f && Slot.weight[I] > 0)
		{
			// On paper the gold is darker than on the slate.
			const FLinearColor Gilt = Color.GetLuminance() < .3f ? Rgb(0xC4801A) : Rgb(0xFFC23A);
			Leaf_(Layer + 1, I, Slot.want[I] / 10, Full, Gilt.CopyWithNewOpacity(.26f * WantIn)); Leaf_(Layer + 4, I, Slot.want[I] / 10, Edge, Gilt.CopyWithNewOpacity(WantIn));
		}
		if (!bNames) continue;
		const bool bMoves = bSoon && FMath::RoundToInt(Next[I]) != FMath::RoundToInt(Now[I]);
		const int32 Much = FMath::RoundToInt((bMoves ? Next : Now)[I]);
		const FString Word = Much ? Tr(TEXT("{0} {1}"), PropName(I), Much) : Tr(PropName(I));
		const FSlateFontInfo F = bMoves ? Bold(Font) : Text(Font);
		const FVector2f T(Measure->Measure(Word, F));
		const float A = I * UE_PI / 4, R = Radius + Font * .95f;
		const FVector2f At = M + FVector2f(FMath::Sin(A) * (R + T.X * .42f), -FMath::Cos(A) * R) - T / 2;
		FSlateDrawElement::MakeText(Out, Layer + 5, G.ToPaintGeometry(T, FSlateLayoutTransform(At)), Word, F, ESlateDrawEffect::None, (bMoves ? Mix(C, Color, .35f) : Color.CopyWithNewOpacity(Now[I] < .5f ? .5f : .9f)) * All);
	}
	return Layer + 5;
}

// ---------------------------------------------------------------- matter
void SMatter::Construct(const FArguments& A)
{
	SetVisibility(EVisibility::HitTestInvisible); SetCanTick(true);
	if (UMaterialInterface* M = look::Paint(TEXT("Madde"))) { Own.Reset(UMaterialInstanceDynamic::Create(M, GetTransientPackage())); Brush.SetResourceObject(Own.Get()); Brush.DrawAs = ESlateBrushDrawType::Image; }
	Show(A._Of);
	In = bThere ? 1 : 0; Kick = 0;
	Paint_();
}
void SMatter::Show(const nefes::Substance& S)
{
	bThere = !S.empty();
	if (!bThere) return;
	const bool bNew = In < .01f;
	if (int32(S.form) != To) { From = To; To = int32(S.form); Turn = 0; }
	Goal = { Rgb(S.color), S.props[nefes::Bright] / 10, S.heat / 10, S.props[nefes::Hard] / 10, S.wet / 10, S.marks & nefes::Cracked ? 1.f : 0.f };
	Kick = 1;
	if (bNew) Now = Goal, Turn = 1, From = To;
}
void SMatter::Tick(const FGeometry&, const double, const float Dt)
{
	const float D = FMath::Min(Dt, .05f), K = 1 - FMath::Exp(-D * 5);
	if (Turn >= 1 && Kick < .01f && In == (bThere ? 1 : 0)) return;
	In = FMath::FInterpConstantTo(In, bThere ? 1 : 0, D, 5); Turn = FMath::Min(1.f, Turn + D * 1.9f); Kick = Kick < .01f ? 0 : Kick * FMath::Exp(-D * 4);
	Now.Color = Mix(Now.Color, Goal.Color, K);
	for (float FMatter::* V : { &FMatter::Gloss, &FMatter::Heat, &FMatter::Hard, &FMatter::Wet, &FMatter::Crack }) Now.*V += (Goal.*V - Now.*V) * K;
	if (!Kick) Now = Goal;
	Paint_();
	Invalidate(EInvalidateWidgetReason::Paint);
}
void SMatter::Paint_()
{
	if (!Own) return;
	Own->SetVectorParameterValue("Dye", Now.Color); Own->SetScalarParameterValue("FormA", From); Own->SetScalarParameterValue("FormB", To); Own->SetScalarParameterValue("Morph", FMath::SmoothStep(0.f, 1.f, Turn));
	Own->SetScalarParameterValue("Gloss", Now.Gloss); Own->SetScalarParameterValue("Heat", Now.Heat); Own->SetScalarParameterValue("Hard", Now.Hard); Own->SetScalarParameterValue("Wet", Now.Wet); Own->SetScalarParameterValue("Crack", Now.Crack);
}
int32 SMatter::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const
{
	if (In < .01f || !Own) return Layer;
	// A blow makes it start.
	const float Size = (.6f + .4f * In) * (1 + .07f * FMath::Sin(Kick * 9) * Kick);
	const FVector2f S = G.GetLocalSize();
	FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(S * Size, FSlateLayoutTransform(S * (1 - Size) / 2)), &Brush, ESlateDrawEffect::None, FLinearColor(1, 1, 1, In) * Style.GetColorAndOpacityTint());
	return Layer;
}

// ---------------------------------------------------------------- tips
static TWeakPtr<STips> TipsNow;
void STips::Construct(const FArguments&) { TipsNow = SharedThis(this); SetVisibility(EVisibility::HitTestInvisible); SetCanTick(true); }
void STips::Show(const TSharedRef<SWidget>& From, const FMake& Make)
{
	if (const TSharedPtr<STips> T = TipsNow.Pin()) { T->From = From; T->Key = &From.Get(); T->Make = Make; T->Wait = T->bUp || T->Warm > 0 ? .03f : .28f; T->bRests = FSlateApplication::Get().GetCursorPos() == T->Mouse; }
}
void STips::Hide(const SWidget* Key)
{
	if (const TSharedPtr<STips> T = TipsNow.Pin(); T && T->Key == Key) { T->Key = nullptr; T->From.Reset(); T->Warm = .25f; }
}
void STips::Tick(const FGeometry&, const double, const float Dt)
{
	Warm -= Dt;
	const FVector2D At = FSlateApplication::Get().GetCursorPos();
	if (At != Mouse) Mouse = At, bRests = false;
	if (!Key) { if (bUp && Warm < .2f) { ChildSlot[SNullWidget::NullWidget]; bUp = false; } return; }
	if (!From.IsValid()) { Key = nullptr; return; }
	if (!bRests && Wait > 0 && (Wait -= Dt) <= 0) { ChildSlot[SNew(SAppear).From(FVector2f(0, 8))[SNew(SPlate).Frame(TEXT("fis")).Padding(FMargin(20, 14))[Make()]]]; bUp = true; }
}
void STips::OnArrangeChildren(const FGeometry& G, FArrangedChildren& Out) const
{
	const TSharedRef<SWidget> C = ChildSlot.GetWidget();
	const TSharedPtr<SWidget> F = From.Pin();
	if (!bUp || C == SNullWidget::NullWidget || !F) return;
	// Above what it speaks of; below when there is no room.
	const FGeometry& S = F->GetTickSpaceGeometry();
	const FVector2f A = G.AbsoluteToLocal(S.GetAbsolutePosition()), B = G.AbsoluteToLocal(S.LocalToAbsolute(S.GetLocalSize())), Size = C->GetDesiredSize(), Room = G.GetLocalSize();
	FVector2f At((A.X + B.X - Size.X) / 2, A.Y - Size.Y - 14);
	if (At.Y < 12) At.Y = B.Y + 14;
	At.X = FMath::Clamp(At.X, 16.f, FMath::Max(16.f, Room.X - Size.X - 16)); At.Y = FMath::Clamp(At.Y, 12.f, FMath::Max(12.f, Room.Y - Size.Y - 12));
	Out.AddWidget(G.MakeChild(C, Size, FSlateLayoutTransform(At)));
}

// ---------------------------------------------------------------- buttons
TSharedRef<SWidget> TextButton(const FString& Label, FSimpleDelegate Press, FName Frame, TAttribute<bool> On, float Size, const TCHAR* Sound, FMake Tip)
{
	const bool bPaper = Frame == "kart" || Frame == "fis";
	const TSharedRef<STextBlock> T = Words(Label, Bold(Size), bPaper ? Ink : Cream);
	if (!bPaper) { T->SetShadowOffset(FVector2D(0, 1.5)); T->SetShadowColorAndOpacity(Rgb(0x20120A, .65f)); }
	return SNew(SPress).Frame(Frame).On(On).OnPress(Press).Sound(Sound).Tip(Tip).Padding(FMargin(Size * 1.25f, Size * .5f, Size * 1.25f, Size * .56f))[SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)[T]];
}
TSharedRef<SWidget> RoundButton(const FString& Picture, float Size, FSimpleDelegate Press, FMake Tip, TAttribute<bool> Chosen)
{
	return SNew(SBox).WidthOverride(Size).HeightOverride(Size)
	[
		SNew(SPress).Frame(TEXT("yuvarlak")).Grow(.09f).OnPress(Press).Tip(Tip)
		[
			SNew(SOverlay)
			+ SOverlay::Slot().Padding(Size * .17f)[Icon(Picture, Size * .66f, Copper, Picture.Mid(3))]
			+ SOverlay::Slot().Padding(Size * .01f)[SNew(SGauge).Size(Size).Thick(4).Color(Gold).Track(FLinearColor::Transparent).Value_Lambda([Chosen] { return Chosen.Get() ? 1.f : 0.f; })]
		]
	];
}
class SQuiet : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SQuiet) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()
	void Construct(const FArguments& A) { ChildSlot[A._Content.Widget]; }
	virtual FReply OnKeyDown(const FGeometry&, const FKeyEvent& E) override { if (E.GetKey() == EKeys::Escape) FSlateApplication::Get().SetAllUserFocusToGameViewport(); return FReply::Handled(); }
};
TSharedRef<SWidget> Quiet(const TSharedRef<SWidget>& Field) { return SNew(SQuiet)[Field]; }
TSharedRef<STextBlock> Rimmed(const FString& S, float Size)
{
	FSlateFontInfo F = Bold(Size);
	F.OutlineSettings = FFontOutlineSettings(2, Rgb(0xFBEBCB, .9f));
	return Words(S, F);
}
TSharedRef<SWidget> CloseButton()
{
	return SNew(SBox).WidthOverride(46).HeightOverride(46)[SNew(SPress).Frame(TEXT("yuvarlak")).Grow(.1f).Sound(TEXT("kapat")).OnPress_Lambda([] { Town()->Page.Broadcast(TEXT("kapat")); })
		[SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(0, 0, 0, 3))[Words(TEXT("×"), Bold(32), Cream)]]];
}
TSharedRef<SWidget> Scroll(const TSharedRef<SWidget>& Content, bool bSideways)
{
	static const FScrollBarStyle Bar = []
	{
		static const FSlateRoundedBoxBrush Thumb(Rgb(0xA0785A, .75f), 4.f), Bright(Rgb(0xC08E66), 4.f);
		const FSlateNoResource No;
		return FScrollBarStyle().SetHorizontalBackgroundImage(No).SetVerticalBackgroundImage(No).SetHorizontalTopSlotImage(No).SetHorizontalBottomSlotImage(No).SetVerticalTopSlotImage(No).SetVerticalBottomSlotImage(No)
			.SetNormalThumbImage(Thumb).SetHoveredThumbImage(Bright).SetDraggedThumbImage(Bright).SetThickness(7);
	}();
	static const FScrollBoxStyle Plain = FScrollBoxStyle().SetTopShadowBrush(FSlateNoResource()).SetBottomShadowBrush(FSlateNoResource()).SetLeftShadowBrush(FSlateNoResource()).SetRightShadowBrush(FSlateNoResource());
	const TSharedRef<SScrollBox> Box = SNew(SScrollBox).Style(&Plain).Orientation(bSideways ? Orient_Horizontal : Orient_Vertical).ScrollBarStyle(&Bar).ScrollBarThickness(FVector2D(7, 7)).ScrollBarPadding(FMargin(4, 2)).ConsumeMouseWheel(EConsumeMouseWheel::Always).WheelScrollMultiplier(bSideways ? 5.4f : 2.2f).AnimateWheelScrolling(true)
		+ SScrollBox::Slot()[Content];
	if (!bSideways) return Box;
	// Where there is more, an arrow says so and goes there; how many cards fit depends on the screen.
	auto Arrow = [Box](int32 Way)
	{
		return SNew(SBox).WidthOverride(50).HeightOverride(50).Visibility_Lambda([Box, Way] { return (Way < 0 ? Box->GetScrollOffset() > 4 : Box->GetScrollOffset() < Box->GetScrollOffsetOfEnd() - 4) ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		[
			SNew(SPress).Frame(TEXT("yuvarlak")).Grow(.1f).OnPress_Lambda([Box, Way] { Box->SetScrollOffset(FMath::Clamp(Box->GetScrollOffset() + Way * 520, 0.f, Box->GetScrollOffsetOfEnd())); })
			[SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0, 0, 0, 5)[Words(Way < 0 ? TEXT("\u2039") : TEXT("\u203A"), Bold(34), Cream)]]
		];
	};
	return SNew(SOverlay) + SOverlay::Slot()[Box] + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center)[Arrow(-1)] + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center)[Arrow(1)];
}
