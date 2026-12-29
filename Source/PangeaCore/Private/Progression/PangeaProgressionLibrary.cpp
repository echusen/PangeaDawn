#include "Progression/PangeaProgressionLibrary.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "ANSUIPlayerSubsystem.h"
#include "ARSLevelingComponent.h"

bool UPangeaProgressionLibrary::AwardExperience(AActor* Recipient, const int32 Amount, const FText& Reason)
{
	if (!IsValid(Recipient) || !Recipient->HasAuthority() || Amount <= 0)
	{
		return false;
	}

	const AController* const Controller = Cast<AController>(Recipient);
	AActor* const Character = Controller != nullptr ? Controller->GetPawn() : Recipient;
	UARSLevelingComponent* const Leveling = IsValid(Character) ? Character->FindComponentByClass<UARSLevelingComponent>() : nullptr;
	if (Leveling == nullptr)
	{
		return false;
	}

	Leveling->AddExp(Amount);
	ShowNotification(Recipient, FText::Format(NSLOCTEXT("PangeaProgression", "ExperienceGained", "{0}  +{1} XP"), Reason, FText::AsNumber(Amount)));

	return true;
}

void UPangeaProgressionLibrary::ShowNotification(const AActor* Recipient, const FText& Message, const float Duration)
{
	if (!IsValid(Recipient) || Message.IsEmpty())
	{
		return;
	}

	const APawn* const Pawn = Cast<APawn>(Recipient);
	const APlayerController* const PlayerController = Cast<APlayerController>(Pawn != nullptr ? Pawn->GetController() : Recipient);
	// shortcut: a remote client sees nothing when the server calls this; add a client RPC when the game goes online.
	if (PlayerController == nullptr || !PlayerController->IsLocalController())
	{
		return;
	}

	const UGameInstance* const GameInstance = PlayerController->GetGameInstance();
	UANSUIPlayerSubsystem* const UI = GameInstance != nullptr ? GameInstance->GetSubsystem<UANSUIPlayerSubsystem>() : nullptr;
	if (UI != nullptr)
	{
		UI->BroadcastNotification(Message, Duration);
	}
}

int32 UPangeaProgressionLibrary::GetBonus(const AActor* Character, const FGameplayAttribute Attribute)
{
	const UAbilitySystemComponent* const AbilitySystem =
		UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<AActor*>(Character));
	if (AbilitySystem == nullptr || !AbilitySystem->HasAttributeSetForAttribute(Attribute))
	{
		return 0;
	}

	return FMath::Max(0, FMath::FloorToInt32(AbilitySystem->GetNumericAttribute(Attribute)));
}
