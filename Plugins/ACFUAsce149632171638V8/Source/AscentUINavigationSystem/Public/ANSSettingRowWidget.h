// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "ANSNavWidget.h"
#include "AUTSettingEntry.h"
#include "CoreMinimal.h"

#include "ANSSettingRowWidget.generated.h"

/**
 * One line of a settings page: a label and the control that drives it. There is one of these per
 * kind of control, not one per setting - the setting itself is the Entry, and the row only has to
 * show it and hand changes back to it.
 *
 * Subclass it in Blueprint around an existing control (spinner, checkbox, slider), fill the control
 * in On Setup Row from the Entry, and call Apply from the control's own changed event.
 */
UCLASS(Abstract)
class ASCENTUINAVIGATIONSYSTEM_API UANSSettingRowWidget : public UANSNavWidget {
    GENERATED_BODY()

public:
    /** The setting this row shows. Set by the settings page, before On Setup Row. */
    UFUNCTION(BlueprintPure, Category = "ACF|Settings")
    UAUTSettingEntry* GetEntry() const { return Entry; }

    /** Points the row at a setting and asks it to show its current value. Called by the page. */
    UFUNCTION(BlueprintCallable, Category = "ACF|Settings")
    void SetupRow(UAUTSettingEntry* InEntry);

    /**
     * Fill the control from the Entry here: its label, and whichever of options / checked / value
     * the control uses. Showing a value must not write it back, so set the control without firing
     * its changed event, or ignore that first change.
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "ACF|Settings", meta = (DisplayName = "On Setup Row"))
    void OnSetupRow();

protected:
    UPROPERTY(BlueprintReadOnly, Transient, Category = "ACF|Settings")
    TObjectPtr<UAUTSettingEntry> Entry;
};
