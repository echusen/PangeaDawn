#pragma once

#include "CoreMinimal.h"
#include "AGSAction.h"
#include "GameplayTagContainer.h"
#include "PangeaGatedAction.generated.h"

/**
 * Base for Pangea quest and dialogue actions that may depend on a world-state flag.
 *
 * AQS cannot join two branches back into one node, so a quest that differs by an earlier choice stays one straight
 * line and its nodes skip work instead. For example the axe search plays "no axe here" and the Doro ambush only while
 * ScaredWomanReassured is not set. Subclasses implement ExecuteGatedAction.
 */
UCLASS(Abstract, EditInlineNew, CollapseCategories)
class PANGEAQUESTS_API UPangeaGatedAction : public UAGSAction
{
	GENERATED_BODY()

public:
	/** True when the flags allow the action to run now. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Gate")
	bool PassesGate() const;

protected:
	virtual void ExecuteAction_Implementation(APlayerController* PlayerController, UAGSGraphNode* InNodeOwner) override final;

	/** Runs the action. Called only when PassesGate is true. */
	virtual void ExecuteGatedAction(APlayerController* PlayerController) PURE_VIRTUAL(UPangeaGatedAction::ExecuteGatedAction, );

	/** When this world-state flag is set, the action does nothing. Leave empty to always run. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|Gate", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag SkipWhenSet;

	/** When not empty, the action runs only while this world-state flag is set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pangea|Gate", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag RunOnlyWhenSet;
};
