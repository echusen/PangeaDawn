// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "AUTSettingEntry.h"
#include "CoreMinimal.h"

#include "ANSLanguageSetting.generated.h"

/**
 * Game language, as the cultures listed in the Ascent UI Settings. The language the game is running
 * in is always offered, even when the project settings forgot to list it, so a player can never end
 * up on a language the menu cannot show.
 */
UCLASS(meta = (DisplayName = "Language"))
class ASCENTUINAVIGATIONSYSTEM_API UANSLanguageSetting : public UAUTSettingEntry {
    GENERATED_BODY()

public:
    UANSLanguageSetting();

    virtual EAUTSettingRow GetRowType_Implementation() const override;
    virtual bool IsAvailable_Implementation() const override;
    virtual TArray<FText> GetOptions_Implementation() const override;
    virtual int32 GetSelectedOption_Implementation() const override;
    virtual void SetSelectedOption_Implementation(int32 NewIndex) override;

private:
    /** The UI subsystem that owns language switching, null outside of a running game. */
    class UANSUIPlayerSubsystem* GetUISubsystem() const;

    /** Offered cultures, in menu order. The options and the selection both index into this. */
    TArray<FString> GetCultureCodes() const;
};
