// Copyright Epic Games, Inc. All Rights Reserved.

#include "PangeaDinosaurAI.h"

#include "Engine/World.h"
#include "Modules/ModuleManager.h"
#include "UObject/UObjectIterator.h"

#include "Components/ACFInteractionComponent.h"

/**
 * Stops the search for something to interact with before a level goes away. While the creatures around the player are
 * removed one by one, ACF picks the next one, whose AI then looks at the player through an actor that a closing world no
 * longer spawns. Ending the game or loading a save between two creatures crashed that way.
 */
class FPangeaDinosaurAIModule : public FDefaultModuleImpl
{
public:
	virtual void StartupModule() override
	{
		WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddStatic(&FPangeaDinosaurAIModule::HandleWorldBeginTearDown);
	}

	virtual void ShutdownModule() override
	{
		FWorldDelegates::OnWorldBeginTearDown.Remove(WorldTearDownHandle);
	}

private:
	static void HandleWorldBeginTearDown(UWorld* const World)
	{
		for (TObjectIterator<UACFInteractionComponent> Interaction; Interaction; ++Interaction)
		{
			if (Interaction->GetWorld() == World)
			{
				// Not EnableDetection(false): that ends the overlaps one by one too.
				Interaction->OnComponentBeginOverlap.Clear();
				Interaction->OnComponentEndOverlap.Clear();
			}
		}
	}

	FDelegateHandle WorldTearDownHandle;
};

IMPLEMENT_MODULE(FPangeaDinosaurAIModule, PangeaDinosaurAI)
