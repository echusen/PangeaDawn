#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "PangeaSensesSettings.generated.h"

class UMaterialParameterCollection;
class UNiagaraSystem;
class UPangeaHeadTurnInstance;

/** Rules of sight, hearing, smell and feelings that every creature shares. What one species does better is in its creature definition. Edit it in the Project Settings under Pangea; every value applies at once. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Creature Senses"))
class PANGEASENSESSYSTEM_API UPangeaSensesSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override
	{
		return TEXT("Pangea");
	}

	/** Share of the sight range that is left at the edge of the view. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PeripheralRange = 0.6f;

	/** Somebody at the edge of the view is noticed at this share of the speed. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PeripheralRate = 0.45f;

	/** Somebody who is almost hidden is noticed at this share of the speed. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PartlyHiddenRate = 0.4f;

	/** Eyes that already follow somebody see this many times farther. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "1.0"))
	float FollowingRange = 1.4f;

	/** Creatures notice somebody in view this many times faster than people do. The notice rates for people are under Stealth and Noise. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.1"))
	float CreatureNoticeSpeed = 1.5f;

	/** A creature that already smelled, heard or lost somebody recognizes them this many times faster once they come into view, and without its reaction time. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "1.0"))
	float ExpectedNoticeBonus = 2.5f;

	/** A creature that sees the suspicious target hesitates only this share of its Hesitation Seconds. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HesitationInView = 0.25f;

	/** Share of the sight range from which a dead animal of the own kind is noticed. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DeadFriendRange = 0.6f;

	/** How far a creature turns its head to the side to look at somebody it noticed. Its sight turns with the head. 0 keeps the head straight. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Head", meta = (ClampMin = "0.0", ClampMax = "90.0", Units = "deg"))
	float MaxHeadTurn = 60.0f;

	/** How far a creature lifts or lowers its head to look at somebody it noticed. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Head", meta = (ClampMin = "0.0", ClampMax = "60.0", Units = "deg"))
	float MaxHeadTilt = 30.0f;

	/** Seconds the head takes to turn to somebody and back. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Head", meta = (ClampMin = "0.05", Units = "s"))
	float HeadTurnSeconds = 0.6f;

	/** Animation Blueprint that turns the heads. It runs after all other animations, in place of the post-process Blueprint of the mesh. Without one the heads only follow their animations. Applies to creatures that appear from then on. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Head")
	TSoftClassPtr<UPangeaHeadTurnInstance> HeadTurnAnimation;

	/** Certainty that hearing alone can reach. 1 is sure. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Hearing and Ground", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HearingLimit = 0.7f;

	/** Certainty that shaking ground alone can reach. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Hearing and Ground", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float VibrationLimit = 0.5f;

	/** Slower than this nobody shakes the ground, and timid creatures do not run from the movement. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Hearing and Ground", meta = (ClampMin = "0.0", Units = "cm/s"))
	float VibrationSpeed = 450.0f;

	/** Certainty that smell alone can reach. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SmellLimit = 0.45f;

	/** Seconds until a cloud of scent has thinned out. It also sets how long the plume is that the player sees. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "1.0", Units = "s"))
	float ScentSeconds = 14.0f;

	/** Size of a fresh cloud of scent. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0.0", Units = "cm"))
	float ScentStartSize = 120.0f;

	/** How fast a cloud of scent grows while the wind carries it. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0.0", Units = "cm/s"))
	float ScentGrowth = 45.0f;

	/** Weaker scent than this is not noticed. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FaintestScent = 0.05f;

	/** Certainty per second from a full, fresh scent. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0.0"))
	float FreshScentRate = 0.5f;

	/** Below this share of its health a body smells of blood. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BleedingHealth = 0.5f;

	/** Blood smells this many times stronger. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "1.0"))
	float BloodScent = 1.5f;

	/** Seconds a scent trail on the ground can be followed. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0.0", Units = "s"))
	float TrailSeconds = 60.0f;

	/** A creature that searches picks up a trail within this distance. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0.0", Units = "cm"))
	float TrailReach = 700.0f;

	/** Seconds without a scent until a creature is surprised by it again. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Scent", meta = (ClampMin = "0.0", Units = "s"))
	float UnknownScentSeconds = 20.0f;

	/** Wind in a map without a wind actor. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Wind and Light", meta = (ClampMin = "0.0", Units = "cm/s"))
	float BreezeSpeed = 250.0f;

	/** Wind speed for a strength of 1 in the wind actor of the map. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Wind and Light", meta = (ClampMin = "0.0"))
	float WindSpeedPerStrength = 1500.0f;

	/** The wind never blows slower than this. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Wind and Light", meta = (ClampMin = "0.0", Units = "cm/s"))
	float SlowestWind = 150.0f;

	/** The wind never blows faster than this. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Wind and Light", meta = (ClampMin = "0.0", Units = "cm/s"))
	float FastestWind = 800.0f;

	/** Receives the wind for the materials of grass, plants and trees, so they bend the way the scent drifts. Without it they stand still. Applies to levels opened from then on. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Wind and Light")
	TSoftObjectPtr<UMaterialParameterCollection> FoliageWind;

	/** Seconds that grass, plants and trees need to follow a new wind. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Wind and Light", meta = (ClampMin = "0.1", Units = "s"))
	float FoliageWindSeconds = 3.0f;

	/** Size of the gust pattern, which then repeats. It holds about four gusts in a row, so 8000 is a gust every 20 m. They travel over the grass as fast as the scent does. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Wind and Light", meta = (ClampMin = "100.0", Units = "cm"))
	float GustSize = 8000.0f;

	/** Leaves that fly past the camera with the wind. They read its direction and speed from the user variable Wind, in cm/s. Empty means no leaves. Applies to levels opened from then on. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Wind and Light")
	TSoftObjectPtr<UNiagaraSystem> WindLeaves;

	/** How well somebody is seen at night. 1 is a sunny day. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Wind and Light", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float NightLight = 0.15f;

	/** How well somebody is seen in the shade. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Wind and Light", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ShadeLight = 0.75f;

	/** A creature remembers a strange noise or a dead animal this many times longer than a person. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0"))
	float EvidencePatience = 3.0f;

	/** How far off a place can be that another creature told it about. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0", Units = "cm"))
	float RumorError = 600.0f;

	/** Whoever hurt the creature before is noticed this many times faster, and even faster after more damage. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "1.0"))
	float RecognitionBonus = 1.25f;

	/** A fully alert creature notices this share faster. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0"))
	float AlertBonus = 0.3f;

	/** In a fight a creature notices others at this share of the speed. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DistractedAttention = 0.3f;

	/** Extra certainty for every other sense that agrees. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AgreementBonus = 0.1f;

	/** How strongly danger frightens a badly hurt creature. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Feelings", meta = (ClampMin = "0.0"))
	float FearFromDanger = 1.5f;

	/** Fear for every enemy after the first. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Feelings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FearPerEnemy = 0.25f;

	/** How fast feelings come, per second. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Feelings", meta = (ClampMin = "0.0"))
	float FeelingRise = 1.5f;

	/** How fast feelings go, per second. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Feelings", meta = (ClampMin = "0.0"))
	float FeelingFall = 0.08f;

	/** Fear from which a creature with several enemies panics and flees. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Feelings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float PanicFear = 0.8f;

	/** Once a creature flees, it runs at least this long. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Feelings", meta = (ClampMin = "0.0", Units = "s"))
	float ShortestFlight = 4.0f;

	/** A creature that starts to flee turns around this many times faster than its Turn Rate. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Feelings", meta = (ClampMin = "1.0"))
	float FleeTurnSpeed = 2.0f;

	/** A timid creature loses its nerve this many times faster right in front of a person than at a distance. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Feelings", meta = (ClampMin = "1.0"))
	float UneaseUpClose = 4.0f;

	/** A creature that sneaks up freezes while the player looks at it within this angle. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Feelings", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "deg"))
	float WatchedAngle = 35.0f;
};
