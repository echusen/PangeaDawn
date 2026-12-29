#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "PangeaProgressionSettings.generated.h"

/** What the attributes of the player do, and how skill points are earned. Edit it in the Project Settings under Pangea; every value applies at once. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Stats and Skills"))
class PANGEACORE_API UPangeaProgressionSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override
	{
		return TEXT("Pangea");
	}

	/** Skill points the player gets with every new level. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Skill Points", meta = (ClampMin = "0"))
	int32 SkillPointsPerLevel = 1;

	/** Intelligence without any effect. Every point above it helps, every point below it hurts. Keep it at the value a new player has. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Start Values", meta = (ClampMin = "0.0"))
	float StartIntelligence = 24.0f;

	/** Persuasion without any effect. Keep it at the value a new player has. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Start Values", meta = (ClampMin = "0.0"))
	float StartPersuasion = 10.0f;

	/** Dexterity (agility) without any effect. Keep it at the value a new player has. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Start Values", meta = (ClampMin = "0.0"))
	float StartDexterity = 10.0f;

	/** Each point of Persuasion or Taming makes the calm zone wider and the time to answer a pull longer by this share. 0.01 is one percent. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Taming", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TamingEasePerPoint = 0.01f;

	/** Points of the tamer that each point of the instinct of a creature cancels. The instinct is the Intelligence of the creature. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Taming", meta = (ClampMin = "0.0"))
	float TamingInstinctWeight = 1.0f;

	/** A round never gets harder than this, however little Persuasion the tamer has. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Taming", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float SmallestTamingEase = 0.5f;

	/** A round never gets easier than this. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Taming", meta = (ClampMin = "1.0"))
	float LargestTamingEase = 1.75f;

	/** Points of Intelligence above the start value that are worth one more roll for loot. Fewer points give a chance of a roll. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Gathering", meta = (ClampMin = "1.0"))
	float IntelligencePerLootRoll = 20.0f;

	/** Points of the Tracking attribute that count like one level of the tracking skill. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Tracking", meta = (ClampMin = "1.0"))
	float TrackingPointsPerLevel = 10.0f;

	/** Stealth that one point of Intelligence above the start value gives. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Stealth", meta = (ClampMin = "0.0"))
	float StealthPerIntelligence = 0.5f;

	/** Stealth that one point of Dexterity above the start value gives. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Stealth", meta = (ClampMin = "0.0"))
	float StealthPerDexterity = 0.5f;

	/** Each point of stealth makes everybody notice the player slower by this share. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float NoticeSlowdownPerPoint = 0.01f;

	/** However good the stealth is, the player is noticed at least at this share of the normal speed. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Stealth", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float SlowestNotice = 0.4f;

	/** Intimidation that one point of Persuasion gives. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Intimidation", meta = (ClampMin = "0.0"))
	float IntimidationPerPersuasion = 0.8f;

	/** Intimidation that one point of Intelligence gives. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Intimidation", meta = (ClampMin = "0.0"))
	float IntimidationPerIntelligence = 0.2f;

	/** Each point of intimidation above that of a new player frightens creatures more by this share: they feel more fear and flee at a higher health. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Intimidation", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FearPerPoint = 0.02f;

	/** Creatures never fear the player more than this many times the normal fear. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Intimidation", meta = (ClampMin = "1.0"))
	float LargestFear = 2.0f;

	/** Each point of Running makes jogging and sprinting faster by this share. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Running", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RunningSpeedPerPoint = 0.005f;

	/** Each point of Husbandry makes eggs hatch and young creatures grow faster by this share. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Husbandry", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BreedingSpeedPerPoint = 0.01f;
};
