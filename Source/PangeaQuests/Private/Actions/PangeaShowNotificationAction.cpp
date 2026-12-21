#include "Actions/PangeaShowNotificationAction.h"

#include "PangeaQuestNotifications.h"

void UPangeaShowNotificationAction::ExecuteGatedAction(APlayerController* PlayerController)
{
	PangeaQuestNotifications::Show(PlayerController, Message, Duration);
}
