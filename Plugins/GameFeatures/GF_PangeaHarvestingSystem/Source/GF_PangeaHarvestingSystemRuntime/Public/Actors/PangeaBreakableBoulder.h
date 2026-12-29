#pragma once

#include "CoreMinimal.h"

#include "Actors/PangeaHarvestable.h"

#include "PangeaBreakableBoulder.generated.h"

class UGeometryCollection;
class UGeometryCollectionComponent;
class UNiagaraSystem;
class USoundBase;
class UStaticMeshComponent;

/**
 * A boulder too big for a pickaxe. Only a charging creature smashes it. It then breaks into physical pieces and leaves
 * rubble that is gathered by hand. Leave Definition empty; the rubble brings its own.
 */
UCLASS()
class GF_PANGEAHARVESTINGSYSTEMRUNTIME_API APangeaBreakableBoulder : public APangeaHarvestable
{
	GENERATED_BODY()

public:
	APangeaBreakableBoulder();

	/** True once a charge has broken the boulder. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Harvesting")
	bool IsSmashed() const
	{
		return bSmashed;
	}

	/** Returns the damage only when a charge smashes the boulder. It stops blocking at once. */
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	virtual void OnInteractableRegisteredByPawn_Implementation(APawn* Pawn) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The whole boulder. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Boulder")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Fractured version of the mesh. It takes the mesh's place when the boulder breaks. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Boulder")
	TObjectPtr<UGeometryCollection> Pieces;

	/** Rubble node to gather afterwards. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Boulder")
	TSubclassOf<APangeaHarvestable> RubbleClass;

	/** How many rubble nodes are left behind. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Boulder", meta = (ClampMin = "0", ClampMax = "12"))
	int32 RubbleCount = 4;

	/** Seconds until rubble that nobody gathered disappears. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Boulder", meta = (ClampMin = "1.0", Units = "s"))
	float RubbleSeconds = 300.0f;

	/** Seconds until the broken boulder and its pieces are removed. The spawner starts counting then. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Boulder", meta = (ClampMin = "1.0", Units = "s"))
	float GoneAfterSeconds = 8.0f;

	/** Speed the pieces fly with. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Boulder", meta = (ClampMin = "0.0", Units = "cm/s"))
	float ThrowSpeed = 900.0f;

	/** Shown to a player who comes close, so they learn how to break it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Boulder")
	FText HintMessage = NSLOCTEXT("PangeaHarvest", "BoulderHint", "Too big for a pickaxe. A charging Triceratops could smash it.");

	/** Sound of the boulder breaking. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Boulder|Feedback")
	TObjectPtr<USoundBase> SmashSound;

	/** Dust and splinters. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Boulder|Feedback")
	TObjectPtr<UNiagaraSystem> SmashEffect;

private:
	UFUNCTION()
	void OnRep_Smashed();

	void ShowPieces();
	void CrackPieces();
	void ThrowPieces();
	void LetPiecesSink();
	void LeaveRubble();

	UPROPERTY(ReplicatedUsing = OnRep_Smashed)
	bool bSmashed = false;

	/** Direction of the blow; the pieces fly this way. */
	UPROPERTY(Replicated)
	FVector_NetQuantizeNormal BlowDirection = FVector::ForwardVector;

	UPROPERTY(Transient)
	TObjectPtr<UGeometryCollectionComponent> PiecesComponent;
};
