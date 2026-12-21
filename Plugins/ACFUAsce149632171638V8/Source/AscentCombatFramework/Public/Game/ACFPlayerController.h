// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "Actors/ACFCharacter.h"
#include "CoreMinimal.h"
#include <GameFramework/PlayerController.h>
#include <GameplayTagContainer.h>

#include "ACFPlayerController.generated.h"

class UACFCameraInputComponent;
class UACFQuickSlotComponent;
class UACFTeamComponent;
class UALSLoadAndSaveComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPossessedCharacterChanged, const class APawn*, pawn);


/**
 * Custom PlayerController for ACF framework.
 * Handles possession logic, camera input tracking, and team assignment.
 */
UCLASS()
class ASCENTCOMBATFRAMEWORK_API AACFPlayerController : public APlayerController, public IACFEntityInterface, public IGenericTeamAgentInterface {
    GENERATED_BODY()

public:
    AACFPlayerController();

    /**
     * Returns the currently possessed ACFCharacter
     * @return Pointer to the currently possessed AACFCharacter, or nullptr if none
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    FORCEINLINE class AACFCharacter* GetPossessedACFCharacter() const { return PossessedCharacter; }

    /**
     * Returns the current accumulated camera rotation input
     * @return Current camera input rotation
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    FORCEINLINE FRotator GetCameraInput() const { return RotationInput; }

    /**
     * Returns the seconds elapsed since the last camera input
     * @return Seconds since last camera movement input
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    FORCEINLINE float GetSecondsFromLastCameraInput() const { return secondsFromLastCameraInput; }

    /**
     * Returns the X axis camera sensitivity
     * @return Float representing horizontal sensitivity
     */
    UFUNCTION(BlueprintPure, BlueprintNativeEvent, Category = ACF)
    float GetXSensitivity() const;

    /**
     * Returns the Y axis camera sensitivity
     * @return Float representing vertical sensitivity
     */
    UFUNCTION(BlueprintPure, BlueprintNativeEvent, Category = ACF)
    float GetYSensitivity() const;

    /**
     * Returns the local camera turn-rate component
     * @return Pointer to the camera input component
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    FORCEINLINE UACFCameraInputComponent* GetCameraInputComponent() const { return CameraInputComponent; }

    /**
     * Keeps the camera on the provided actor, ignoring the camera target the possession would pick.
     * Used, for instance, to stay on the rider while riding a mount that doesn't take the camera.
     * The camera target is a local matter: this is not replicated, every machine owning this
     * controller has to set its own override.
     * @param inCameraTarget Actor the camera has to follow. Passing nullptr clears the override
     * @param blendTime Seconds used to blend to the new camera target
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void SetCameraTargetOverride(AActor* inCameraTarget, float blendTime = 0.f);

    /**
     * Removes the camera target override and brings the camera back on the possessed pawn.
     * @param blendTime Seconds used to blend back to the possessed pawn
     */
    UFUNCTION(BlueprintCallable, Category = ACF)
    void ClearCameraTargetOverride(float blendTime = 0.f);

    /**
     * Returns the actor the camera is forced on, if any
     * @return The overridden camera target, or nullptr when the possessed pawn is used
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    FORCEINLINE AActor* GetCameraTargetOverride() const { return cameraTargetOverride.Get(); }

    /**
     * Returns the component holding the quick slot assignments of this player
     * @return Pointer to the quick slot component
     */
    UFUNCTION(BlueprintPure, Category = ACF)
    FORCEINLINE UACFQuickSlotComponent* GetQuickSlotComponent() const { return QuickSlotComponent; }

    /**
     * Called when the possessed character changes
     */
    UPROPERTY(BlueprintAssignable, Category = ACF)
    FOnPossessedCharacterChanged OnPossessedCharacterChanged;

    /// <summary>
    /// /Combat Team Interface
    /// </summary>

    // IACFEntityInterface - Main implementation (source of truth)
    virtual FGameplayTag GetEntityCombatTeam_Implementation() const override;
    virtual void AssignTeamToEntity_Implementation(FGameplayTag inCombatTeam) override;

    // IGenericTeamAgentInterface - Read from TeamComponent
    virtual FGenericTeamId GetGenericTeamId() const override;
    virtual void SetGenericTeamId(const FGenericTeamId& TeamID) override;
    virtual ETeamAttitude::Type GetTeamAttitudeTowards(const AActor& OtherTeam) const override;

    /// <summary>
    /// /End Combat Team Entity
    /// </summary>

protected:
    /**
     * Called when the possessed pawn dies
     */
    UFUNCTION(BlueprintNativeEvent, Category = ACF)
    void OnPossessedPawnDeath();

    UPROPERTY(BlueprintReadOnly, Category = ACF)
    TObjectPtr<AACFCharacter> PossessedCharacter;

    /** Local camera turn rates. Does not apply input or replicate. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = ACF)
    TObjectPtr<UACFCameraInputComponent> CameraInputComponent;

    /** Quick slot assignments of this player. Server authoritative, replicated to the owner and saved. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = ACF)
    TObjectPtr<UACFQuickSlotComponent> QuickSlotComponent;

    /**
     * Lets the save system collect the savable components of this controller.
     * The savable interface of the controller is implemented in Blueprint by the ACF
     * controller Blueprint, and a Blueprint implementation replaces the native one, so the
     * component list of this component is the only source a native component can add to.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = ACF)
    TObjectPtr<UALSLoadAndSaveComponent> LoadAndSaveComponent;

    // Called when the game starts
    virtual void BeginPlay() override;

    // Called every frame
    virtual void Tick(float DeltaSeconds) override;

    // Called when a new pawn is possessed
    virtual void OnPossess(APawn* aPawn) override;

    // Enables or disables components on the possessed character
    void EnableCharacterComponents(bool bEnabled);

    // Called when the pawn is unpossessed
    virtual void OnUnPossess() override;

    // Picks the camera target after a possession: redirected to the override, when one is active
    virtual void AutoManageActiveCameraTarget(AActor* SuggestedTarget) override;

    IACFEntityInterface* PossessedEntity;

private:
    /** Actor the camera is forced on. Local only, never replicated. */
    TWeakObjectPtr<AActor> cameraTargetOverride;

    float secondsFromLastCameraInput = 0.f;

    FDateTime lastInput;

    void HandleNewEntityPossessed();

	virtual void OnRep_Pawn() override;
};
