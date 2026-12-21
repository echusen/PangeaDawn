#include "PangeaQuestNotifications.h"

#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"

#include "ANSUIPlayerSubsystem.h"

void PangeaQuestNotifications::Show(const APlayerController* PlayerController, const FText& Message, const float Duration)
{
	if (!IsValid(PlayerController) || !PlayerController->IsLocalController() || Message.IsEmpty())
	{
		return;
	}

	const UGameInstance* const GameInstance = PlayerController->GetGameInstance();
	UANSUIPlayerSubsystem* const UI = GameInstance != nullptr ? GameInstance->GetSubsystem<UANSUIPlayerSubsystem>() : nullptr;
	if (UI != nullptr)
	{
		UI->BroadcastNotification(Message, FMath::Max(0.1f, Duration));
	}
}
