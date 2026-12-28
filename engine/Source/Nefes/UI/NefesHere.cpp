#include "Core/Goods.h"
#include "Core/Here.h"
#include "Game/NefesTown.h"
#include "UI/NefesPages.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

/** The card of a click on the ground: what stands, lies or runs there, and how much of it. Everything it says comes from Core/Here.cpp; it stands where the card of a house does (NefesCards.cpp). */
using namespace look;

constexpr float Wide = 372;

static TSharedRef<SWidget> Card(const nefes::Here& H)
{
	UNefesTown* T = Town();
	const nefes::Json& J = T->Defs.file("here");
	static const char* const Icons[] = { "soil", "tree", "stump", "plants", "boulder", "soil", "water", "soil" };      // by Here::What
	const nefes::Pile* P = nefes::pile(T->Town, H.pile);
	const TSharedRef<SVerticalBox> V = SNew(SVerticalBox);
	V->AddSlot().AutoHeight()[CardHead(P ? GoodIcon(P->good, 84) : Icon(Say(J["icons"][H.name == "Bare Rock" ? "rock" : Icons[H.what]].str()), 84), Say(H.name), Say(H.kind))];
	if (!H.says.empty()) V->AddSlot().AutoHeight().Padding(0, 14, 0, 0)[Lines(Say(H.says), Wide, Bold(22))];
	for (const std::string& S : H.more) V->AddSlot().AutoHeight().Padding(0, 9, 0, 0)[Lines(Say(S), Wide, Text(19), Rgb(0x6B5444))];
	const TSharedRef<SWrapBox> Ways = SNew(SWrapBox).PreferredSize(Wide).InnerSlotPadding(FVector2D(12, 10));
	for (const nefes::YardKind K : H.may) Ways->AddSlot()[TextButton(Say(J["draw"][pages::YardId(K)].str()), FSimpleDelegate::CreateLambda([Id = FString(UTF8_TO_TCHAR(pages::YardId(K)))] { pages::Go(TEXT("insa:yard=") + Id); }), TEXT("dugme"), true, 19)];
	if (!H.place.empty()) Ways->AddSlot()[SNew(SPress).Frame(TEXT("dugme")).Padding(FMargin(18, 9)).Sound(TEXT("sec")).OnPress_Lambda([T, Id = H.yard] { if (T->Town.yard(Id)) T->PickedBuilding = Id; })[Lines(Say(H.place), Wide - 40, Bold(19), Cream)]];
	if (!H.may.empty() || !H.place.empty()) V->AddSlot().AutoHeight().Padding(0, 18, 0, 0)[Ways];
	return V;
}
TSharedRef<SWidget> pages::HereCard()
{
	UNefesTown* T = Town();
	static nefes::Here Now;
	return SNew(SBox).HAlign(HAlign_Left).VAlign(VAlign_Top).Padding_Lambda([T] { return FMargin(24, T->bBreathView ? 276 : 178, 0, 0); }).Visibility_Lambda([] { return pages::Open.IsEmpty() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
	[
		SNew(SLive).Every(.15f).Sign([T]
		{
			const FNefesSpot S = T->PickedSpot;
			// A heap that was carried away takes its card with it.
			if (S.Pile >= 0 && !nefes::pile(T->Town, S.Pile)) T->PickedSpot = {};
			Now = T->PickedSpot.Tile < 0 ? nefes::Here() : nefes::hereAt(T->Town, S.Tile, S.Plant, S.Pile);
			uint32 H = Mark(int(Now.what), Now.plant, Now.pile, Now.tile, Now.yard, Now.may.size(), Say(Now.name), Say(Now.kind), Say(Now.says), Say(Now.place));
			for (const std::string& L : Now.more) H = Mark(H, Say(L));
			return H;
		}).Make([]() -> TSharedRef<SWidget>
		{
			if (Now.what == nefes::Here::Nothing) return SNullWidget::NullWidget;
			return SNew(SOverlay).Visibility(EVisibility::SelfHitTestInvisible)
				+ SOverlay::Slot()[SNew(SPlate).Padding(FMargin(30, 26, 26, 30))[SNew(SBox).WidthOverride(Wide)[Card(Now)]]]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, -6, -6, 0)[CloseButton()];
		})
	];
}
