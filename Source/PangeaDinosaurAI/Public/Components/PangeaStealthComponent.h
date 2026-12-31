#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "PangeaStealthComponent.generated.h"

class AACFAIController;
class AACFCharacter;
class APlayerController;

/** How a creature noticed the player. */
enum class EPangeaNotice : uint8
{
	Senses,
	/** An enemy hears the player, or feels the steps, and does not see anybody. */
	Sound,
	/** An enemy has lost the player and looks for them. */
	Searching,
	/** An enemy smells the player and knows nothing more. */
	Scent,
	/** A calm creature smells the player. It is no danger, but it may leave or come to look. */
	CalmScent,
	/** A calm creature hears the player, or feels the steps, and does not see anybody. It is no danger. */
	CalmSound,
	/** A timid creature sees the player and is about to run. It is no danger. */
	Shy
};

/** The creature noticed the player but is no danger. */
constexpr bool IsHarmless(const EPangeaNotice Notice)
{
	return Notice == EPangeaNotice::CalmScent || Notice == EPangeaNotice::CalmSound || Notice == EPangeaNotice::Shy;
}

/** What one enemy can tell about the player at a moment. */
struct FPangeaExposure
{
	/** Distance to the player and the farthest distance at which the enemy sees a standing person, in cm. */
	float Distance = 0.0f;
	float SightRadius = 2000.0f;

	/** Angle between the enemy's view and the player, and half of its field of view, in degrees. */
	float Angle = 0.0f;
	float HalfFieldOfView = 90.0f;

	/** Nothing solid stands between the two. */
	bool bClearView = false;

	/** Speed of the player in cm/s. */
	float Speed = 0.0f;

	bool bCrouched = false;
	bool bProne = false;
};

/**
 * Knows how much every enemy is aware of the player. Creatures with their own senses (GF_PangeaSensesSystem) report it here.
 * For all other enemies, such as people, it does the noticing itself: it takes the player out of the engine's sight sense and
 * fills an awareness value by distance, angle, line of sight, posture and noise. When that is full, the enemy gets ACF's
 * normal perception event and fights as usual. Put it on the player controller.
 */
UCLASS(ClassGroup = (Pangea), Blueprintable, meta = (BlueprintSpawnableComponent))
class PANGEADINOSAURAI_API UPangeaStealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	/** An enemy that is noticing the player. */
	struct FWatcher
	{
		TWeakObjectPtr<AACFAIController> Controller;

		/** From 0 (unaware) to 1 (attacks). */
		float Awareness = 0.0f;

		/** Seconds since the enemy last saw or heard the player. */
		float SecondsUnseen = 0.0f;

		/** Seconds since the enemy began to fight the player; negative while it does not. */
		float SecondsAlert = -1.0f;

		/** The enemy has its own senses and reports by itself. */
		bool bReports = false;
		float SecondsSinceReport = 0.0f;
		EPangeaNotice Notice = EPangeaNotice::Senses;
	};

	UPangeaStealthComponent();

	/** Highest awareness of all enemies, from 0 (hidden) to 1 (found). */
	UFUNCTION(BlueprintPure, Category = "Pangea|Stealth")
	float GetHighestAwareness() const;

	/** Awareness that Exposure adds per second. */
	static float GetAwarenessRate(const FPangeaExposure& Exposure);

	/** For a creature with its own senses: how aware it is of the player, and whether it attacks. */
	void ReportAwareness(AACFAIController& Controller, float Awareness, bool bAlert, EPangeaNotice Notice);

	/** The player's own character, also while riding. */
	const AACFCharacter* GetHero() const
	{
		return Hero.Get();
	}

	const TArray<FWatcher>& GetWatchers() const
	{
		return Watchers;
	}

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	/** Seconds in which an enemy forgets a player it had almost found. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Stealth", meta = (ClampMin = "0.1", Units = "s"))
	float SecondsToForget = 6.0f;

private:
	APlayerController* GetPlayer() const;

	/** Remembers the player's own character. While riding, that is the rider and not the mount. */
	void UpdateHero();

	void UpdateWatcher(FWatcher& Watcher, float DeltaTime);

	/** Returns false when Controller has no reason to look for the player. */
	bool IsEnemy(const AACFAIController& Controller) const;

	FPangeaExposure GetExposure(const AACFAIController& Controller) const;

	TWeakObjectPtr<AACFCharacter> Hero;
	TArray<FWatcher> Watchers;
};
