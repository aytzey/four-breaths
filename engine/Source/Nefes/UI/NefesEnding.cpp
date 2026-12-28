#include "Framework/Application/SlateApplication.h"
#include "Game/NefesTown.h"
#include "UI/NefesPages.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "World/NefesCamera.h"

/** Nobody is left. A sheet of paper beside the cold hearth: how it ended, what it came from, and three ways on. The words are the core's (nefes::Ending). */
using namespace look;

/** One stroke for each grave, in fives, as one counts on a wall. */
static TSharedRef<SWidget> Strokes(int32 N)
{
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 I = 0; I < N; ++I)
	{
		const TSharedRef<SImage> One = SNew(SImage).Image(Soft_(6)).ColorAndOpacity(Mix(Ember, Ink, .55f));
		One->SetRenderTransformPivot(FVector2D(.5, .5));
		One->SetRenderTransform(FSlateRenderTransform(FQuat2D(.05f + .035f * float(I * 7 % 5 - 2))));
		Row->AddSlot().AutoWidth().Padding(I && I % 5 == 0 ? 11 : 0, 0, 5, 0)[SNew(SBox).WidthOverride(3.4f).HeightOverride(float(19 + I * 5 % 3))[One]];
	}
	return Row;
}
TSharedRef<SWidget> pages::Ending()
{
	constexpr float Wide = 540;
	const nefes::Ending& E = Town()->Town.ending;
	const nefes::Json& J = Town()->Defs.file("count")["end"];
	auto Curly = [](const std::string& S) { return Say(S).Replace(TEXT("'"), TEXT("’")); };
	// The hearth stands left of the paper.
	if (const APlayerController* C = Town()->GetWorld()->GetFirstPlayerController())
		if (ANefesCamera* Eye = Cast<ANefesCamera>(C->GetPawn()); Eye && E.x >= 0) { Eye->Goal = FVector2f(E.x + 5, E.y); Eye->FarGoal = 27; Eye->PitchGoal = 24; Eye->YawGoal = 360 * FMath::RoundToFloat(Eye->YawNow / 360) - 6; Town()->Follow = -1; }
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Lines(Curly(E.title), Wide, look::Title(46))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)[Lines(Curly(E.text), Wide, Text(21))];
	for (const nefes::Part& P : E.causes)
	{
		const FString Line = Curly(P.text);
		const TSharedRef<SVerticalBox> One = SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 3)[Strokes(FMath::RoundToInt32(P.much))]
			+ SVerticalBox::Slot().AutoHeight()[Lines(Line, Wide - 24, Bold(20))];
		if (!P.would.empty()) One->AddSlot().AutoHeight().Padding(0, 1, 0, 0)[Lines(Say(J["would"].str()) + TEXT(" ") + Curly(P.would), Wide - 24, Slant(19), Mix(Leaf, Ink, .3f))];
		V->AddSlot().AutoHeight().Padding(-12, 12, 0, 0)[SNew(SPress).Grow(.012f).On(true).Sound(P.cause < 0 ? nullptr : TEXT("sec")).Padding(FMargin(12, 5)).OnPress_Lambda([Line, Cause = P.cause] { if (Cause >= 0) pages::Story(Line, Cause, FSlateApplication::Get().GetCursorPos()); })[One]];
	}
	const FMake Place = TextTip(Say(J["place"].str()), Say(J["over"].str()));
	V->AddSlot().AutoHeight().Padding(0, 26, 0, 0)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[TextButton(Say(J["same"].str()), FSimpleDelegate::CreateLambda([] { pages::Again(true); }), TEXT("bakir"), true, 20, TEXT("tik"), Place)]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12, 0, 0, 0)[TextButton(Say(J["other"].str()), FSimpleDelegate::CreateLambda([] { pages::Again(false); }), TEXT("dugme"), true, 20, TEXT("tik"), Place)]
	];
	V->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(-10, 10, 0, 0)[SNew(SPress).Padding(FMargin(10, 6)).OnPress_Lambda([] { pages::Go(TEXT("kapat")); })[Words(Say(J["look"].str()), Bold(19), Copper)]];      // both buttons fill the line above
	return SNew(SBox).HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(0, 0, 84, 0)[SNew(SPlate).Padding(FMargin(46, 38, 40, 36))[SNew(SBox).WidthOverride(Wide)[V]]];
}
