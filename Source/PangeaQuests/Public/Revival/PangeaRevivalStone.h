#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"

#include "PangeaRevivalStone.generated.h"

class UStaticMeshComponent;

/**
 * A place where the player returns to life (board N0125, N0126). The stone stays hidden until RequiredFlag is set.
 * A dead player revives at the closest unlocked stone or PlayerStart.
 */
UCLASS(Blueprintable)
class PANGEAQUESTS_API APangeaRevivalStone : public AActor
{
	GENERATED_BODY()

public:
	APangeaRevivalStone();

	/** Returns where a player who died at DeathLocation revives: the closest unlocked revival stone or PlayerStart. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Revival", meta = (WorldContext = "WorldContextObject"))
	static FTransform FindRevivalTransform(const UObject* WorldContextObject, FVector DeathLocation);

	/** True when players can revive at this stone. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Revival")
	bool IsUnlocked() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Runs when the stone appears or disappears, and once at the start. Use it for effects and map markers. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Pangea|Revival")
	void OnUnlockedChanged(bool bUnlocked);

	/** Scene root; place it on the ground. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Revival")
	TObjectPtr<USceneComponent> Root;

	/** What the player sees. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Revival")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Where the revived player stands. Keep it above the ground, clear of the mesh. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pangea|Revival")
	TObjectPtr<USceneComponent> RevivalPoint;

	/** World-state flag that unlocks the stone. Leave empty for a stone that is always unlocked. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pangea|Revival", meta = (Categories = "Pangea.WorldState"))
	FGameplayTag RequiredFlag;

private:
	UFUNCTION()
	void HandleWorldStateChanged(FGameplayTag Key, int32 NewValue);

	void Refresh();
};
