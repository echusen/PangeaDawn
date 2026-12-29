// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "PangeaDangerZone.generated.h"

class APawn;
class APlayerController;
class UBoxComponent;

/**
 * A region that only strong creatures can cross. It hurts players who enter on foot or on a mount that is not in
 * SafeMounts; a weak mount takes the damage instead of its rider. Wild creatures are not affected.
 */
UCLASS(Blueprintable)
class PANGEADINOSAURAI_API APangeaDangerZone : public AActor
{
	GENERATED_BODY()

public:
	APangeaDangerZone();

	/** True when Pawn can cross the region without damage. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Danger Zone")
	bool IsSafeFor(const APawn* Pawn) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The region. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Danger Zone")
	TObjectPtr<UBoxComponent> Volume;

	/** Creatures that carry their rider through safely. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Danger Zone")
	TArray<TSubclassOf<APawn>> SafeMounts;

	/** Health lost per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Danger Zone", meta = (ClampMin = "0.0"))
	float DamagePerSecond = 30.0f;

	/** Seconds between entering and the first damage, so the player can turn back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Danger Zone", meta = (ClampMin = "0.0", Units = "s"))
	float GraceSeconds = 3.0f;

	/** Shown when a player enters without protection. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Danger Zone")
	FText WarningMessage;

private:
	void CheckPlayers();

	/** Seconds each player has spent in the region without protection. */
	TMap<TWeakObjectPtr<APlayerController>, float> ExposedSeconds;
};
