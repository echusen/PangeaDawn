#include "ACF/PangeaMenuInputSubsystem.h"

#include "Engine/LocalPlayer.h"
#include "Input/CommonUIActionRouterBase.h"

void UPangeaMenuInputSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UCommonUIActionRouterBase* Router = Collection.InitializeDependency<UCommonUIActionRouterBase>())
	{
		// The router sends this right after a page was closed.
		BoundActionsHandle = Router->OnBoundActionsUpdated().AddUObject(this, &UPangeaMenuInputSubsystem::ReleaseLeftoverMenuInput);
	}
}

void UPangeaMenuInputSubsystem::Deinitialize()
{
	if (const UCommonUIActionRouterBase* Router = ULocalPlayer::GetSubsystem<UCommonUIActionRouterBase>(GetLocalPlayer()))
	{
		Router->OnBoundActionsUpdated().Remove(BoundActionsHandle);
	}

	Super::Deinitialize();
}

void UPangeaMenuInputSubsystem::ReleaseLeftoverMenuInput()
{
	UCommonUIActionRouterBase* Router = ULocalPlayer::GetSubsystem<UCommonUIActionRouterBase>(GetLocalPlayer());
	if (!Router || Router->GetActiveInputMode() != ECommonInputMode::Menu || Router->GetLeafmostActivatableWidget())
	{
		return;
	}

	// Keep the mouse as the pop-up left it: a page below still needs its cursor, and that page restores the mouse when it closes.
	Router->SetActiveUIInputConfig(FUIInputConfig(ECommonInputMode::All, Router->GetActiveMouseCaptureMode()), this);
}
