// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "AUTSettingEntry.h"
#include "AUTTypes.h"
#include "CoreMinimal.h"

#include "AUTGameUserSettingEntries.generated.h"

/**
 * Look sensitivity for one axis. Use two of them, one per axis, to get the pair of sliders every
 * game menu has.
 */
UCLASS(meta = (DisplayName = "Axis Sensitivity"))
class ASCENTUITOOLS_API UAUTAxisSensitivitySetting : public UAUTSettingEntry {
    GENERATED_BODY()

public:
    UAUTAxisSensitivitySetting();

    virtual EAUTSettingRow GetRowType_Implementation() const override;
    virtual float GetValue_Implementation() const override;
    virtual void SetValue_Implementation(float NewValue) override;
    virtual FSliderConfig GetSliderConfig_Implementation() const override;

protected:
    /** False drives the horizontal axis, true the vertical one. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ACF|Settings")
    bool bVerticalAxis = false;

    /** Range and step of the slider. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ACF|Settings")
    FSliderConfig SliderConfig;
};

/** Whether looking up pushes the camera down. */
UCLASS(meta = (DisplayName = "Invert Y Axis"))
class ASCENTUITOOLS_API UAUTInvertYSetting : public UAUTSettingEntry {
    GENERATED_BODY()

public:
    UAUTInvertYSetting();

    virtual EAUTSettingRow GetRowType_Implementation() const override;
    virtual bool IsChecked_Implementation() const override;
    virtual void SetChecked_Implementation(bool bNewChecked) override;
};

/** Whether sprint is a toggle rather than a button to hold. */
UCLASS(meta = (DisplayName = "Sprint Toggle"))
class ASCENTUITOOLS_API UAUTSprintToggleSetting : public UAUTSettingEntry {
    GENERATED_BODY()

public:
    UAUTSprintToggleSetting();

    virtual EAUTSettingRow GetRowType_Implementation() const override;
    virtual bool IsChecked_Implementation() const override;
    virtual void SetChecked_Implementation(bool bNewChecked) override;
};
