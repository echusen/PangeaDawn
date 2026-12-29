#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "PangeaStatLibrary.generated.h"

class AActor;

/** Stats that quests, dialogues and widgets can ask for. */
UENUM(BlueprintType)
enum class EPangeaStat : uint8
{
	Strength,
	Dexterity,
	Intelligence,
	Persuasion,
	/** Calculated from Persuasion and Intelligence, plus bonuses. */
	Intimidation,
	/** Persuasion above the start value, plus bonuses. */
	Taming,
	/** Intelligence and Dexterity above their start values, plus bonuses. */
	Stealth
};

/**
 * What the attributes of a character do outside of combat. Every function gives the normal result for a new player, and for
 * characters without Pangea attributes. The numbers are in the Project Settings under Pangea > Stats and Skills.
 */
UCLASS()
class PANGEACORE_API UPangeaStatLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Points Character has in Stat, with all bonuses. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stats")
	static float GetStat(const AActor* Character, EPangeaStat Stat);

	/** How much easier than normal a taming round is for Tamer. 1 is normal, 1.2 means a calm zone that is 20 percent wider. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stats")
	static float GetTamingEase(const AActor* Tamer, const AActor* Creature);

	/** Rolls Looter gets for loot, at least one. A fraction is the chance of one more roll. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stats")
	static float GetLootRolls(const AActor* Looter);

	/** Levels that the attributes of Hunter add to the practiced tracking skill. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stats")
	static int32 GetTrackingLevels(const AActor* Hunter);

	/** Share of the normal speed at which others notice Character. Below 1 for a stealthy one. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stats")
	static float GetNoticeScale(const AActor* Character);

	/** How many times more than a new player Character frightens a creature. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stats")
	static float GetFearScale(const AActor* Character);

	/** Share of the normal time that eggs and young creatures of Keeper need. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stats")
	static float GetBreedingTimeScale(const AActor* Keeper);
};
