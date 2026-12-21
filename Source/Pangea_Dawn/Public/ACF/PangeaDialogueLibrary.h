#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "PangeaDialogueLibrary.generated.h"

class AActor;

/**
 * Dialogue helpers for ACF NPCs. Vendor ADS and ACF code stay unmodified.
 *
 * ACF_NPC_BP starts its dialogue with only the interacting pawn and itself. ADS resolves a node's speaker from the
 * participants passed at start, so a line spoken by a third character (Huscarl in the Elder's CS4) finds no speaker
 * and the dialogue stalls on it.
 */
UCLASS()
class PANGEA_DAWN_API UPangeaDialogueLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    /**
     * Participants for a dialogue started by Interactor on DialogueOwner: both of them first, then every other
     * character that speaks in one of DialogueOwner's dialogues (initial, runtime and current objective dialogue)
     * and is registered with the ADS dialogue subsystem, so it exists in the world.
     * Pass the result to the ACF dialogue component's StartDialogue.
     */
    UFUNCTION(BlueprintCallable, Category = "Pangea|Dialogue", meta = (DefaultToSelf = "DialogueOwner"))
    static TArray<AActor*> GatherDialogueParticipants(AActor* Interactor, AActor* DialogueOwner);
};
