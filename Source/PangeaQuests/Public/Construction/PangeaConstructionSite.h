#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "PangeaConstructionSite.generated.h"

class UPangeaWorldStateSubsystem;
class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPangeaConstructionProgressSignature, float, Progress);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FPangeaConstructionCompletedSignature);

/** Speeds up construction while a world-state flag is set, for example PartyHelpsConstruction (board N0075_OPT02). */
USTRUCT(BlueprintType)
struct PANGEAQUESTS_API FPangeaBuildSpeedBonus
{
	GENERATED_BODY()

	/** Flag that grants the bonus while it is set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Construction", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag Flag;

	/** Build speed multiplier while the flag is set. Bonuses multiply with each other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Construction", meta = (ClampMin = "0.01"))
	float SpeedMultiplier = 1.0f;
};

/**
 * A structure the camp builds over time, such as the palisade Huscarl starts after the timber quest (board S3.1,
 * n_767230).
 *
 * Construction starts with StartConstruction and then advances on its own. The stage meshes (static mesh components
 * tagged with StageComponentTag, revealed in name order) appear as progress passes each stage. Progress is written to
 * the world state as a percentage, so it is saved, restored on load, and readable by quests and dialogue (camp safety,
 * NPC morale). World-state flags such as PartyHelpsConstruction speed it up.
 */
UCLASS(Blueprintable)
class PANGEAQUESTS_API APangeaConstructionSite : public AActor
{
	GENERATED_BODY()

public:
	APangeaConstructionSite();

	/** Starts (or resumes) construction. Does nothing when it is already running or finished. Server only. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Construction")
	void StartConstruction();

	/** Progress from 0 to 1. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Construction")
	float GetProgress() const;

	/** True once construction has started. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Construction")
	bool IsUnderConstruction() const;

	/** True once progress reached 1. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Construction")
	bool IsComplete() const;

	/** Current build speed multiplier: the product of every active bonus. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Construction")
	float GetBuildSpeedMultiplier() const;

	/** Broadcast whenever progress changes, on server and clients. */
	UPROPERTY(BlueprintAssignable, Category = "Pangea|Construction")
	FPangeaConstructionProgressSignature OnProgressChanged;

	/** Broadcast once, when construction finishes. */
	UPROPERTY(BlueprintAssignable, Category = "Pangea|Construction")
	FPangeaConstructionCompletedSignature OnCompleted;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Seconds to build from nothing to complete at a speed multiplier of 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Construction", meta = (ClampMin = "1.0", Units = "s"))
	float BuildSeconds = 240.0f;

	/** Seconds between progress updates. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Construction", meta = (ClampMin = "0.1", Units = "s"))
	float UpdateInterval = 1.0f;

	/** World-state key that stores progress as a percentage (0 to 100), for example ConstructionProgress. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Construction", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag ProgressKey;

	/** World-state flag raised when construction starts, so a loaded game resumes it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Construction", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag StartedKey;

	/** Bonuses that speed up construction while their flag is set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Construction")
	TArray<FPangeaBuildSpeedBonus> SpeedBonuses;

	/** Static mesh components with this tag are the build stages, revealed one by one in name order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Construction")
	FName StageComponentTag = TEXT("ConstructionStage");

private:
	UFUNCTION()
	void OnRep_Progress();

	void AdvanceConstruction();
	void ApplyProgress(float NewProgress);
	void RefreshStages() const;

	UPangeaWorldStateSubsystem* GetWorldState() const;

	/** Progress from 0 to 1. */
	UPROPERTY(Transient, ReplicatedUsing = OnRep_Progress)
	float Progress = 0.0f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Stages;

	FTimerHandle BuildTimer;
	bool bStarted = false;
};
