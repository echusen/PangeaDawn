#pragma once

#include "CoreMinimal.h"
#include "Logging/TokenizedMessage.h"
#include "UObject/WeakObjectPtr.h"

class AActor;

/** One setup mistake. */
struct FPangeaFinding
{
	EMessageSeverity::Type Severity = EMessageSeverity::Warning;

	/** Asset or actor with the mistake. Null when the mistake is in code or config. */
	TWeakObjectPtr<const UObject> Subject;

	FString Text;
};

/**
 * Looks for the setup mistakes that give no error in the Editor: shared quest tags, conditions that ACF ignores, pickups nobody
 * sees, things that hang in the air, assets the cook cannot find. Changes nothing.
 */
class FPangeaContentCheck
{
public:
	/** Checks all content, and the actors of the open level that are loaded. */
	const TArray<FPangeaFinding>& Run();

	/** Runs the check and lists the results in the Message Log. */
	static void Show();

	/** Text of every C++ and config file of the project, by file name. The list of gameplay tags is left out. */
	static TMap<FString, FString> LoadSources();

private:
	void CheckCreatures();
	void CheckQuests();
	void CheckDialogues();
	void CheckUse();
	void CheckLevel();
	void CheckActor(const AActor& Actor);
	void CheckPaths();
	void Add(EMessageSeverity::Type Severity, const UObject* Subject, const FString& Text);

	TArray<FPangeaFinding> Findings;
	TMap<FString, FString> Sources;
};
