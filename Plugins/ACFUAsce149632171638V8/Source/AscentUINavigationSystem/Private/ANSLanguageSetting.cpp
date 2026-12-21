// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ANSLanguageSetting.h"

#include "ANSUIPlayerSubsystem.h"
#include <Engine/GameInstance.h>
#include <Engine/World.h>

#define LOCTEXT_NAMESPACE "ANSSettings"

UANSLanguageSetting::UANSLanguageSetting()
{
    DisplayName = LOCTEXT("Language", "Language");
}

EAUTSettingRow UANSLanguageSetting::GetRowType_Implementation() const
{
    return EAUTSettingRow::EOptions;
}

bool UANSLanguageSetting::IsAvailable_Implementation() const
{
    // One language is not a choice, so the row only earns its place from two on.
    return GetCultureCodes().Num() > 1;
}

TArray<FText> UANSLanguageSetting::GetOptions_Implementation() const
{
    TArray<FText> names;
    UANSUIPlayerSubsystem* uiSubsystem = GetUISubsystem();
    if (!uiSubsystem)
    {
        return names;
    }

    const TArray<FString> cultures = GetCultureCodes();
    names.Reserve(cultures.Num());
    for (const FString& culture : cultures)
    {
        names.Add(FText::FromString(uiSubsystem->GetLanguageDisplayName(culture)));
    }
    return names;
}

int32 UANSLanguageSetting::GetSelectedOption_Implementation() const
{
    UANSUIPlayerSubsystem* uiSubsystem = GetUISubsystem();
    if (!uiSubsystem)
    {
        return INDEX_NONE;
    }
    return GetCultureCodes().IndexOfByKey(uiSubsystem->GetGameLanguage());
}

void UANSLanguageSetting::SetSelectedOption_Implementation(int32 NewIndex)
{
    UANSUIPlayerSubsystem* uiSubsystem = GetUISubsystem();
    if (!uiSubsystem)
    {
        return;
    }

    const TArray<FString> cultures = GetCultureCodes();
    if (!cultures.IsValidIndex(NewIndex))
    {
        return;
    }
    // Switches the language without writing the file: the menu flushes once on its way out.
    uiSubsystem->SetGameLanguage(cultures[NewIndex], false);
}

UANSUIPlayerSubsystem* UANSLanguageSetting::GetUISubsystem() const
{
    const UWorld* world = GetWorld();
    if (!world)
    {
        return nullptr;
    }

    UGameInstance* gameInstance = world->GetGameInstance();
    if (!gameInstance)
    {
        return nullptr;
    }
    return gameInstance->GetSubsystem<UANSUIPlayerSubsystem>();
}

TArray<FString> UANSLanguageSetting::GetCultureCodes() const
{
    TArray<FString> cultures;
    UANSUIPlayerSubsystem* uiSubsystem = GetUISubsystem();
    if (!uiSubsystem)
    {
        return cultures;
    }

    cultures = uiSubsystem->GetAvailableGameLanguages();
    // The language the game is actually running in belongs in the list even when the project
    // settings do not mention it, or the menu would have no row to point at.
    cultures.AddUnique(uiSubsystem->GetGameLanguage());
    return cultures;
}

#undef LOCTEXT_NAMESPACE
