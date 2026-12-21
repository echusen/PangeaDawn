// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "AUTSettingEntry.h"

#include "AUTGameUserSettings.h"
#include <Engine/Engine.h>

FText UAUTSettingEntry::GetDisplayName_Implementation() const
{
    return DisplayName;
}

EAUTSettingRow UAUTSettingEntry::GetRowType_Implementation() const
{
    return EAUTSettingRow::EOptions;
}

bool UAUTSettingEntry::IsAvailable_Implementation() const
{
    return true;
}

TArray<FText> UAUTSettingEntry::GetOptions_Implementation() const
{
    return TArray<FText>();
}

int32 UAUTSettingEntry::GetSelectedOption_Implementation() const
{
    return INDEX_NONE;
}

void UAUTSettingEntry::SetSelectedOption_Implementation(int32 NewIndex)
{
}

bool UAUTSettingEntry::IsChecked_Implementation() const
{
    return false;
}

void UAUTSettingEntry::SetChecked_Implementation(bool bNewChecked)
{
}

float UAUTSettingEntry::GetValue_Implementation() const
{
    return 0.f;
}

void UAUTSettingEntry::SetValue_Implementation(float NewValue)
{
}

FSliderConfig UAUTSettingEntry::GetSliderConfig_Implementation() const
{
    return FSliderConfig();
}

UAUTGameUserSettings* UAUTSettingEntry::GetGameUserSettings()
{
    if (!GEngine)
    {
        return nullptr;
    }
    return Cast<UAUTGameUserSettings>(GEngine->GetGameUserSettings());
}

void UAUTSettingEntry::SaveGameUserSettings()
{
    UAUTGameUserSettings* settings = GetGameUserSettings();
    if (settings)
    {
        settings->SaveSettings();
    }
}
