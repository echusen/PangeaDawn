#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "PangeaWorldStateSaveComponent.generated.h"

/**
 * Carries the world state (UPangeaWorldStateSubsystem) in and out of the ACF save game.
 *
 * The world state lives on the game instance, which ACF's save system does not serialize. Add this component to the
 * player controller and list its class in the controller's ALS Load And Save component (Components To Save). ACF then
 * calls OnComponentSaved before it writes the component and OnComponentLoaded after it reads it back.
 */
UCLASS(ClassGroup = (Pangea), meta = (BlueprintSpawnableComponent))
class PANGEAQUESTS_API UPangeaWorldStateSaveComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPangeaWorldStateSaveComponent();

	/** Called by the ACF save system before it serializes this component: copies the world state in. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|World State")
	void OnComponentSaved();

	/** Called by the ACF save system after it deserialized this component: restores the world state. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|World State")
	void OnComponentLoaded();

private:
	/** World state as of the last save. */
	UPROPERTY(SaveGame)
	TMap<FGameplayTag, int32> SavedValues;
};
