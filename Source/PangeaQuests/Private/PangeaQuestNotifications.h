#pragma once

#include "CoreMinimal.h"

class APlayerController;

/** Private helper: on-screen messages for the quest actors and actions of this module. */
namespace PangeaQuestNotifications
{
	/** Shows Message in the ACF notification list of a local player. Does nothing for remote players or empty text. */
void Show(const APlayerController* PlayerController, const FText& Message, float Duration);
} // namespace PangeaQuestNotifications
