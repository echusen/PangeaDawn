#pragma once

#include "CoreMinimal.h"
#include "Actions/PangeaGatedAction.h"
#include "GameplayTagContainer.h"
#include "PangeaGrantPrimaryAttributeAction.generated.h"

/**
 * Raises one of the player's ACF primary attributes for good, as a story reward. For example surviving the Doro ambush
 * raises Strength (board n_731079).
 *
 * ACF only raises primary attributes by spending perk points, so this grants the points and spends them on the
 * attribute in one go; the player's unspent perks stay as they were.
 */
UCLASS(Blueprintable,
	BlueprintType,
	EditInlineNew,
	CollapseCategories,
	meta = (DisplayName = "Pangea Grant Primary Attribute", Keywords = "Strength Stat Reward Attribute Quest Dialogue"))
class PANGEAQUESTS_API UPangeaGrantPrimaryAttributeAction : public UPangeaGatedAction
{
	GENERATED_BODY()

protected:
	virtual void ExecuteGatedAction(APlayerController* PlayerController) override;

	/** Primary attribute to raise, for example RPG.PrimaryAttributes.Strength. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|Reward", meta = (Categories = "RPG.PrimaryAttributes"))
	FGameplayTag Attribute;

	/** Points added to the attribute. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|Reward", meta = (ClampMin = "1"))
	int32 Amount = 1;

	/** Message shown to the player, for example "Your strength has increased." Leave empty for none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|Reward")
	FText Message;
};
