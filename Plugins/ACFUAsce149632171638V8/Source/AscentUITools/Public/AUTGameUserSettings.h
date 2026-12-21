// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "AUTSettingApplier.h"
#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "GameplayTagContainer.h"
#include "Sound/SoundClass.h"
#include "UObject/NoExportTypes.h"

#include "AUTGameUserSettings.generated.h"

class UWorld;


/**
 *
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSettingsApplied);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDifficultyPreferenceChanged, FGameplayTag, NewDifficulty);

UCLASS(BlueprintType, Blueprintable)
class ASCENTUITOOLS_API UAUTGameUserSettings : public UGameUserSettings {
    GENERATED_BODY()

public:
    UAUTGameUserSettings() {};

    virtual void SetToDefaults() override;

    UPROPERTY(BlueprintAssignable, Category = Settings)
    FOnSettingsApplied OnGameSettingsApplied;

    UPROPERTY(BlueprintAssignable, Category = "Settings|Gameplay")
    FOnDifficultyPreferenceChanged OnDifficultyPreferenceChanged;

    UFUNCTION(BlueprintPure, Category = "Settings|Gameplay")
    FGameplayTag GetPreferredDifficultyLevel() const { return PreferredDifficultyLevel; }

    UFUNCTION(BlueprintCallable, Category = "Settings|Gameplay")
    void SetPreferredDifficultyLevel(const FGameplayTag& InDifficulty);

    /*Gets Mouse and Gamepad Sensitivity*/
    UFUNCTION(BlueprintPure, Category = Settings)
    FVector2D GetAxisSensitivity() const;

    /*Sets Mouse and Gamepad Sensitivity*/
    UFUNCTION(BlueprintCallable, Category = Settings)
    void SetAxisSensitivity(FVector2D axisSensitivity);

    /*Gets if Y axis should be inverted*/
    UFUNCTION(BlueprintPure, Category = Settings)
    bool GetIsYAxisInverted() const
    {
        return bInvertY;
    }

    /*Sets if Y axis should be inverted*/
    UFUNCTION(BlueprintCallable, Category = Settings)
    void SetYAxisInverted(bool inYinverted);

    /*Gets An Array of volumes for audio channels*/
    UFUNCTION(BlueprintPure, Category = Settings)
    TArray<float> GetAudioVolumeLevels() const
    {
        return AudioVolumeLevels;
    }

    /*Sets An Array of volumes for audio channels*/
    UFUNCTION(BlueprintCallable, Category = Settings)
    void SetAudioVolumeLevels(const TArray<float>& inAudioLevels)
    {
        AudioVolumeLevels = inAudioLevels;
    }

    UFUNCTION(BlueprintPure, Category = Settings)
    bool GetToggleSprint() const { return bToggleSprint; }

    UFUNCTION(BlueprintCallable, Category = Settings)
    void SetToggleSprint(bool inToggleSprint);

    /**
     * Which of the camera distances offered by the camera manager the player picked, by the tag it
     * has in its Camera Distances list. Empty means the player never chose one, so the camera keeps
     * the distance it was authored with. Set it through the camera manager's Set Camera Distance,
     * which also moves the camera.
     */
    UFUNCTION(BlueprintPure, Category = Settings)
    FGameplayTag GetCameraDistanceTag() const { return CameraDistanceTag; }

    UFUNCTION(BlueprintCallable, Category = Settings)
    void SetCameraDistanceTag(FGameplayTag inCameraDistanceTag);

    /**
     * Which of the lock strengths offered by the targeting component the player picked, by the tag
     * it has in its Lock Strength Options list. Empty means the player never chose one, so the lock
     * keeps the magnetism it was authored with.
     */
    UFUNCTION(BlueprintPure, Category = Settings)
    FGameplayTag GetLockStrengthTag() const { return LockStrengthTag; }

    UFUNCTION(BlueprintCallable, Category = Settings)
    void SetLockStrengthTag(FGameplayTag inLockStrengthTag);

    /**
     * Runs Apply Setting on every setting in Settings To Apply. This happens by itself when the game
     * starts and whenever the game settings are applied, exactly like the video settings, and a game
     * world calls it once it has started so the choices that live in the world are put back into
     * it. All of it reads the settings file, never a save game. World is the game world they apply
     * to, null when there is none yet.
     */
    UFUNCTION(BlueprintCallable, Category = "ACF|Settings")
    void ApplyRegisteredSettings(UWorld* World);

    /** The game world the registered settings are being applied to, null outside of ApplyRegisteredSettings. */
    UWorld* GetApplyWorld() const { return applyWorld.Get(); }

protected:
    virtual void ApplySettings(bool bCheckForCommandLineOverrides) override;

    /** The one place the engine applies everything that is not the resolution, when the game starts as well as on every apply, so the registered settings are run from here. */
    virtual void ApplyNonResolutionSettings() override;

    UPROPERTY(config)
    TArray<float> AudioVolumeLevels;

    UPROPERTY(config)
    float XSensitivity;

    UPROPERTY(config)
    float YSensitivity;

    UPROPERTY(config)
    bool bInvertY;

    UPROPERTY(config)
    bool bToggleSprint;

    UPROPERTY(config)
    FGameplayTag CameraDistanceTag;

    UPROPERTY(config)
    FGameplayTag LockStrengthTag;

    /** The settings this game registers: each one has its Apply Setting called on every apply. Fill it in on the game settings Blueprint; it is always read from the class defaults. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Instanced, Category = "ACF|Settings")
    TArray<TObjectPtr<UAUTSettingApplier>> SettingsToApply;

    TWeakObjectPtr<UWorld> applyWorld;

    UPROPERTY(config)
    FGameplayTag PreferredDifficultyLevel;

    UFUNCTION(BlueprintNativeEvent, Category = Settings)
    void BPApplySettings();
};
