// Copyright (C) Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class FACFLauncherClient;
class SScrollBox;
struct FACFLauncherItem;
struct FACFLauncherPlan;
struct FSlateBrush;
struct FSlateDynamicImageBrush;

/**
 * The launcher tab: a shop. Until the account is signed in it shows only the sign-in. After that: the featured item as a large
 * banner, the sample projects and the extensions as cards (the account's own to install, the others locked with their price and
 * a button to the store), then Yarin Studio and the Yarin plans, which open the website. Nothing is paid for in the Editor.
 */
class SACFLauncherPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SACFLauncherPanel) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, TSharedRef<FACFLauncherClient> InClient);
	virtual ~SACFLauncherPanel() override;
	/** The cards are laid out for the width of the tab, so a new width lays them out again. */
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	void Rebuild();
	TSharedRef<SWidget> BuildGate();
	TSharedRef<SWidget> BuildShop();
	TSharedRef<SWidget> BuildTopBar();
	TSharedRef<SWidget> BuildHero(const TSharedPtr<FACFLauncherItem>& Item, float Width);
	TSharedRef<SWidget> BuildEmptyShop(float Width);
	TSharedRef<SWidget> BuildItemCard(const TSharedPtr<FACFLauncherItem>& Item, float Width);
	/** Price and Buy now for a locked item; Install, Update or the running download for the account's own. */
	TSharedRef<SWidget> BuildItemActions(const TSharedPtr<FACFLauncherItem>& Item, bool bBanner);
	TSharedRef<SWidget> BuildStudioBanner(float Width);
	TSharedRef<SWidget> BuildPlans(float Width);
	TSharedRef<SWidget> BuildPlanCard(const FACFLauncherPlan& Plan, bool bAnyCurrent, double CurrentPrice, bool bOnlyPlan);
	/**
	 * The brush that draws a picture file in a box of DrawSize, cropped to fill it (never stretched) and with rounded corners.
	 * Slot names what it is drawn as: one file can be a card and the banner at once, each with its own crop. Null when the file
	 * cannot be drawn.
	 */
	const FSlateBrush* PictureBrush(const FString& File, const TCHAR* Slot, FVector2D DrawSize, const FVector4& Corners, FVector2D Anchor = FVector2D(0.5, 0.5));
	FReply OnInstallClicked(TSharedPtr<FACFLauncherItem> Item);
	void AskAndInstall(const TSharedPtr<FACFLauncherItem>& Item);

	TSharedPtr<FACFLauncherClient> Client;
	FDelegateHandle ChangedHandle;
	TSharedPtr<SScrollBox> Scroll;
	/** The size the page is laid out for; 0 until the tab has been drawn once. Only the sign-in page depends on the height. */
	float LayoutWidth = 0.0f;
	float LayoutHeight = 0.0f;
	/** Picture file and slot -> its brush. Kept for the life of the tab: the widgets point at them. */
	TMap<FString, TSharedPtr<FSlateDynamicImageBrush>> Pictures;
	/** Picture file -> its size in pixels; 0 by 0 for a file that cannot be drawn. */
	TMap<FString, FIntPoint> PictureSizes;
};
