// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "AUTSettingEntry.h"
#include "CoreMinimal.h"

#include "ACFLockStrengthSetting.generated.h"

/**
 * How hard the camera holds on a locked target, as the list of strengths the targeting component of
 * the local player offers in its Lock Strength Options. The row is left out of the menu when the
 * player has no targeting component, or it offers no strength to pick.
 */
UCLASS(meta = (DisplayName = "Lock Strength"))
class ASCENTSETTINGSSYSTEM_API UACFLockStrengthSetting : public UAUTSettingEntry {
    GENERATED_BODY()

public:
    UACFLockStrengthSetting();

    virtual EAUTSettingRow GetRowType_Implementation() const override;
    virtual bool IsAvailable_Implementation() const override;
    virtual TArray<FText> GetOptions_Implementation() const override;
    virtual int32 GetSelectedOption_Implementation() const override;
    virtual void SetSelectedOption_Implementation(int32 NewIndex) override;

    /**
     * Puts the lock back on the strength the player picked in an earlier session. Registered on the
     * game settings, it runs on every apply, because the targeting module does not remember the
     * choice by itself.
     */
    virtual void ApplySetting_Implementation() override;

private:
    /** The targeting component of the local player, on its controller or its pawn; null when there is none. */
    class UATSTargetingComponent* GetTargetingComponent() const;
};
