// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "AUTSettingApplier.h"

#include "AUTGameUserSettings.h"

UWorld* UAUTSettingApplier::GetWorld() const
{
    // Class defaults and archetypes live outside any world, and saying otherwise makes the editor
    // try to run world code on them.
    if (HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
    {
        return nullptr;
    }

    UObject* applierOuter = GetOuter();
    if (!applierOuter)
    {
        return nullptr;
    }

    // Registered on the game settings, the world is the one the settings are being applied to.
    // Anywhere else - a settings page - it is the world of whatever owns it.
    const UAUTGameUserSettings* settings = Cast<UAUTGameUserSettings>(applierOuter);
    if (settings)
    {
        return settings->GetApplyWorld();
    }
    return applierOuter->GetWorld();
}

void UAUTSettingApplier::ApplySetting_Implementation()
{
}
