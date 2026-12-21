#pragma once

#include "CoreMinimal.h"
#include "AGSAction.h"
#include "GameplayTagContainer.h"
#include "PangeaSetWorldStateAction.generated.h"

/** How UPangeaSetWorldStateAction changes its key. */
UENUM(BlueprintType)
enum class EPangeaWorldStateOperation : uint8
{
	/** Replaces the value. Use 1 to raise a flag and 0 to clear it. */
	Set,

	/** Adds the value to the current one, for counters. */
	Add
};

/**
 * Writes a world-state flag or counter (UPangeaWorldStateSubsystem) when a dialogue or quest node runs.
 *
 * Put it on a dialogue line or answer to remember a choice (N0080 answer 2 sets PartyHelpsConstruction), or on a quest
 * node to record an outcome.
 */
UCLASS(Blueprintable,
	BlueprintType,
	EditInlineNew,
	CollapseCategories,
	meta = (DisplayName = "Pangea Set World State", Keywords = "Flag Counter Variable Choice Quest Dialogue"))
class PANGEAQUESTS_API UPangeaSetWorldStateAction : public UAGSAction
{
	GENERATED_BODY()

protected:
	virtual void ExecuteAction_Implementation(APlayerController* PlayerController, UAGSGraphNode* InNodeOwner) override;

	/** World-state key to change. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|World State", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag Key;

	/** Set replaces the value; Add adds to it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|World State")
	EPangeaWorldStateOperation Operation = EPangeaWorldStateOperation::Set;

	/** Value to set or add. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|World State")
	int32 Value = 1;
};
