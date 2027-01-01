#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"
#include "GameplayTagContainer.h"

class AACFCharacter;
class APDDinosaurBase;
class APlayerController;
class UACFCheatManager;
class UAQSQuestManagerComponent;
class UPangeaWorldStateSubsystem;

/** Cheats that stay on until they are switched off or the play session ends. */
enum class EPangeaDevToggle : uint8
{
	God,
	EndlessStats,
	Unnoticed,
	FreezeOthers,
	WeaponTraces,
	KeepSelected
};

/**
 * A button that calls a function of a feature plugin by name.
 *
 * PangeaEditor loads before the game feature plugins are mounted, so linking their modules could stop the Editor from
 * starting. The test Pangea.Editor.DevMenu checks that every name still exists.
 */
struct FPangeaDevCall
{
	const TCHAR* Section;
	const TCHAR* Label;
	const TCHAR* ToolTip;

	/** Path of an actor or component class. */
	const TCHAR* ClassPath;

	/** Function name, then its arguments, as typed in the console. A first parameter that takes an object gets the player controller. */
	const TCHAR* Command;

	/** Only the object nearest to the hero, instead of all of them. */
	bool bNearestOnly;
};

/** A console variable shown as a checkbox. */
struct FPangeaDevVariable
{
	const TCHAR* Section;
	const TCHAR* Label;
	const TCHAR* ToolTip;
	const TCHAR* Name;
	int32 ValueWhenOn;
};

/** What the dev menu does to the running play session. Works on the first (server) world of the session. */
class FPangeaDevCheats : public FTSTickerObjectBase
{
public:
	FPangeaDevCheats();
	virtual ~FPangeaDevCheats() override;

	static TConstArrayView<FPangeaDevCall> GetCalls();
	static TConstArrayView<FPangeaDevVariable> GetVariables();

	/** Assets that the test setups name by path. */
	static TConstArrayView<const TCHAR*> GetSetupAssets();

	virtual bool Tick(float DeltaTime) override;

	static UWorld* GetWorld();
	static APlayerController* GetPlayer();

	/** The player character, also while it rides. */
	static AACFCharacter* GetHero();

	/** The kept character, otherwise the one the camera looks at, or null. */
	AACFCharacter* GetTarget() const;

	static UAQSQuestManagerComponent* GetQuests();
	static UPangeaWorldStateSubsystem* GetWorldState();

	/** Name, health and, for a creature with senses, what it thinks. */
	FString DescribeTarget() const;

	bool IsOn(EPangeaDevToggle Toggle) const;
	void SetOn(EPangeaDevToggle Toggle, bool bOn);

	/** Result of the last button, for the top of the menu. */
	const FString& GetLastResult() const
	{
		return LastResult;
	}

	void Call(const FPangeaDevCall& DevCall);
	void RunConsoleCommand(const FString& Command);

	void RefillStats(AACFCharacter* Character);
	void LevelUp(AACFCharacter* Character);
	void Kill(AACFCharacter* Character);
	void Revive(AACFCharacter* Character);
	void AddSkillPoints(int32 Amount);
	void AddCurrency(float Amount);
	void RaisePangeaAttributes(float Amount);
	void GiveItem(const FString& ClassPath, int32 Quantity);
	void SetGameSpeed(float Speed);

	void SpawnCreature(const FString& DefinitionPath, bool bTamed);

	/** Situations to test, ready at the press of a button. They need a hero on foot; all but the stable start where the hero stands. */
	void SetUpTaming();
	void SetUpHunt();
	void SetUpRiding();
	void SetUpBreeding();

	void TameTarget();
	void ChangeTargetAffection(float Amount);
	void ProvokeTarget();
	void BringTarget();

	/** The wild creature forgets you, then hears that somebody is about where you are. */
	void MakeTargetSuspicious();
	void FrightenTarget();
	void MakeTargetForget();
	void DestroyTarget();
	void ReviveCompanions();

	void StartQuest(const FString& QuestTag);
	void CompleteQuest(const FString& QuestTag);
	void ProceedTrackedQuest();
	void CompleteTrackedQuest();
	void TeleportToQuestTarget();

	/** Creatures, people and Pangea places of the level by name, also those that are not streamed in. */
	static TMap<FString, FVector> GetPlaces();
	void TeleportToPlace(const FString& Place);
	void DiscoverMap();
	void SetWorldState(const FString& KeyTag, int32 Value);

	/** Moves the clock of the day and night actor of the level. */
	void SetTimeOfDay(float Hours);

	void SetWind(const FVector& Wind);
	void ClearWind();

	void Save();
	void Load();

private:
	/** Repeats what the game resets by itself, for example immortality after a dodge, and covers newly spawned characters. */
	void Apply(EPangeaDevToggle Toggle, bool bOn);
	void HandlePlayEnded(bool bIsSimulating);
	void Report(const FString& Result);

	/** The ACF cheat manager. The project sets no cheat class, so this creates it on the running player controller. */
	static UACFCheatManager* GetCheatManager();
	static void Tame(AACFCharacter& Creature);

	/** Tames a creature that was just spawned as soon as it is ready for that, then calls Then. */
	static void TameSoon(APDDinosaurBase& Creature, TFunction<void(APDDinosaurBase&)> Then);

	/** False, with a report, unless the hero is alive and on foot. */
	bool CanSetUp();

	/** Wild creature ahead of the hero that looks away. Null, with a report, when a setup cannot start here. */
	APDDinosaurBase* SpawnForSetup(const TCHAR* DefinitionPath, double Distance);

	/** Gives a tamed creature its gender and sends it to the stable. */
	void MoveIntoStable(APDDinosaurBase& Parent, const TCHAR* Gender);

	/** Calls a function of the senses of the selected wild creature with the hero as its first argument. */
	void ChangeTargetMind(const TArray<FString>& Commands, const TCHAR* Result);
	static UObject* GetSenses();

	TSet<EPangeaDevToggle> TogglesOn;

	/** The mount god mode protects. It must become mortal again after you dismount. */
	TWeakObjectPtr<AACFCharacter> ProtectedMount;

	/** Stays selected wherever the camera looks. */
	TWeakObjectPtr<AACFCharacter> Kept;
	FString LastResult;
	FDelegateHandle PlayEndedHandle;
	float SecondsSinceSlowPass = 0.0f;
};
