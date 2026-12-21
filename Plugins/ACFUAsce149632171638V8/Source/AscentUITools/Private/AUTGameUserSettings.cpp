// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "AUTGameUserSettings.h"

#include "AUTSettingApplier.h"
#include <Engine/Engine.h>
#include <Engine/World.h>

void UAUTGameUserSettings::SetToDefaults()
{
    Super::SetToDefaults();

    YSensitivity = 1.f;
    XSensitivity = 1.f;
    bInvertY = false;
    /* Sprint is hold-to-sprint by default; the player can switch it in the Game Settings menu. */
    bToggleSprint = false;
    /* No camera distance picked yet, so the camera keeps the distance it was authored with. */
    CameraDistanceTag = FGameplayTag();
    /* No lock strength picked yet, so the lock keeps the magnetism it was authored with. */
    LockStrengthTag = FGameplayTag();
    PreferredDifficultyLevel = FGameplayTag::RequestGameplayTag(FName("ACF.Difficulty.Normal"));
}

FVector2D UAUTGameUserSettings::GetAxisSensitivity() const
{
    return FVector2D(XSensitivity, YSensitivity);
}

void UAUTGameUserSettings::SetAxisSensitivity(FVector2D axisSensitivity)
{
    XSensitivity = axisSensitivity.X;
    YSensitivity = axisSensitivity.Y;
}

void UAUTGameUserSettings::SetYAxisInverted(bool inYinverted)
{
    bInvertY = inYinverted;
}

void UAUTGameUserSettings::SetToggleSprint(bool inToggleSprint)
{
    bToggleSprint = inToggleSprint;
}

void UAUTGameUserSettings::SetCameraDistanceTag(FGameplayTag inCameraDistanceTag)
{
    CameraDistanceTag = inCameraDistanceTag;
}

void UAUTGameUserSettings::SetLockStrengthTag(FGameplayTag inLockStrengthTag)
{
    LockStrengthTag = inLockStrengthTag;
}

void UAUTGameUserSettings::SetPreferredDifficultyLevel(const FGameplayTag& InDifficulty)
{
    if (PreferredDifficultyLevel != InDifficulty)
    {
        PreferredDifficultyLevel = InDifficulty;
        OnDifficultyPreferenceChanged.Broadcast(InDifficulty);
    }
}

void UAUTGameUserSettings::ApplyRegisteredSettings(UWorld* World)
{
    // This object is created while the engine starts, before the game settings Blueprint has
    // finished loading, so its own copy of Settings To Apply comes out empty. The list is read from
    // the class defaults instead, here, when they are loaded.
    const UAUTGameUserSettings* defaults = GetClass()->GetDefaultObject<UAUTGameUserSettings>();
    if (!defaults)
    {
        return;
    }

    applyWorld = World;
    for (UAUTSettingApplier* registered : defaults->SettingsToApply)
    {
        if (!registered)
        {
            continue;
        }

        // The registered settings are class defaults, which never have a world. A copy owned by
        // this object reaches the world the settings are being applied to.
        UAUTSettingApplier* setting = NewObject<UAUTSettingApplier>(this, registered->GetClass(), NAME_None, RF_Transient, registered);
        if (!setting)
        {
            continue;
        }
        setting->ApplySetting();
    }
    applyWorld.Reset();
}

void UAUTGameUserSettings::ApplySettings(bool bCheckForCommandLineOverrides)
{
    // The registered settings run inside this, through Apply Non Resolution Settings.
    Super::ApplySettings(bCheckForCommandLineOverrides);
    BPApplySettings();
    OnGameSettingsApplied.Broadcast();
}

void UAUTGameUserSettings::ApplyNonResolutionSettings()
{
    Super::ApplyNonResolutionSettings();

    // The game world the apply is for. While the game starts there is none, and the settings that
    // live in the world get their turn when the world has started.
    UWorld* gameWorld = nullptr;
    if (GEngine)
    {
        for (const FWorldContext& context : GEngine->GetWorldContexts())
        {
            UWorld* contextWorld = context.World();
            if (!contextWorld)
            {
                continue;
            }
            if (!contextWorld->IsGameWorld() || !contextWorld->HasBegunPlay())
            {
                continue;
            }
            gameWorld = contextWorld;
            break;
        }
    }
    ApplyRegisteredSettings(gameWorld);
}

void UAUTGameUserSettings::BPApplySettings_Implementation()
{
}
