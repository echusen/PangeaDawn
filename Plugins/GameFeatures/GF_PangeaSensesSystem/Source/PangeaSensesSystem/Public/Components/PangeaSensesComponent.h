#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

#include "Types/PangeaSenseTypes.h"

#include "PangeaSensesComponent.generated.h"

class AACFAIController;
class AACFCharacter;
class APDDinosaurBase;
class UPangeaCreatureState;
class UPangeaSensesFragment;
class UPangeaSensesSubsystem;
struct FACFDamageEvent;
struct FPangeaPlace;

/** What a creature wants to do because of its senses. Fights are up to ACF. */
UENUM(BlueprintType)
enum class EPangeaInstinct : uint8
{
	/** Nothing, or a fight. */
	None,
	/** Stand still and look to where a scent comes from. */
	Watch,
	/** Look at a suspicious sign and walk there, or follow a scent. */
	Investigate,
	/** Look for an enemy that got away. */
	Search,
	/** Sneak up on prey. */
	Stalk,
	/** Run from danger. */
	Flee
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FPangeaBeliefSignature, UPangeaSensesComponent*, Senses, const FPangeaBelief&, Belief, EPangeaBeliefState, PreviousState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FPangeaInstinctSignature, UPangeaSensesComponent*, Senses, EPangeaInstinct, Instinct);

/**
 * Eyes, ears, nose and memory of a wild creature. It turns what the creature senses into beliefs about everyone around it,
 * decides whether to investigate, search, stalk or flee, and hands enemies it is sure of to ACF, which does the fighting.
 *
 * The senses fragment of the creature definition configures it; without one it does nothing. The GF_PangeaSensesSystem
 * feature adds it to every creature. Tamed and ridden creatures use ACF's own perception. Server only.
 */
