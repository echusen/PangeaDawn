#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "PangeaWorldDialogueLibrary.generated.h"

class APlayerController;
class UADSWorldDialogue;

/** Plays world dialogues (barks) for quest actions and for actors in the level. */
UCLASS()
class PANGEAQUESTS_API UPangeaWorldDialogueLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Plays WorldDialogue voiced by the pawn of PlayerController and every registered participant its nodes name.
	 * Returns false when there is no pawn or dialogue, or when ADS refuses to start it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Dialogue")
	static bool PlayWorldDialogue(APlayerController* PlayerController, UADSWorldDialogue* WorldDialogue);
};
