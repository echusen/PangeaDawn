#pragma once

#include "CoreMinimal.h"
#include "Selectors/ACFAIDefaultStateSelector.h"

#include "PangeaCreatureStateSelector.generated.h"

/** ACF's own choice between fight, leash and rest, plus what the creature's senses tell it to do in between. */
UCLASS(meta = (DisplayName = "Pangea Creature State Selector"))
class PANGEASENSESSYSTEM_API UPangeaCreatureStateSelector : public UACFAIDefaultStateSelector
{
	GENERATED_BODY()

public:
	UPangeaCreatureStateSelector();

protected:
	virtual FGameplayTag SelectState_Implementation(float DeltaTime) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Senses", meta = (Categories = "AIState"))
	FGameplayTag InvestigateState;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Senses", meta = (Categories = "AIState"))
	FGameplayTag SearchState;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Senses", meta = (Categories = "AIState"))
	FGameplayTag StalkState;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Senses", meta = (Categories = "AIState"))
	FGameplayTag FleeState;

	/** After a search a creature farther than this from home walks back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Senses", meta = (ClampMin = "0.0", Units = "cm"))
	float StrollDistance = 1000.0f;

private:
	/** State for a creature whose hunt or fight is over. */
	FGameplayTag SelectRestState() const;
};
