#pragma once

#include "CoreMinimal.h"
#include "Actions/PangeaGatedAction.h"
#include "PangeaShowNotificationAction.generated.h"

/**
 * Shows a short on-screen message through the ACF UI notification list, such as "Basic axe acquired." (board N0075).
 * Runs for the player whose quest or dialogue executes the node.
 */
UCLASS(Blueprintable,
	BlueprintType,
	EditInlineNew,
	CollapseCategories,
	meta = (DisplayName = "Pangea Show Notification", Keywords = "Prompt Message Toast Quest Dialogue"))
class PANGEAQUESTS_API UPangeaShowNotificationAction : public UPangeaGatedAction
{
	GENERATED_BODY()

protected:
	virtual void ExecuteGatedAction(APlayerController* PlayerController) override;

	/** Text to show. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|Notification")
	FText Message;

	/** Seconds the message stays on screen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|Notification", meta = (ClampMin = "0.1", Units = "s"))
	float Duration = 3.0f;
};
