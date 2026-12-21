// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "AUTSettingsRestoreSubsystem.h"

#include "AUTGameUserSettings.h"
#include <Engine/Engine.h>
#include <Engine/World.h>

bool UAUTSettingsRestoreSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    if (!Super::ShouldCreateSubsystem(Outer))
    {
        return false;
    }

    // Only a world a player plays in: editor previews and a dedicated server have no local player
    // whose choices could be put back.
    const UWorld* world = Cast<UWorld>(Outer);
    if (!world)
    {
        return false;
    }
    if (!world->IsGameWorld())
    {
        return false;
    }
    return world->GetNetMode() != NM_DedicatedServer;
}

void UAUTSettingsRestoreSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // The world's own begin play comes before the game mode starts, so the actors a setting is
    // pushed into would not have begun play yet, and the camera manager resets its distance when
    // it does. This delegate fires after the game mode has started.
    UWorld* world = GetWorld();
    if (!world)
    {
        return;
    }
    worldBeginPlayHandle = world->OnWorldBeginPlay.AddUObject(this, &UAUTSettingsRestoreSubsystem::RestoreSavedSettings);
}

void UAUTSettingsRestoreSubsystem::Deinitialize()
{
    UWorld* world = GetWorld();
    if (world && worldBeginPlayHandle.IsValid())
    {
        world->OnWorldBeginPlay.Remove(worldBeginPlayHandle);
    }
    worldBeginPlayHandle.Reset();

    Super::Deinitialize();
}

void UAUTSettingsRestoreSubsystem::RestoreSavedSettings()
{
    if (!GEngine)
    {
        return;
    }

    // Which settings there are, and what each one does, is the game settings' own business: this
    // only tells them that a world is ready for them.
    UAUTGameUserSettings* settings = Cast<UAUTGameUserSettings>(GEngine->GetGameUserSettings());
    if (!settings)
    {
        return;
    }
    settings->ApplyRegisteredSettings(GetWorld());
}
