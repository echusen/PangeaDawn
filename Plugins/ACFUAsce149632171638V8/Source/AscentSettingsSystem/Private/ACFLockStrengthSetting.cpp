// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ACFLockStrengthSetting.h"

#include "ATSTargetingComponent.h"
#include "AUTGameUserSettings.h"
#include <GameFramework/Pawn.h>
#include <GameFramework/PlayerController.h>
#include <Kismet/GameplayStatics.h>

#define LOCTEXT_NAMESPACE "ACFSettings"

UACFLockStrengthSetting::UACFLockStrengthSetting()
{
    DisplayName = LOCTEXT("LockStrength", "Lock Strength");
}

EAUTSettingRow UACFLockStrengthSetting::GetRowType_Implementation() const
{
    return EAUTSettingRow::EOptions;
}

bool UACFLockStrengthSetting::IsAvailable_Implementation() const
{
    const UATSTargetingComponent* targeting = GetTargetingComponent();
    if (!targeting)
    {
        return false;
    }
    return targeting->GetLockStrengthNames().Num() > 0;
}

TArray<FText> UACFLockStrengthSetting::GetOptions_Implementation() const
{
    const UATSTargetingComponent* targeting = GetTargetingComponent();
    if (!targeting)
    {
        return TArray<FText>();
    }
    return targeting->GetLockStrengthNames();
}

int32 UACFLockStrengthSetting::GetSelectedOption_Implementation() const
{
    const UATSTargetingComponent* targeting = GetTargetingComponent();
    if (!targeting)
    {
        return INDEX_NONE;
    }
    return targeting->GetLockStrengthIndex();
}

void UACFLockStrengthSetting::SetSelectedOption_Implementation(int32 NewIndex)
{
    UATSTargetingComponent* targeting = GetTargetingComponent();
    if (!targeting)
    {
        return;
    }
    if (!targeting->SetLockStrengthIndex(NewIndex))
    {
        return;
    }

    // The targeting module knows nothing about where settings live, so remembering the choice between
    // sessions is this entry's job. It is remembered by the strength's tag, not its place in the
    // list. Only the value is written; the menu flushes the file on its way out.
    UAUTGameUserSettings* settings = GetGameUserSettings();
    if (settings)
    {
        settings->SetLockStrengthTag(targeting->GetLockStrengthTag());
    }
}

void UACFLockStrengthSetting::ApplySetting_Implementation()
{
    // While the game starts there is no world, and so no targeting component to push it into.
    if (!GetWorld())
    {
        return;
    }

    UATSTargetingComponent* targeting = GetTargetingComponent();
    UAUTGameUserSettings* settings = GetGameUserSettings();
    if (!targeting || !settings)
    {
        return;
    }

    // No tag is a player who never picked one, and the lock is already at the magnetism it was
    // authored with, so there is nothing to put back. A tag the targeting component no longer
    // offers is left alone by the component itself.
    const FGameplayTag savedTag = settings->GetLockStrengthTag();
    if (!savedTag.IsValid())
    {
        return;
    }
    targeting->SetLockStrengthByTag(savedTag);
}

UATSTargetingComponent* UACFLockStrengthSetting::GetTargetingComponent() const
{
    APlayerController* controller = UGameplayStatics::GetPlayerController(this, 0);
    if (!controller)
    {
        return nullptr;
    }

    // The targeting component is added to the player controller. A game that put it on the pawn
    // instead is found as well.
    UATSTargetingComponent* targeting = controller->FindComponentByClass<UATSTargetingComponent>();
    if (targeting)
    {
        return targeting;
    }

    const APawn* pawn = controller->GetPawn();
    if (!pawn)
    {
        return nullptr;
    }
    return pawn->FindComponentByClass<UATSTargetingComponent>();
}

#undef LOCTEXT_NAMESPACE
