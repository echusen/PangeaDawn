#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Modules/ModuleManager.h"

#include "ADSDialogueSubsystem.h"

/**
 * Stops world dialogues before their level goes away. ADS keeps them in an engine subsystem and advances them with a
 * timer of the game instance, so they outlive the level and then use its destroyed speakers. Loading a save during a
 * tutorial line crashed that way.
 */
class FPangeaQuestsModule : public FDefaultModuleImpl
{
public:
	virtual void StartupModule() override
	{
		WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddStatic(&FPangeaQuestsModule::HandleWorldBeginTearDown);
	}

	virtual void ShutdownModule() override
	{
		FWorldDelegates::OnWorldBeginTearDown.Remove(WorldTearDownHandle);
	}

private:
	static void HandleWorldBeginTearDown(UWorld* const World)
	{
		UADSDialogueSubsystem* const Dialogues = GEngine != nullptr ? GEngine->GetEngineSubsystem<UADSDialogueSubsystem>() : nullptr;
		if (Dialogues != nullptr && World != nullptr && World->IsGameWorld())
		{
			Dialogues->StopAllWorldDialogues();
		}
	}

	FDelegateHandle WorldTearDownHandle;
};

IMPLEMENT_MODULE(FPangeaQuestsModule, PangeaQuests)
