// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ANSSettingRowWidget.h"

void UANSSettingRowWidget::SetupRow(UAUTSettingEntry* InEntry)
{
    Entry = InEntry;
    if (!Entry)
    {
        return;
    }
    OnSetupRow();
}
