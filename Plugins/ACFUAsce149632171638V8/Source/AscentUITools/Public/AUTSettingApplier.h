// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"

#include "AUTSettingApplier.generated.h"

/**
 * A setting that has something to push into the game when settings are applied, whether it is a
 * player choice that lives in the world (a camera distance, a lock strength) or anything else a
 * game wants done on Apply. Add one to Settings To Apply on the game settings Blueprint and its
 * Apply Setting runs every time the game settings are applied, and again whenever a game world has
 * started, since a world forgets what was pushed into the one before it.
 *
 * Its world is the game world being applied to, and none while the game starts, before any world
 * exists, so an override that needs the world checks Get World first.
 */
UCLASS(Abstract, Blueprintable, BlueprintType, EditInlineNew, DefaultToInstanced, CollapseCategories)
class ASCENTUITOOLS_API UAUTSettingApplier : public UObject {
    GENERATED_BODY()

public:
    /** The game world the settings are being applied to, null when there is none yet. */
    virtual UWorld* GetWorld() const override;

    /** The game settings were applied, or a game world has started: push what this setting holds to where it belongs. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "ACF|Settings")
    void ApplySetting();
    virtual void ApplySetting_Implementation();
};
