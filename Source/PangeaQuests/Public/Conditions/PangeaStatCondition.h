#pragma once

#include "CoreMinimal.h"
#include "AGSCondition.h"

#include "Progression/PangeaStatLibrary.h"

#include "PangeaStatCondition.generated.h"

/**
 * Passes when the player has at least Minimum points in a stat. Use it on dialogue answers that need, for example,
 * Persuasion or Intimidation, and on quest nodes.
 */
UCLASS(Blueprintable, BlueprintType, EditInlineNew, CollapseCategories, meta = (DisplayName = "Pangea Stat", Keywords = "Attribute Persuasion Intimidation Skill Check Dialogue"))
class PANGEAQUESTS_API UPangeaStatCondition : public UAGSCondition
{
	GENERATED_BODY()

protected:
	virtual bool VerifyCondition_Implementation(APlayerController* PlayerController) const override;

	/** Stat to check, with all bonuses. Intimidation also counts the harsh answers the player gave in the story. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|Stat")
	EPangeaStat Stat = EPangeaStat::Persuasion;

	/** Points the player needs. A new player has 10 in Persuasion and Dexterity and 24 in Intelligence. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|Stat")
	float Minimum = 15.0f;
};
