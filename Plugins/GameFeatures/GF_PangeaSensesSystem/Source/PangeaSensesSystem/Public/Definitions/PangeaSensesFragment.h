#pragma once

#include "CoreMinimal.h"
#include "Definitions/PangeaDefinitionFragment.h"

#include "Types/PangeaSenseTypes.h"

#include "PangeaSensesFragment.generated.h"

class UACFAIStatesDataAsset;

/** What a species senses and what it does about it. A creature without this fragment uses the engine's AI perception. */
UCLASS(BlueprintType, EditInlineNew, meta = (DisplayName = "Senses"))
class PANGEASENSESSYSTEM_API UPangeaSensesFragment : public UPangeaDefinitionFragment
{
	GENERATED_BODY()

public:
	/** Farthest distance at which the creature sees a standing person by day. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Sight", meta = (ClampMin = "0.0", Units = "cm"))
	float SightRange = 2500.0f;

	/** Half of the angle in which the creature sees sharply. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Sight", meta = (ClampMin = "1.0", ClampMax = "180.0", Units = "deg"))
	float FocalHalfAngle = 60.0f;

	/** Half of the whole field of view. Beside the sharp part the creature only sees shapes that are near. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Sight", meta = (ClampMin = "1.0", ClampMax = "180.0", Units = "deg"))
	float PeripheralHalfAngle = 100.0f;

	/** Share of its sight that is left in full darkness. 1 for a night hunter. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Sight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SightInDarkness = 0.4f;

	/** 1 hears a running person at 13 m; 2 twice as far, 0 not at all. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Hearing", meta = (ClampMin = "0.0"))
	float Hearing = 1.0f;

	/** Share of a noise a wall takes away. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Hearing", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WallMuffling = 0.4f;

	/** How well the creature smells. 1 smells a person about 30 m away when the breeze blows from the person to the creature; a higher value notices thin scent sooner, 0 has no nose. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Smell", meta = (ClampMin = "0.0"))
	float Nose = 1.0f;

	/** What the creature does about the scent of a player or an enemy it neither sees nor hears. Watch, Follow and Flee need AI States. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Smell")
	EPangeaScentReaction ScentReaction = EPangeaScentReaction::Follow;

	/** How long a creature that watches stares to where a scent comes from. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Smell", meta = (ClampMin = "0.0", Units = "s"))
	float WatchSeconds = 6.0f;

	/** A peaceful creature follows a scent only this far from its home. It chases the scent of an enemy anywhere. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Smell", meta = (ClampMin = "0.0", Units = "cm"))
	float CuriousRange = 1500.0f;

	/** How long a calm creature looks up at a player it notices, or at a loud noise. It looks again each time the player has halved the distance. 0 never looks up. Needs AI States. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Belief", meta = (ClampMin = "0.0", Units = "s"))
	float GlanceSeconds = 2.5f;

	/** How strongly the creature itself smells, for hunters and for the player's scent vision. A person has 1. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Smell", meta = (ClampMin = "0.0"))
	float OwnScent = 1.0f;

	/** Distance at which running steps are felt through the ground. Heavy bodies are felt farther. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Vibration", meta = (ClampMin = "0.0", Units = "cm"))
	float VibrationRange = 600.0f;

	/** The creature must see something for this long before it believes its eyes. Does not count for somebody it already smelled, heard or lost. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Belief", meta = (ClampMin = "0.0", Units = "s"))
	float ReactionSeconds = 0.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Belief", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float SuspectAt = 0.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Belief", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float DetectAt = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Belief", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float TrackAt = 0.95f;

	/** Seconds in which full certainty fades once every sense has lost the target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Belief", meta = (ClampMin = "0.5", Units = "s"))
	float ForgetSeconds = 12.0f;

	/** How long the creature remembers whom it met and who hurt it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Belief", meta = (ClampMin = "0.0", Units = "s"))
	float MemorySeconds = 300.0f;

	/** The creature goes to look at suspicious signs and searches for enemies it lost. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Hunting")
	bool bHunts = true;

	/** How long it looks at a suspicious sign before it walks there. Shorter when it sees who it is. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Hunting", meta = (EditCondition = "bHunts", ClampMin = "0.0", Units = "s"))
	float HesitationSeconds = 0.8f;

	/** How long it looks around at a suspicious place before it gives up. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Hunting", meta = (EditCondition = "bHunts", ClampMin = "0.0", Units = "s"))
	float LookAroundSeconds = 4.0f;

	/** How long it searches for an enemy it lost. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Hunting", meta = (EditCondition = "bHunts", ClampMin = "0.0", Units = "s"))
	float SearchSeconds = 25.0f;

	/** How far around the last known place it searches. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Hunting", meta = (EditCondition = "bHunts", ClampMin = "100.0", Units = "cm"))
	float SearchRadius = 1500.0f;

	/** The creature sneaks up on a target that has not seen it, freezes while it is looked at and attacks from close by. Prey that runs nearby is attacked at once. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Stalking")
	bool bStalks = false;

	/** From this distance a stalking creature attacks. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Stalking", meta = (EditCondition = "bStalks", ClampMin = "0.0", Units = "cm"))
	float AmbushDistance = 800.0f;

	/** It attacks when the prey stares at it for this long. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Stalking", meta = (EditCondition = "bStalks", ClampMin = "0.0", Units = "s"))
	float StaredownSeconds = 1.5f;

	/** It attacks at the latest after this time. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Stalking", meta = (EditCondition = "bStalks", ClampMin = "0.0", Units = "s"))
	float MaxStalkSeconds = 20.0f;

	/** The creature runs from people and enemies it sees nearby. First it stops and stares. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Fear")
	bool bTimid = false;

	/** Nobody farther away than this makes it nervous. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Fear", meta = (EditCondition = "bTimid", ClampMin = "0.0", Units = "cm"))
	float TimidDistance = 700.0f;

	/** How long it bears the sight of an upright person at Timid Distance before it runs. Right in front of it, it bears a quarter of that. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Fear", meta = (EditCondition = "bTimid", ClampMin = "0.1", Units = "s"))
	float NerveUpright = 1.2f;

	/** The same for a crouched person. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Fear", meta = (EditCondition = "bTimid", ClampMin = "0.1", Units = "s"))
	float NerveCrouched = 4.0f;

	/** How long it takes to calm down once nobody frightens it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Fear", meta = (EditCondition = "bTimid", ClampMin = "0.1", Units = "s"))
	float CalmDownSeconds = 3.0f;

	/** How long it stays away and looks back after it ran from somebody, before it dares to return. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Fear", meta = (EditCondition = "bTimid", ClampMin = "0.1", Units = "s"))
	float KeepAwaySeconds = 20.0f;

	/** Somebody who has fed it does not frighten it while they crouch. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Fear", meta = (EditCondition = "bTimid"))
	bool bTrustsWhoFedIt = true;

	/** Share of its health below which the creature runs from a fight. 0 fights to the end. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Fear", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FleeBelowHealth = 0.0f;

	/** It stops running at this distance. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Fear", meta = (ClampMin = "100.0", Units = "cm"))
	float FleeDistance = 2000.0f;

	/** It stops running at the latest after this time, for example when it is cornered. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Fear", meta = (ClampMin = "4.0", Units = "s"))
	float MaxFleeSeconds = 15.0f;

	/** Others of the species within this distance hear about a find. 0 for a loner. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Pack", meta = (ClampMin = "0.0", Units = "cm"))
	float PackRange = 0.0f;

	/** How much the others believe a find. Below Track At they come to look, but attack only what they see for themselves; from Track At on they attack at once. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Pack", meta = (EditCondition = "PackRange > 0", ClampMin = "0.0", ClampMax = "1.0"))
	float PackTrust = 0.8f;

	/** Whoever sees the enemy tells the others again after this time. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Pack", meta = (EditCondition = "PackRange > 0", ClampMin = "0.5", Units = "s"))
	float PackReportSeconds = 3.0f;

	/** When one of an ACF group attacks, the whole group does, even those who have not seen the enemy. Off: everyone needs their own senses. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|Pack")
	bool bAttacksAsGroup = true;

	/** ACF states of the creature, with the hunting states and their selector. Everything in Hunting, Stalking and Fear needs it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses|AI")
	TObjectPtr<UACFAIStatesDataAsset> AIStates;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
