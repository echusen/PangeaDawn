#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PangeaWorldStateSubsystem.generated.h"

class UObject;
struct FWorldContext;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FPangeaWorldStateChangedSignature, FGameplayTag, Key, int32, NewValue);

/**
 * Story flags and counters the opening chapter reads across quests and dialogues (spec section A4), for example
 * ScaredWomanReassured, DorosFled, DorosSlain, PartyHelpsConstruction and ConstructionProgress.
 *
 * Every entry is an integer keyed by a gameplay tag under Pangea.WorldState. A flag is set when its value is above
 * zero. Unknown keys read as zero, so a quest can test a flag that nothing has written yet.
 *
 * Lives on the game instance, so values survive level travel; starting a new ACF game clears them. UPangeaWorldStateSaveComponent on the player controller
 * copies them into the ACF save game and back.
 */
UCLASS()
class PANGEAQUESTS_API UPangeaWorldStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Returns the subsystem of the game instance that WorldContextObject lives in, or null outside a game. */
	static UPangeaWorldStateSubsystem* Get(const UObject* WorldContextObject);

	/** Current value of the key. Zero when it was never written. */
	UFUNCTION(BlueprintPure, Category = "Pangea|World State")
	int32 GetValue(FGameplayTag Key) const;

	/** True when the key's value is above zero. */
	UFUNCTION(BlueprintPure, Category = "Pangea|World State")
	bool IsSet(FGameplayTag Key) const;

	/** Writes the value and broadcasts OnValueChanged when it changed. Invalid keys are ignored with a warning. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|World State")
	void SetValue(FGameplayTag Key, int32 NewValue);

	/** Adds Delta to the current value (use a negative Delta to subtract) and returns the new value. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|World State")
	int32 AddValue(FGameplayTag Key, int32 Delta);

	/** Every written key and its value, for saving and debugging. */
	const TMap<FGameplayTag, int32>& GetAllValues() const;

	/** Replaces every value, for example after loading a save. Broadcasts a change for each key whose value differs. */
	void RestoreValues(const TMap<FGameplayTag, int32>& SavedValues);

	/** Broadcast after a key's value changes. */
	UPROPERTY(BlueprintAssignable, Category = "Pangea|World State")
	FPangeaWorldStateChangedSignature OnValueChanged;

private:
	void HandlePreLoadMap(const FWorldContext& WorldContext, const FString& MapName);

	UPROPERTY(Transient)
	TMap<FGameplayTag, int32> Values;
};
