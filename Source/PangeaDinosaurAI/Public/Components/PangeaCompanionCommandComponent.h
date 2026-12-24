#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"

#include "Commands/PangeaCompanionOrder.h"

#include "PangeaCompanionCommandComponent.generated.h"

class AACFAIController;
class AACFCharacter;
class APDDinosaurBase;
class APlayerController;
struct FACFDamageEvent;

/**
 * The player's side of companion control: it keeps the list of tamed creatures near the player, runs the command wheel
 * and carries out orders through ACF's AI commands. Put it on the player controller, so it keeps working while riding.
 */
UCLASS(ClassGroup = (Pangea), Blueprintable, meta = (BlueprintSpawnableComponent))
class PANGEADINOSAURAI_API UPangeaCompanionCommandComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPangeaCompanionCommandComponent();

	/** Opens the command wheel. Hold the key, point with the mouse or right stick, release to give the order. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Companions")
	void OpenWheel();

	/** Closes the wheel and gives the order it points at, if any. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Companions")
	void CloseWheel();

	/** True while the wheel is open. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	bool IsWheelOpen() const
	{
		return bWheelOpen;
	}

	/** Order the open wheel points at. Returns false while it points at nothing. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	bool GetPointedOrder(EPangeaCompanionOrder& OutOrder) const;

	/** Gives Order to the chosen recipient, or to every free companion in CommandRange. Returns how many obey. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Pangea|Companions")
	int32 GiveOrder(EPangeaCompanionOrder Order);

	/** Chooses the next creature as the recipient of orders; after the last one, everyone again. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Companions")
	void SelectNextRecipient();

	/** Creature that gets the next order, or null when everyone does. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	APDDinosaurBase* GetRecipient() const
	{
		return Recipient.Get();
	}

	/** Living tamed creatures, in the order they were first seen. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	TArray<APDDinosaurBase*> GetCompanions() const;

	/** What Creature does right now, for example "Following". */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	FText GetActivityText(const APDDinosaurBase* Creature) const;

	/** Name of Order for the player. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Companions")
	static FText GetOrderText(EPangeaCompanionOrder Order);

	/** Order at Pointer, a direction with Y up and length 0 to 1. Returns false near the middle. */
	static bool GetOrderAt(const FVector2D& Pointer, EPangeaCompanionOrder& OutOrder);

	/** Pawn the companions follow: the player or the creature the player rides. */
	APawn* GetLeader() const;

	/** Target of the attack order that is being given. */
	AActor* GetAttackTarget() const
	{
		return AttackTarget.Get();
	}

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Orders to everyone reach companions this close to the player. An order to one chosen creature always reaches it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Companions", meta = (ClampMin = "0.0", Units = "cm"))
	float CommandRange = 8000.0f;

	/** A following companion that falls this far behind appears next to the player. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Companions", meta = (ClampMin = "0.0", Units = "cm"))
	float CatchUpDistance = 7000.0f;

	/** How far away the player can point out a place or a target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Companions", meta = (ClampMin = "0.0", Units = "cm"))
	float PointingRange = 6000.0f;

private:
	/** The leader hit something or was hit: following companions join in. */
	UFUNCTION()
	void HandleLeaderInflictedDamage(const FACFDamageEvent& DamageEvent);

	UFUNCTION()
	void HandleLeaderReceivedDamage(const FACFDamageEvent& DamageEvent);

	/** A tamed creature and what its AI has been told so far. */
	struct FCompanion
	{
		TWeakObjectPtr<APDDinosaurBase> Creature;

		/** Controller that knows the Pangea commands. A dismount or a load gives the creature a new one. */
		TWeakObjectPtr<AACFAIController> BriefedController;

		/** Order revision that BriefedController carries out. */
		int32 Revision = INDEX_NONE;
	};

	void RefreshCompanions();
	void UpdateLeader();
	void UpdateCompanion(FCompanion& Companion) const;
	void JoinFight(AActor* Enemy);
	void SetWheelOpen(bool bOpen);
	bool FindPointedPlace(FVector& OutPlace) const;
	AActor* FindPointedTarget() const;
	void Notify(const FText& Message) const;

	APlayerController* GetPlayer() const;

	TArray<FCompanion> Companions;
	TWeakObjectPtr<APDDinosaurBase> Recipient;
	TWeakObjectPtr<AActor> AttackTarget;
	TWeakObjectPtr<AACFCharacter> ObservedLeader;
	FTimerHandle RefreshTimer;
	FVector2D WheelPointer = FVector2D::ZeroVector;
	bool bWheelOpen = false;
};
