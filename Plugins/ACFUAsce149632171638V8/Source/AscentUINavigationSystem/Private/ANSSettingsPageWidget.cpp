// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ANSSettingsPageWidget.h"

#include <Blueprint/WidgetTree.h>
#include <Components/PanelWidget.h>
#include <UObject/ObjectSaveContext.h>

TArray<UAUTSettingEntry*> UANSSettingsPageWidget::GetSettingEntries() const
{
    TArray<UAUTSettingEntry*> entries;
    entries.Reserve(SettingEntries.Num());
    for (const TObjectPtr<UAUTSettingEntry>& entry : SettingEntries)
    {
        entries.Add(entry);
    }
    return entries;
}

UANSSettingRowWidget* UANSSettingsPageWidget::GetFirstSettingRow() const
{
    return SettingRows.IsValidIndex(0) ? SettingRows[0] : nullptr;
}

void UANSSettingsPageWidget::NativeConstruct()
{
    Super::NativeConstruct();
    BuildSettingRows();
}

void UANSSettingsPageWidget::PostLoad()
{
    Super::PostLoad();
    MakeAuthoredEntriesPublic();
}

void UANSSettingsPageWidget::PreSave(FObjectPreSaveContext ObjectSaveContext)
{
    Super::PreSave(ObjectSaveContext);
    MakeAuthoredEntriesPublic();
}

void UANSSettingsPageWidget::MakeAuthoredEntriesPublic()
{
    // Only the class and the pages placed in other widgets are archetypes; a page built at runtime
    // owns plain copies.
    if (!HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
    {
        return;
    }

    for (const TObjectPtr<UAUTSettingEntry>& entry : SettingEntries)
    {
        if (!entry)
        {
            continue;
        }
        if (entry->GetOuter() != this)
        {
            continue;
        }
        entry->SetFlags(RF_Public | RF_ArchetypeObject);
    }
}

void UANSSettingsPageWidget::BuildSettingRows()
{
    SettingRows.Empty();
    if (!SettingsContainer)
    {
        UE_LOG(LogTemp, Warning, TEXT("Settings page '%s' has no Settings Container to build its rows in - Ascent UI Navigation System"), *GetName());
        return;
    }

    SettingsContainer->ClearChildren();

    // The entries are authored on the class, and a page gets its own copies rather than sharing
    // them: an entry reaches the game world through the page that owns it, and two pages open at
    // once must not write over each other's state.
    const UANSSettingsPageWidget* pageDefaults = GetClass() ? GetClass()->GetDefaultObject<UANSSettingsPageWidget>() : nullptr;
    if (pageDefaults && pageDefaults != this)
    {
        TArray<TObjectPtr<UAUTSettingEntry>> ownEntries;
        ownEntries.Reserve(pageDefaults->SettingEntries.Num());
        for (const TObjectPtr<UAUTSettingEntry>& authoredEntry : pageDefaults->SettingEntries)
        {
            if (!authoredEntry)
            {
                continue;
            }
            // Built from the authored entry as a template rather than duplicated from it: a duplicate
            // keeps the archetype flags, and an archetype has no world to read its setting from.
            UAUTSettingEntry* ownEntry = NewObject<UAUTSettingEntry>(this, authoredEntry->GetClass(), NAME_None, RF_Transient, authoredEntry);
            if (!ownEntry)
            {
                continue;
            }
            ownEntries.Add(ownEntry);
        }
        SettingEntries = ownEntries;
    }

    for (const TObjectPtr<UAUTSettingEntry>& entry : SettingEntries)
    {
        if (!entry)
        {
            continue;
        }

        // A setting whose system is not in this game, or not in this level, leaves no empty row
        // behind: it is simply not offered.
        if (!entry->IsAvailable())
        {
            continue;
        }

        // Walked rather than looked up. A Row Widgets map filled in by tooling rather than by the
        // Details panel can hold the right pairs with an empty hash table behind them, and Find
        // then misses every single one; with three entries the walk costs nothing either way.
        const EAUTSettingRow rowType = entry->GetRowType();
        TSubclassOf<UANSSettingRowWidget> rowWidget = nullptr;
        for (const TPair<EAUTSettingRow, TSubclassOf<UANSSettingRowWidget>>& rowWidgetByType : RowWidgets)
        {
            if (rowWidgetByType.Key == rowType)
            {
                rowWidget = rowWidgetByType.Value;
                break;
            }
        }

        if (!rowWidget)
        {
            UE_LOG(LogTemp, Warning, TEXT("Settings page '%s' has no row widget for the setting '%s' - Ascent UI Navigation System"),
                *GetName(), *entry->GetDisplayName().ToString());
            continue;
        }

        UANSSettingRowWidget* row = CreateWidget<UANSSettingRowWidget>(this, rowWidget);
        if (!row)
        {
            continue;
        }

        SettingsContainer->AddChild(row);
        // After adding it, so that a row that reads its slot while filling itself finds one.
        row->SetupRow(entry);
        SettingRows.Add(row);
    }

    if (SettingRows.Num() == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("Settings page '%s' built no rows: Setting Entries is empty, or none of its entries is available - Ascent UI Navigation System"), *GetName());
    }
}
