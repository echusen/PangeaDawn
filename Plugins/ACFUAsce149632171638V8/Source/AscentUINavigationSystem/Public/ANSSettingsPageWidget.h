// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "ANSNavWidget.h"
#include "ANSSettingRowWidget.h"
#include "AUTSettingEntry.h"
#include "CoreMinimal.h"

#include "ANSSettingsPageWidget.generated.h"

/**
 * A settings page that is a list of settings rather than a hand built screen. Fill Setting Entries
 * with what the page offers and it builds itself: one row per entry, of the kind that entry asks
 * for. Adding a setting to a game is writing one UAUTSettingEntry and dropping it in this list -
 * no widget work - and another page can offer the same setting by listing the same entry.
 */
UCLASS(Abstract)
class ASCENTUINAVIGATIONSYSTEM_API UANSSettingsPageWidget : public UANSNavWidget {
    GENERATED_BODY()

public:
    /** The settings this page offers, in the order it shows them. */
    UFUNCTION(BlueprintPure, Category = "ACF|Settings")
    TArray<UAUTSettingEntry*> GetSettingEntries() const;

    /**
     * Empties the container and fills it again from Setting Entries, skipping the entries that are
     * not available and those whose row type has no widget class. Called on construct; call it
     * again after changing the list at runtime.
     */
    UFUNCTION(BlueprintCallable, Category = "ACF|Settings")
    void BuildSettingRows();

    /**
     * The first row of the page, for its Get Focusable Sub Widget: which setting that is depends on
     * what the game offers, so the page cannot name a widget the way a hand built one does.
     */
    UFUNCTION(BlueprintPure, Category = "ACF|Settings")
    UANSSettingRowWidget* GetFirstSettingRow() const;

protected:
    virtual void NativeConstruct() override;
    virtual void PostLoad() override;
    virtual void PreSave(FObjectPreSaveContext ObjectSaveContext) override;

    /**
     * The settings this page offers, in menu order. Each one is a small object that knows how to
     * read and write its setting; the page only knows how to show them.
     */
    UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "ACF|Settings")
    TArray<TObjectPtr<UAUTSettingEntry>> SettingEntries;

    /** The row widget to build for each kind of control. An entry whose kind is missing is skipped. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ACF|Settings")
    TMap<EAUTSettingRow, TSubclassOf<UANSSettingRowWidget>> RowWidgets;

    /** Panel the rows are added to. Name a panel in the widget tree exactly Settings Container. */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidget), Category = "ACF|Settings")
    TObjectPtr<class UPanelWidget> SettingsContainer;

    /** The rows built by the last Build Setting Rows, in the same order. */
    UPROPERTY(BlueprintReadOnly, Transient, Category = "ACF|Settings")
    TArray<TObjectPtr<UANSSettingRowWidget>> SettingRows;

private:
    /**
     * Entries authored on the class are the archetypes of the entries of every page built from it,
     * also of a page placed inside another widget, whose package then refers to them. A private
     * archetype makes that other package impossible to save or cook, and an entry created by tooling
     * rather than by the Details panel comes out private: this gives them the flags the Details panel
     * would have.
     */
    void MakeAuthoredEntriesPublic();
};
