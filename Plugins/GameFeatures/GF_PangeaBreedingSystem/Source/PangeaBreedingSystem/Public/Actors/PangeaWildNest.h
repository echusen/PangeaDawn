// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ALSSavableInterface.h"
#include "GameFramework/Actor.h"
#include "Interfaces/ACFInteractableInterface.h"

#include "PangeaWildNest.generated.h"

class APawn;
class UACFInteractableComponent;
class UPangeaEggItem;
class USoundBase;
class USphereComponent;
class UStaticMeshComponent;

/** Broadcast on the server when a pawn took the egg out of the nest. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FPangeaEggStolenSignature, APawn*, Thief);

/**
 * A nest in the wild that holds one egg. Interacting steals the egg into the thief's inventory and provokes every
 * untamed creature of the egg's species within GuardRadius, so the player fights the parents or runs.
 * The parents lay a new egg after RespawnSeconds.
 */
UCLASS(Blueprintable)
class PANGEABREEDINGSYSTEM_API APangeaWildNest : public AActor, public IACFInteractableInterface, public IALSSavableInterface
{
	GENERATED_BODY()

public:
	APangeaWildNest();

	/** True while an egg lies in the nest. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Nest")
	bool HasEgg() const
	{
		return bHasEgg;
	}

	/** Server only. Moves the egg into Thief's inventory and provokes the parents. Returns false, leaving the egg, when Thief cannot carry it. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Pangea|Nest")
	bool StealEgg(APawn* Thief);

	/** Fired on the server after the egg was stolen. */
	UPROPERTY(BlueprintAssignable, Category = "Pangea|Nest")
	FPangeaEggStolenSignature OnEggStolen;

	// IACFInteractableInterface
	virtual void OnInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType) override;
	virtual FText GetInteractableName_Implementation() override;
	virtual bool CanBeInteracted_Implementation(APawn* Pawn) override;

	// IALSSavableInterface
	virtual void OnLoaded_Implementation() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Scene root; place it on the ground. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Nest")
	TObjectPtr<USceneComponent> Root;

	/** The nest itself. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Nest")
	TObjectPtr<UStaticMeshComponent> NestMesh;

	/** The egg. Hidden while the nest is empty. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Nest")
	TObjectPtr<UStaticMeshComponent> EggMesh;

	/** Overlap volume the player's ACF interaction sphere detects. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Nest")
	TObjectPtr<USphereComponent> InteractionVolume;

	/** ACF interaction settings: prompt name, action tag and montage. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Nest")
	TObjectPtr<UACFInteractableComponent> Interactable;

	/** Egg item the thief receives. Required. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Nest")
	TSubclassOf<UPangeaEggItem> EggItem;

	/** Creatures of the egg's species within this distance defend the nest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Nest", meta = (ClampMin = "0.0", Units = "cm"))
	float GuardRadius = 4000.0f;

	/** Seconds until a stolen egg is replaced. 0 leaves the nest empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Nest", meta = (ClampMin = "0.0", Units = "s"))
	float RespawnSeconds = 600.0f;

	/** Experience for stealing the egg. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Nest", meta = (ClampMin = "0"))
	int32 StealExperience = 60;

	/** Played at the nest when the egg is stolen, for example a parent's alarm call. Optional. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Nest")
	TObjectPtr<USoundBase> AlarmSound;

private:
	UFUNCTION()
	void OnRep_HasEgg();

	void SetHasEgg(bool bNewHasEgg);
	void LayEgg();
	void RefreshEgg();
	void StartRespawnTimer();
	void ProvokeParents(APawn& Thief) const;

	// shortcut: the time left until the next egg is not saved, so the wait starts over after a load.
	UPROPERTY(SaveGame, ReplicatedUsing = OnRep_HasEgg)
	bool bHasEgg = true;

	FTimerHandle RespawnTimer;
};
