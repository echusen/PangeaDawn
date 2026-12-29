#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "PangeaProgressionLibrary.generated.h"

class AActor;

/** Shared player feedback of every Pangea feature: experience for actions other than fighting, and HUD notifications. */
UCLASS()
class PANGEACORE_API UPangeaProgressionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Server only. Adds experience to Recipient's ACF leveling component and tells its local player why.
	 * Recipient is a pawn or its controller. Returns false when it has no leveling component or Amount is not positive.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Pangea|Progression")
	static bool AwardExperience(AActor* Recipient, int32 Amount, const FText& Reason);

	/** Shows Message in the ACF notification list when Recipient (a pawn or its controller) belongs to the local player. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Progression")
	static void ShowNotification(const AActor* Recipient, const FText& Message, float Duration = 3.0f);

	/**
	 * Whole points Character has in Attribute, for example UPangeaAttributeSet::Looting. Never below zero, and zero without the
	 * attribute. Companions, skills and equipment all raise the same attribute, so a feature never asks where a bonus comes from.
	 */
	UFUNCTION(BlueprintPure, Category = "Pangea|Progression")
	static int32 GetBonus(const AActor* Character, FGameplayAttribute Attribute);
};
