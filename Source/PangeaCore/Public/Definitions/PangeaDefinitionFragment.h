#pragma once

#include "CoreMinimal.h"
#include "Data/ACFCharacterFragment.h"
#include "PangeaDefinitionFragment.generated.h"

class UPangeaCreatureDefinition;

/** Pangea data on a creature definition. The gameplay components read it; ACF has nothing to apply. */
UCLASS(Abstract, BlueprintType, Blueprintable, EditInlineNew, DefaultToInstanced)
class PANGEACORE_API UPangeaDefinitionFragment : public UACFCharacterFragment
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category="Definition")
	UPangeaCreatureDefinition* GetOwningDefinition() const;
};
