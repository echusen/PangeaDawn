#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "PangeaHuntingSettings.generated.h"

/** The tracking skill, footprints and the lured creature of a track trail. Edit it in the Project Settings under Pangea; every value applies at once. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Tracking"))
class GF_PANGEAHUNTINGSYSTEMRUNTIME_API UPangeaHuntingSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override
	{
		return TEXT("Pangea");
	}

	/** Highest tracking level that practice gives. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (ClampMin = "1"))
	int32 MaxSkill = 10;

	/** From this level on the hunter senses show the scent of the player. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (ClampMin = "0"))
	int32 OwnScentSkill = 2;

	/** From this level on the hunter senses show the scent of animals. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (ClampMin = "0"))
	int32 OtherScentSkill = 3;

	/** Tracking deeds that a new entry in the creature log counts as. Level N needs N times N deeds. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (ClampMin = "0"))
	int32 LogEntryDeeds = 2;

	/** Experience for reading a track or a clue. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Skill", meta = (ClampMin = "0"))
	int32 IdentifyExperience = 15;

	/** Distance between two footprints of a species without its own value. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Footprints", meta = (ClampMin = "10.0", Units = "cm"))
	float TrackDistance = 150.0f;

	/** Slower creatures leave no footprints, unless the species has its own value. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Footprints", meta = (ClampMin = "0.0", Units = "cm/s"))
	float TrackSpeed = 50.0f;

	/** Seconds until a footprint is gone, unless the species has its own value. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Footprints", meta = (ClampMin = "0.0", Units = "s"))
	float TrackSeconds = 120.0f;

	/** Most footprints one creature leaves, unless the species has its own value. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Footprints", meta = (ClampMin = "1"))
	int32 MaxTracks = 32;

	/** Distance at which the hunter senses show footprints, unless the species has its own value. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Footprints", meta = (ClampMin = "0.0", Units = "cm"))
	float TrackRevealRange = 2500.0f;

	/** A lured creature has arrived when it is this close to the bait. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Bait", meta = (ClampMin = "0.0", Units = "cm"))
	float BaitReach = 200.0f;

	/** A lured creature that needs longer than this appears near the bait. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Bait", meta = (ClampMin = "0.5", Units = "s"))
	float BaitSeconds = 8.0f;

	/** A creature this far from the bait counts as lost. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Bait", meta = (ClampMin = "0.0", Units = "cm"))
	float LostDistance = 4000.0f;
};
