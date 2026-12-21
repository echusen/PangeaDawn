#include "Actions/PangeaGrantPrimaryAttributeAction.h"

#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "ACFGASStatisticsComponent.h"
#include "PangeaQuestNotifications.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaGrantAttribute, Log, All);

void UPangeaGrantPrimaryAttributeAction::ExecuteGatedAction(APlayerController* PlayerController)
{
	const APawn* const PlayerPawn = IsValid(PlayerController) ? PlayerController->GetPawn() : nullptr;
	UACFGASStatisticsComponent* const Statistics = PlayerPawn != nullptr ? PlayerPawn->FindComponentByClass<UACFGASStatisticsComponent>() : nullptr;
	if (Statistics == nullptr || !Attribute.IsValid())
	{
		UE_LOG(LogPangeaGrantAttribute, Warning, TEXT("%s: no player statistics component or no Attribute set."), *GetName());
		return;
	}

	// The perk RPCs run on the server; a client only shows the message.
	if (PlayerPawn->HasAuthority())
	{
		Statistics->SetAvailablePerks(Statistics->GetAvailablePerks() + Amount);
		Statistics->AssignPerkToPrimaryAttribute(Attribute, Amount);
		UE_LOG(LogPangeaGrantAttribute, Log, TEXT("%s +%d, now %.0f."), *Attribute.ToString(), Amount, Statistics->GetCurrentPrimaryAttributeValue(Attribute));
	}

	PangeaQuestNotifications::Show(PlayerController, Message, 3.0f);
}
