// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "AUTGameUserSettingEntries.h"

#include "AUTGameUserSettings.h"

#define LOCTEXT_NAMESPACE "AUTSettings"

UAUTAxisSensitivitySetting::UAUTAxisSensitivitySetting()
{
    DisplayName = LOCTEXT("AxisSensitivity", "Sensitivity");
    SliderConfig.MinValue = 0.f;
    SliderConfig.MaxValue = 1.f;
    SliderConfig.DefaultValue = 1.f;
    SliderConfig.StepSize = 0.1f;
}

EAUTSettingRow UAUTAxisSensitivitySetting::GetRowType_Implementation() const
{
    return EAUTSettingRow::ENumber;
}

float UAUTAxisSensitivitySetting::GetValue_Implementation() const
{
    UAUTGameUserSettings* settings = GetGameUserSettings();
    if (!settings)
    {
        return SliderConfig.DefaultValue;
    }

    const FVector2D sensitivity = settings->GetAxisSensitivity();
    return bVerticalAxis ? sensitivity.Y : sensitivity.X;
}

void UAUTAxisSensitivitySetting::SetValue_Implementation(float NewValue)
{
    UAUTGameUserSettings* settings = GetGameUserSettings();
    if (!settings)
    {
        return;
    }

    // Both axes travel together through one setter, so the other one has to be carried over.
    FVector2D sensitivity = settings->GetAxisSensitivity();
    if (bVerticalAxis)
    {
        sensitivity.Y = NewValue;
    }
    else
    {
        sensitivity.X = NewValue;
    }
    settings->SetAxisSensitivity(sensitivity);
}

FSliderConfig UAUTAxisSensitivitySetting::GetSliderConfig_Implementation() const
{
    return SliderConfig;
}

UAUTInvertYSetting::UAUTInvertYSetting()
{
    DisplayName = LOCTEXT("InvertYAxis", "Invert Y Axis");
}

EAUTSettingRow UAUTInvertYSetting::GetRowType_Implementation() const
{
    return EAUTSettingRow::EToggle;
}

bool UAUTInvertYSetting::IsChecked_Implementation() const
{
    UAUTGameUserSettings* settings = GetGameUserSettings();
    return settings ? settings->GetIsYAxisInverted() : false;
}

void UAUTInvertYSetting::SetChecked_Implementation(bool bNewChecked)
{
    UAUTGameUserSettings* settings = GetGameUserSettings();
    if (!settings)
    {
        return;
    }

    settings->SetYAxisInverted(bNewChecked);
}

UAUTSprintToggleSetting::UAUTSprintToggleSetting()
{
    DisplayName = LOCTEXT("SprintToggle", "Sprint Toggle");
}

EAUTSettingRow UAUTSprintToggleSetting::GetRowType_Implementation() const
{
    return EAUTSettingRow::EToggle;
}

bool UAUTSprintToggleSetting::IsChecked_Implementation() const
{
    UAUTGameUserSettings* settings = GetGameUserSettings();
    return settings ? settings->GetToggleSprint() : false;
}

void UAUTSprintToggleSetting::SetChecked_Implementation(bool bNewChecked)
{
    UAUTGameUserSettings* settings = GetGameUserSettings();
    if (!settings)
    {
        return;
    }

    settings->SetToggleSprint(bNewChecked);
}

#undef LOCTEXT_NAMESPACE
