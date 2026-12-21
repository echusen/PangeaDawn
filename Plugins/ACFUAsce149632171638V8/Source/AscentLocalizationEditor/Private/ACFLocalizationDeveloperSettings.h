// Copyright (C) Developed by Insodimension, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "ACFLocalizationDeveloperSettings.generated.h"

UCLASS(config = Plugins, Defaultconfig, meta = (DisplayName = "Ascent Localization Settings"))
class UACFLocalizationDeveloperSettings : public UDeveloperSettings {

	GENERATED_BODY()

protected:
	/**
	 * Names the automatic translation must hand back untouched: characters, places, items,
	 * factions, and anything else that has to read the same in every language.
	 * Strings are translated in batches, so a name that is not listed here can come back
	 * translated in one batch and kept in the next one.
	 */
	UPROPERTY(EditAnywhere, config, Category = "Translation", meta = (DisplayName = "Names To Keep Untranslated"))
	TArray<FString> NamesToKeepUntranslated;

public:
	/** Names the translation must repeat exactly as written, in every language. */
	const TArray<FString>& GetNamesToKeepUntranslated() const
	{
		return NamesToKeepUntranslated;
	}
};
