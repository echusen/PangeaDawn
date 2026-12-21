// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "AGSAction.h"
#include "CoreMinimal.h"

#include "ACFStartWorldDialogueAction.generated.h"

class AActor;
class UADSWorldDialogue;

/** Plays a world dialogue on the actor that owns this node. The dialogue is instanced under that same actor,
 * so the dialogue's own owner is the owner of the node and its actions, conditions and camera resolve to it. */
UCLASS(Blueprintable, BlueprintType, EditInlineNew, HideCategories = ("DoNotShow"), CollapseCategories,
    meta = (DisplayName = "ACF Start World Dialogue", Keywords = "Dialogue World Start Play Bark Quest"))
class ASCENTGRAPHINTEGRATIONS_API UACFStartWorldDialogueAction : public UAGSAction {
    GENERATED_BODY()

public:
    /** Starts the world dialogue with the owner of this node as its speaker. Returns false when this graph has
     * no owning actor, when the dialogue cannot be loaded, when it is already playing, or when the owner has no
     * dialogue participant component. */
    UFUNCTION(BlueprintCallable, Category = "ACF", meta = (DisplayName = "Start World Dialogue", ToolTip = "Starts the world dialogue on the actor that owns this node. The dialogue instance lives under that actor, so the dialogue and the node share the same owner. Returns false when there is no owning actor, the dialogue cannot be loaded, it is already playing, or the owner has no ADS dialogue participant component."))
    bool StartWorldDialogue();

protected:
    virtual void ExecuteAction_Implementation(APlayerController* playerController, UAGSGraphNode* nodeOwner) override;

    /** World dialogue to play. The asset is instanced at runtime, so it keeps no state of the conversation. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    TSoftObjectPtr<UADSWorldDialogue> WorldDialogue;

    /** Speakers other than the owner of this node, needed when the conversation has more than one voice.
     * Each one must already be loaded and carry an ADS dialogue participant component. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
    TArray<TSoftObjectPtr<AActor>> AdditionalParticipants;

private:
    /** Instance of the dialogue asset created under the owning actor, reused when this node plays again. */
    UPROPERTY(Transient)
    TObjectPtr<UADSWorldDialogue> DialogueInstance;

    /** Returns the instance created under the owning actor, duplicating the asset the first time. */
    UADSWorldDialogue* GetOrCreateDialogueInstance(AActor* ownerActor);
};
