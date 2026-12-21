#pragma once

#include "CoreMinimal.h"
#include "Actions/PangeaGatedAction.h"
#include "PangeaPlayWorldDialogueAction.generated.h"

class UADSWorldDialogue;

/**
 * Plays a world dialogue (bark) voiced by the player and every other character it names.
 *
 * ACF's own play-world-dialogue action takes one placed speaker, so it cannot voice the player or a three-person bark
 * such as the party's ambush cries (board N0070 to N0072). This action passes the player's own pawn (ADS may still
 * hold a stale "Player" registration from an earlier session) plus every registered participant the dialogue's nodes
 * name. ACF's world-dialogue widget shows one bark at a time, so Delay can hold a bark back behind another one.
 */
UCLASS(Blueprintable,
	BlueprintType,
	EditInlineNew,
	CollapseCategories,
	meta = (DisplayName = "Pangea Play World Dialogue", Keywords = "Bark World Dialogue Quest"))
class PANGEAQUESTS_API UPangeaPlayWorldDialogueAction : public UPangeaGatedAction
{
	GENERATED_BODY()

protected:
	virtual void ExecuteGatedAction(APlayerController* PlayerController) override;

	/** World dialogue to play. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|Dialogue")
	TObjectPtr<UADSWorldDialogue> WorldDialogue;

	/** Seconds to wait before the dialogue starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|Dialogue", meta = (ClampMin = "0.0", Units = "s"))
	float Delay = 0.0f;

private:
	void StartDialogue(TWeakObjectPtr<APlayerController> WeakPlayerController) const;

	FTimerHandle DelayTimer;
};
