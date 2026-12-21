// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "AUTSettingEntry.h"
#include "CoreMinimal.h"

#include "ACFDifficultySetting.generated.h"

/**
 * Difficulty level, as the list of levels in the Difficulty Scaling table. The row is left out of
 * the menu when the GameState has no Difficulty Manager, so a game that does not scale difficulty
 * does not have to hide anything by hand.
 */
UCLASS(meta = (DisplayName = "Difficulty"))
class ASCENTSETTINGSSYSTEM_API UACFDifficultySetting : public UAUTSettingEntry {
    GENERATED_BODY()

public:
    UACFDifficultySetting();

    virtual EAUTSettingRow GetRowType_Implementation() const override;
    virtual bool IsAvailable_Implementation() const override;
    virtual TArray<FText> GetOptions_Implementation() const override;
    virtual int32 GetSelectedOption_Implementation() const override;
    virtual void SetSelectedOption_Implementation(int32 NewIndex) override;

    /** Registered on the game settings, this puts the level saved in the settings file back on the Difficulty Manager on every apply. */
    virtual void ApplySetting_Implementation() override;

protected:
    /**
     * Sorts the levels from easiest to hardest by their scaling coefficient instead of keeping the
     * row order of the Difficulty Scaling table.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ACF|Settings")
    bool bSortByCoefficient = false;
};