UCLASS(ClassGroup = (Pangea), Blueprintable, meta = (BlueprintSpawnableComponent))
class PANGEASENSESSYSTEM_API UPangeaSensesComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPangeaSensesComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** True while the creature is wild, alive and drives itself. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Senses")
	bool IsSensing() const
	{
		return bSensing;
	}

	UFUNCTION(BlueprintPure, Category = "Pangea|Senses")
	EPangeaInstinct GetInstinct() const
	{
		return Instinct;
	}

	UFUNCTION(BlueprintPure, Category = "Pangea|Senses")
	const TArray<FPangeaBelief>& GetBeliefs() const
	{
		return Beliefs;
	}

	/** Returns false when the creature knows nothing about Target. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Senses")
	bool GetBelief(const AActor* Target, FPangeaBelief& OutBelief) const;

	UFUNCTION(BlueprintPure, Category = "Pangea|Senses")
	const TArray<FPangeaMemory>& GetMemories() const
	{
		return Memories;
	}

	UFUNCTION(BlueprintPure, Category = "Pangea|Senses")
	FPangeaEmotions GetEmotions() const
	{
		return Emotions;
	}

	UFUNCTION(BlueprintPure, Category = "Pangea|Senses")
	EPangeaMood GetMood() const;

	/** Tells the creature about Target, for example from a quest or a trap. Certainty 1 makes it attack an enemy at once. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Pangea|Senses")
	void Tell(AActor* Target, FVector Location, float Certainty = 0.8f);

	/** The creature forgets Target and what it did. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Pangea|Senses")
	void Forget(AActor* Target);

	/** Plain English lines on what the creature believes and why, for debugging. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Senses")
	FString Explain() const;

	/** Broadcast when the creature becomes more or less sure about someone. */
	UPROPERTY(BlueprintAssignable, Category = "Pangea|Senses")
	FPangeaBeliefSignature OnBeliefChanged;

	/** Broadcast when the creature starts to investigate, search, stalk or flee, and when it stops. */
	UPROPERTY(BlueprintAssignable, Category = "Pangea|Senses")
	FPangeaInstinctSignature OnInstinctChanged;

	/** Called by the senses subsystem for each noise in the world. */
	void HearNoise(AActor* Source, const FVector& Location, float Range);

	// The AI states below work with these.

	/** The belief the current instinct is about, or null. */
	FPangeaBelief* GetFocus();

	/** Where the target of Belief probably is by now. */
	FVector Predict(const FPangeaBelief& Belief) const;

	const UPangeaSensesFragment* GetRules() const
	{
		return Rules;
	}

	AACFAIController* GetController() const;
	APDDinosaurBase* GetCreature() const;

	/** Its place in the pack around a target, from -1 (far left) to 1 (far right). 0 for a loner. */
	float GetFlank() const;

	/** The creature looked there and found nothing. */
	void GiveUp(FPangeaBelief& Belief);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleDamageReceived(const FACFDamageEvent& DamageEvent);

	/** Finds rules and controller again and returns whether the creature senses for itself right now. */
	bool UpdateSensing();

	/** The engine's senses would find targets on their own, so they are off while this component works. */
	void SetEngineSenses(bool bEnabled) const;
	void UpdateTickInterval();

	/** Moves the turn of the current AI state on by one frame. */
	void TurnCreature(float DeltaTime);

	/** The AI state of this plugin that runs right now, or null. */
	UPangeaCreatureState* GetCreatureState() const;
	void Stop();

	void SenseCharacters(float DeltaTime);
	void SenseEvidence(float DeltaTime);
	void SenseTarget(AACFCharacter& Target, FPangeaBelief& Belief, float DeltaTime);
	float GetSightRate(const AACFCharacter& Target, const FPangeaPlace& Place, FPangeaBelief& Belief, float DeltaTime);

	/** Share of Target's body the creature sees; -1 when the trace budget of the frame is used up. */
	float GetVisibleShare(const AACFCharacter& Target) const;
	bool IsMuffled(const FVector& Source, const AActor* Ignored) const;

	/** Adds Gain to what Sense says. Error is how far off the location may be; 0 is exact. */
	void AddSign(FPangeaBelief& Belief, EPangeaSense Sense, float Gain, const FVector& Location, float Error) const;
	void UpdateBelief(FPangeaBelief& Belief, float DeltaTime);
	void SetState(FPangeaBelief& Belief, EPangeaBeliefState NewState);

	/** A timid creature gets nervous while it sees a person or an enemy nearby. */
	void UpdateUnease(FPangeaBelief& Belief, float DeltaTime) const;

	/** Whoever has fed it may stay near a timid creature, as long as they keep low. */
	bool Trusts(const AACFCharacter& Target) const;
	void TellPack(const FPangeaBelief& Belief) const;

	/** Passes enemies the creature is sure of to ACF and takes away the ones it lost. */
	void UpdateFights();
	bool IsFightingWith(const AActor& Target) const;
	bool ShouldStalk(const FPangeaBelief& Belief) const;

	void UpdateEmotions(float DeltaTime);
	void UpdateInstinct(float DeltaTime);
	EPangeaInstinct ChooseInstinct(int32& OutFocus) const;
	bool ShouldFlee(int32& OutFocus) const;

	/** Shows the players' stealth marks. */
	void ReportToPlayers() const;
	void DrawDebug() const;

	EPangeaRelation GetRelation(const AACFCharacter& Other) const;
	bool IsAggressive() const;
	float GetHealthShare() const;
	/** Removes beliefs without losing track of the focus. */
	void RemoveBeliefs(TFunctionRef<bool(const FPangeaBelief&)> ShouldRemove);
	FPangeaBelief& FindOrAddBelief(AActor& Target, EPangeaRelation Relation);
	FPangeaMemory& Remember(AActor& Target, FName Event, const FVector& Location);
	const FPangeaMemory* FindMemory(const AActor* Target) const;
	UPangeaSensesSubsystem* GetWorldSenses() const;

	UPROPERTY(Transient)
	TObjectPtr<const UPangeaSensesFragment> Rules;

	UPROPERTY(Transient)
	TArray<FPangeaBelief> Beliefs;

	UPROPERTY(Transient)
	TArray<FPangeaMemory> Memories;

	/** Evidence and bodies the creature already knows. */
	TSet<TWeakObjectPtr<const AActor>> SeenEvidence;

	TWeakObjectPtr<AACFAIController> SensingController;
	FPangeaEmotions Emotions;
	EPangeaInstinct Instinct = EPangeaInstinct::None;
	int32 FocusIndex = INDEX_NONE;
	float SecondsFleeing = 0.0f;
	float SecondsSinceThought = 0.0f;
	float SecondsBetweenThoughts = 0.1f;
	bool bTurning = false;
	bool bSensing = false;
};
