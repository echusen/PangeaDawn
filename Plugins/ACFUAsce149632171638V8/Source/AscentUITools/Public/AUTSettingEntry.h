// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "AUTSettingApplier.h"
#include "AUTTypes.h"
#include "CoreMinimal.h"

#include "AUTSettingEntry.generated.h"

/** The three kinds of control a settings menu offers, and so the three row widgets it can build. */
UENUM(BlueprintType)
enum class EAUTSettingRow : uint8 {
    /** A list of named choices, shown as a spinner. */
    EOptions UMETA(DisplayName = "Options"),
    /** On or off, shown as a checkbox. */
    EToggle UMETA(DisplayName = "Toggle"),
    /** A number inside a range, shown as a slider. */
    ENumber UMETA(DisplayName = "Number")
};

/**
 * One line of a settings menu: its label, which control it needs, and what reading and writing that
 * setting actually does. A settings page is a list of these, so adding a setting to a game means
 * writing one of these rather than editing a menu, and two menus can offer the same setting without
 * either of them knowing anything about it.
 *
 * Subclass it in C++ or in Blueprint and override only what the row type uses: Get / Set Selected
 * Option for Options, Is / Set Checked for Toggle, Get / Set Value and Get Slider Config for Number.
 * Everything else already has a sane answer.
 *
 * An entry is also a setting applier: listed in Settings To Apply on the game settings Blueprint,
 * its Apply Setting runs on every apply, which is how a choice that lives in the world is put back
 * into it. Entries on a settings page reach the game world through the page, and entries registered
 * on the game settings through the apply.
 */
UCLASS(Abstract, Blueprintable, BlueprintType, EditInlineNew, DefaultToInstanced, CollapseCategories)
class ASCENTUITOOLS_API UAUTSettingEntry : public UAUTSettingApplier {
    GENERATED_BODY()

public:
    /** Label shown at the left of the row. Override it for a label that changes at runtime. */
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "ACF|Settings")
    FText GetDisplayName() const;
    virtual FText GetDisplayName_Implementation() const;

    /** Which row widget the settings page builds for this entry. */
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "ACF|Settings")
    EAUTSettingRow GetRowType() const;
    virtual EAUTSettingRow GetRowType_Implementation() const;

    /**
     * False leaves the row out of the menu entirely: a setting this game does not offer, or whose
     * system is not in the level. Checked once, while the page is being built.
     */
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "ACF|Settings")
    bool IsAvailable() const;
    virtual bool IsAvailable_Implementation() const;

    /** Options rows: the choices, in the order the spinner shows them. */
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "ACF|Settings")
    TArray<FText> GetOptions() const;
    virtual TArray<FText> GetOptions_Implementation() const;

    /** Options rows: which choice is in use, -1 when none of them is. */
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "ACF|Settings")
    int32 GetSelectedOption() const;
    virtual int32 GetSelectedOption_Implementation() const;

    /** Options rows: the player picked the choice at NewIndex. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "ACF|Settings")
    void SetSelectedOption(int32 NewIndex);
    virtual void SetSelectedOption_Implementation(int32 NewIndex);

    /** Toggle rows: whether the setting is on. */
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "ACF|Settings")
    bool IsChecked() const;
    virtual bool IsChecked_Implementation() const;

    /** Toggle rows: the player turned the setting on or off. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "ACF|Settings")
    void SetChecked(bool bNewChecked);
    virtual void SetChecked_Implementation(bool bNewChecked);

    /** Number rows: the value in use. */
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "ACF|Settings")
    float GetValue() const;
    virtual float GetValue_Implementation() const;

    /** Number rows: the player moved the slider to NewValue. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "ACF|Settings")
    void SetValue(float NewValue);
    virtual void SetValue_Implementation(float NewValue);

    /** Number rows: the range and step the slider works in. */
    UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "ACF|Settings")
    FSliderConfig GetSliderConfig() const;
    virtual FSliderConfig GetSliderConfig_Implementation() const;

    /** The settings object every entry of this family reads and writes. */
    UFUNCTION(BlueprintPure, Category = "ACF|Settings")
    static class UAUTGameUserSettings* GetGameUserSettings();

    /** Writes GameUserSettings.ini now, so a choice survives even if the menu is never closed. */
    UFUNCTION(BlueprintCallable, Category = "ACF|Settings")
    static void SaveGameUserSettings();

protected:
    /** Label shown at the left of the row. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ACF|Settings")
    FText DisplayName;
};
