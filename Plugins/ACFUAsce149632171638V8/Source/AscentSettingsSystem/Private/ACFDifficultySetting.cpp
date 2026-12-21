// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ACFDifficultySetting.h"

#include "ACFRPGFunctionLibrary.h"
#include "AUTGameUserSettings.h"

#define LOCTEXT_NAMESPACE "ACFSettings"

UACFDifficultySetting::UACFDifficultySetting()
{
    DisplayName = LOCTEXT("Difficulty", "Difficulty");
}

EAUTSettingRow UACFDifficultySetting::GetRowType_Implementation() const
{
    return EAUTSettingRow::EOptions;
}

bool UACFDifficultySetting::IsAvailable_Implementation() const
{
    return UACFRPGFunctionLibrary::GetDifficultyManager(this) != nullptr;
}

TArray<FText> UACFDifficultySetting::GetOptions_Implementation() const
{
    return UACFRPGFunctionLibrary::GetAllDifficultyDisplayNames(bSortByCoefficient);
}

int32 UACFDifficultySetting::GetSelectedOption_Implementation() const
{
    // The names and the tags have to be read with the same sorting, otherwise the index the spinner
    // shows belongs to one order and the tag it applies to another.
    const TArray<FGameplayTag> levels = UACFRPGFunctionLibrary::GetAllDifficultyTags(bSortByCoefficient);
    return levels.IndexOfByKey(UACFRPGFunctionLibrary::GetCurrentDifficultyLevel(this));
}

void UACFDifficultySetting::SetSelectedOption_Implementation(int32 NewIndex)
{
    const TArray<FGameplayTag> levels = UACFRPGFunctionLibrary::GetAllDifficultyTags(bSortByCoefficient);
    if (!levels.IsValidIndex(NewIndex))
    {
        return;
    }
    UACFRPGFunctionLibrary::SetDifficultyLevel(this, levels[NewIndex]);

    // The level is a player setting, so it is remembered in the settings file like the video and
    // audio ones, not in the save game. Only the value is written; the menu flushes the file on its way out.
    UAUTGameUserSettings* settings = GetGameUserSettings();
    if (settings)
    {
        settings->SetPreferredDifficultyLevel(levels[NewIndex]);
    }
}

void UACFDifficultySetting::ApplySetting_Implementation()
{
    // While the game starts there is no world, and so no Difficulty Manager to push it into.
    if (!GetWorld())
    {
        return;
    }

    UAUTGameUserSettings* settings = GetGameUserSettings();
    if (!settings)
    {
        return;
    }

    const FGameplayTag savedLevel = settings->GetPreferredDifficultyLevel();
    if (!savedLevel.IsValid())
    {
        return;
    }
    UACFRPGFunctionLibrary::SetDifficultyLevel(this, savedLevel);
}

#undef LOCTEXT_NAMESPACE
