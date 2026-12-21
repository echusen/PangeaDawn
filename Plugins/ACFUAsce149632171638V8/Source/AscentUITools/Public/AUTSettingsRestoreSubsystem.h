// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "AUTSettingsRestoreSubsystem.generated.h"

/**
 * Tells the game settings that a world has just started playing. Settings that live in the world -
 * the camera distance, the lock strength - are lost every time the world is rebuilt, and the
 * systems they belong to know nothing about where settings are stored. So once a game world has
 * begun play, this has the game settings run Apply Setting on every setting registered in Settings
 * To Apply, and each one pushes its saved value where it belongs. Nothing has to be wired in the
 * player controller, and a setting registered later is restored without touching anything here.
 */
UCLASS()
class ASCENTUITOOLS_API UAUTSettingsRestoreSubsystem : public UWorldSubsystem {
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

private:
    /** Runs once the game mode has started the world and every actor in it has begun play. */
    void RestoreSavedSettings();

    FDelegateHandle worldBeginPlayHandle;
};
