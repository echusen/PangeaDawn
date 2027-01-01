#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "PangeaCompanionSettings.generated.h"

class UACFItem;

/** One level of the player's stable. */
USTRUCT(BlueprintType)
struct PANGEADINOSAURAI_API FPangeaStableLevel
{
	GENERATED_BODY()

	/** Most tamed creatures that travel with the player. Those that work in a mine or are down count too. The list on the HUD shows six. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Stable", meta = (ClampMin = "1"))
	int32 CompanionSlots = 3;

	/** Most creatures at the stable. Eggs and hatchlings count too, so a pair and its egg need three. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Stable", meta = (ClampMin = "3"))
	int32 StableSlots = 4;

	/** Items the player pays to reach this level. Not used for the first level. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Stable")
	TMap<TSoftClassPtr<UACFItem>, int32> Cost;
};

/** Rules for tamed creatures: the stable and its limits, orders, distances, going down and affection. Edit it in the Project Settings under Pangea; every value applies at once. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Companions"))
class PANGEADINOSAURAI_API UPangeaCompanionSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override
	{
		return TEXT("Pangea");
	}

	/** Levels of the stable, starting with the first. The player pays for the next one on the stable page. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Stable")
	TArray<FPangeaStableLevel> StableLevels = { FPangeaStableLevel() };

	/** Orders to everyone reach companions this close to the player. A companion within it also gives its bonus. An order to one chosen creature always reaches it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Distances", meta = (ClampMin = "0.0", Units = "cm"))
	float CommandRange = 8000.0f;

	/** A following companion that falls this far behind appears next to the player. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Distances", meta = (ClampMin = "0.0", Units = "cm"))
	float CatchUpDistance = 7000.0f;

	/** A creature at the stable only fights what comes this close. It does not go hunting. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Distances", meta = (ClampMin = "0.0", Units = "cm"))
	float StableGuardDistance = 1200.0f;

	/** How far away the player can point out a place or a target. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Distances", meta = (ClampMin = "0.0", Units = "cm"))
	float PointingRange = 6000.0f;

	/** How far beside the middle of the screen a creature may be and still count as the pointed target. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Distances", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "deg"))
	float PointingAngle = 14.0f;

	/** A revived companion appears at most this far from the player. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Distances", meta = (ClampMin = "0.0", Units = "cm"))
	float ReturnDistance = 500.0f;

	/** Distance several companions keep from the place they were sent to, so they do not push each other. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Distances", meta = (ClampMin = "0.0", Units = "cm"))
	float SpacingAtPlace = 350.0f;

	/** Threat a wild creature feels for whoever hurt it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Fighting", meta = (ClampMin = "0.0"))
	float ProvokedThreat = 100.0f;

	/** Threat a target gets when the player orders the attack. Higher than any hit, so the companion stays with it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Fighting", meta = (ClampMin = "0.0"))
	float OrderedThreat = 1000.0f;

	/** Seconds a fallen companion lies on the ground. That long the player can revive it on the spot; after it only the camp helps. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Going Down", meta = (ClampMin = "0.1", Units = "s"))
	float CollapseSeconds = 20.0f;

	/** Share of the experience of its current level that a companion loses when it goes down. It never loses a level. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Going Down", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ExperienceLoss = 0.1f;

	/** Item that revives a companion on the spot. Without one, only the camp revives. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Going Down")
	TSoftClassPtr<UACFItem> ReviveItem;

	/** How many of these items one revival takes. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Going Down", meta = (ClampMin = "1"))
	int32 ReviveItemCount = 3;

	/** Share of its health a companion has after a revival with the item. The camp restores all of it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Going Down", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float ReviveItemHealth = 0.5f;

	/** Affection of a creature that was just tamed. The scale goes from 0 to 100. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Affection", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float StartAffection = 60.0f;

	/** Affection for petting a companion. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Affection", meta = (ClampMin = "0.0"))
	float PettingAffection = 5.0f;

	/** Seconds until petting counts again. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Affection", meta = (ClampMin = "0.0", Units = "s"))
	float PettingPause = 60.0f;

	/** Affection for every minute a companion is near the player and free. A mount cannot be petted, so this is how it comes to like its rider. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Affection", meta = (ClampMin = "0.0"))
	float AffectionPerMinute = 1.0f;

	/** Affection a companion loses when it goes down. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Affection", meta = (ClampMin = "0.0"))
	float DownedAffection = 10.0f;

	/** Below this a companion only follows and refuses other orders, until it likes the player better. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Affection", meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float ObeyAffection = 20.0f;
};
