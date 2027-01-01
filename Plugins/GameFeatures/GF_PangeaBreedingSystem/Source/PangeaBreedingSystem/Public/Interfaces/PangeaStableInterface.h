// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "PangeaStableInterface.generated.h"

class APlayerController;

// This class does not need to be modified.
UINTERFACE(MinimalAPI)
class UPangeaStableInterface : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implemented by breeding stables so other systems can open the stable UI for a player
 * without depending on a concrete stable class.
 */
class PANGEABREEDINGSYSTEM_API IPangeaStableInterface
{
	GENERATED_BODY()

	// Add interface functions to this class. This is the class that will be inherited to implement this interface.
public:
	/** Opens the breeding stable UI for the given player. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Breeding")
	void OpenStableUI(APlayerController* Player);
};
