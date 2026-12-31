#pragma once

#include "CoreMinimal.h"

#include "PangeaSenseTypes.generated.h"

/** Ways a creature can learn about something. */
UENUM(BlueprintType)
enum class EPangeaSense : uint8
{
	Sight,
	Hearing,
	Smell,
	/** Heavy or fast steps felt through the ground. */
	Vibration,
	Touch,
	/** Something hurt the creature. */
	Pain,
	/** The pack, or the game itself, told the creature. */
	Told,
	Count UMETA(Hidden)
};

/** How sure a creature is about a target. */
UENUM(BlueprintType)
enum class EPangeaBeliefState : uint8
{
	Unaware,
	/** Something is there. */
	Suspected,
	/** Someone is there, and roughly where. */
	Detected,
	/** The creature knows exactly where the target is and acts on it. */
	Tracked,
	/** Contact is broken; the creature remembers the last place and searches. */
	Lost,
	/** The creature gave up but still knows the target. */
	Remembered
};

/** Why contact broke. */
UENUM(BlueprintType)
enum class EPangeaLossReason : uint8
{
	None,
	/** Something solid is in between. */
	ViewBlocked,
	/** The target went beside or behind the creature. */
	OutOfView,
	/** Too far away, or too well hidden at that distance. */
	OutOfRange,
	/** Never seen; the noise, the smell or the call just stopped. */
	WentQuiet
};

UENUM(BlueprintType)
enum class EPangeaRelation : uint8
{
	Friend,
	Neutral,
	Enemy,
	/** Not a living thing but a place or an object worth a look. */
	Evidence
};

UENUM(BlueprintType)
enum class EPangeaMood : uint8
{
	Calm,
	Curious,
	Alert,
	Aggressive,
	Afraid,
	Panicked
};

/** What a creature does when it smells a stranger or an enemy it neither sees nor hears. */
UENUM(BlueprintType)
enum class EPangeaScentReaction : uint8
{
	Ignore,
	/** Stops and looks to where the scent comes from. */
	Watch,
	/** Follows the scent to its source. */
	Follow,
	/** Leaves, sideways out of the wind. */
	Flee
};

/** What a creature believes about one target right now. */
USTRUCT(BlueprintType)
struct PANGEASENSESSYSTEM_API FPangeaBelief
{
	GENERATED_BODY()

	static constexpr int32 SenseCount = static_cast<int32>(EPangeaSense::Count);

	/** Null for a noise nobody is known to have made. */
	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	TWeakObjectPtr<AActor> Target;

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	EPangeaRelation Relation = EPangeaRelation::Neutral;

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	EPangeaBeliefState State = EPangeaBeliefState::Unaware;

	/** All senses together, from 0 to 1. */
	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	float Confidence = 0.0f;

	/** Danger from 0 to 1. */
	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	float Threat = 0.0f;

	/** Where the creature believes the target is. Hearing and smell are less exact than sight. */
	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	FVector LastKnownLocation = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	FVector LastKnownVelocity = FVector::ZeroVector;

	/** The target is somewhere within this distance of LastKnownLocation. Grows while contact is broken. */
	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	float Uncertainty = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	EPangeaSense StrongestSense = EPangeaSense::Sight;

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	EPangeaLossReason LossReason = EPangeaLossReason::None;

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	float SecondsInState = 0.0f;

	float SenseConfidence[SenseCount] = {};
	float SecondsSinceSense[SenseCount] = { 1000.0f, 1000.0f, 1000.0f, 1000.0f, 1000.0f, 1000.0f, 1000.0f };

	/** Time the target has been in view; runs back while something hides it. Decides about the reaction time. */
	float SecondsInView = 0.0f;

	/** Seconds since the location was exact, and since it was changed at all. */
	float SecondsSinceExact = 1000.0f;
	float SecondsSinceMoved = 1000.0f;

	/** Seconds since the pack was told where the target is. */
	float SecondsSinceTold = 0.0f;

	/** How close a timid creature is to running from this target, which it sees nearby. At 1 it runs. */
	float Unease = 0.0f;

	/** The creature ran from this target and stays wary of it until its unease is gone, even while it does not see it. */
	bool bShaken = false;

	/** The creature showed itself or was caught sneaking; the next step is the attack. */
	bool bStalkOver = false;
	float StalkSeconds = 0.0f;
	float WatchedSeconds = 0.0f;

	/** Distance at which a calm creature last looked up at this target, 0 when it has not yet, and how long it has looked this time. */
	float GlancedFrom = 0.0f;
	float GlancedSeconds = 0.0f;

	/** Last results of the sight check. */
	EPangeaLossReason SightProblem = EPangeaLossReason::OutOfRange;
	float LastVisibleShare = 0.0f;

	/** The creature has dealt with this scent and ignores it until it has been gone for a while. */
	bool bScentSettled = false;

	/** ACF had this target in its threat list or as its target at the last step. */
	bool bFighting = false;

	bool IsActive(EPangeaSense Sense) const;
	bool IsSensed() const;

	/**
	 * Like IsSensed, but a scent neither keeps nor restores contact with a target that was found: it hangs in the air
	 * long after the target has left.
	 */
	bool HasContact() const;

	/** The creature searches for the target, or another sense than sight has told it that someone is there. SuspectAt is the border of its species. */
	bool IsExpected(float SuspectAt) const;

	/** Nothing but a scent tells the creature that someone is there. */
	bool IsOnlySmelled() const;

	/** How clearly the creature hears the target, or feels its steps, right now. 0 while it sees the target. */
	float GetHeardUnseen() const;

	/**
	 * True when no sense says anything. Looks at the senses themselves: Confidence lags behind a sign that has just arrived,
	 * and a target in view counts before the creature has recognized it.
	 */
	bool IsEmpty() const;
};

/** One thing that happened between a creature and a target. */
USTRUCT(BlueprintType)
struct PANGEASENSESSYSTEM_API FPangeaEpisode
{
	GENERATED_BODY()

	/** Noticed, Lost, HurtMe or GaveUp. */
	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	FName Event;

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	FVector Location = FVector::ZeroVector;

	/** World time in seconds. */
	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	float Time = 0.0f;
};

/** What stays of a target after the belief is gone. */
USTRUCT(BlueprintType)
struct PANGEASENSESSYSTEM_API FPangeaMemory
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	TWeakObjectPtr<AActor> Target;

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	int32 TimesNoticed = 0;

	/** Damage the target did to the creature. */
	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	float DamageTaken = 0.0f;

	/** World time of the last contact. */
	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	float LastTime = 0.0f;

	/** The newest five, oldest first. */
	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	TArray<FPangeaEpisode> Episodes;
};

/** One point of the scent that a character leaves in the wind. */
struct FPangeaScentPoint
{
	FVector Location = FVector::ZeroVector;
	float Radius = 0.0f;

	/** 1 is a healthy body right beside it, 0 is gone. */
	float Strength = 0.0f;

	/** World time at which the scent left the body. */
	float Time = 0.0f;
};

/** Feelings of a creature, each from 0 to 1. */
USTRUCT(BlueprintType)
struct PANGEASENSESSYSTEM_API FPangeaEmotions
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	float Fear = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	float Aggression = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	float Curiosity = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Senses")
	float Alertness = 0.0f;

	/** Strongest feeling. More than one enemy at once turns strong fear into panic. */
	EPangeaMood GetMood(int32 Enemies) const;
};
