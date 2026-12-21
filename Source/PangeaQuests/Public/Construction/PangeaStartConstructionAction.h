#pragma once

#include "CoreMinimal.h"
#include "Actions/PangeaGatedAction.h"
#include "PangeaStartConstructionAction.generated.h"

class APangeaConstructionSite;

/** Starts building a placed APangeaConstructionSite, for example the palisade when Huscarl says "I'll make a start". */
UCLASS(Blueprintable,
	BlueprintType,
	EditInlineNew,
	CollapseCategories,
	meta = (DisplayName = "Pangea Start Construction", Keywords = "Build Palisade Construction Quest Dialogue"))
class PANGEAQUESTS_API UPangeaStartConstructionAction : public UPangeaGatedAction
{
	GENERATED_BODY()

protected:
	virtual void ExecuteGatedAction(APlayerController* PlayerController) override;

	/** Placed construction site to start. Must be loaded when the action runs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|Construction")
	TSoftObjectPtr<APangeaConstructionSite> ConstructionSite;
};
