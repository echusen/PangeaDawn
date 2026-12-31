#pragma once

#include "CoreMinimal.h"
#include "Definitions/PangeaDefinitionFragment.h"

#include "PangeaMovementFragment.generated.h"

/**
 * How fast a species moves and turns. Replaces the values of the movement component in the creature Blueprint; without this
 * fragment those stay. The run animations are matched to the speeds, so large changes can make the feet slide.
 */
UCLASS(BlueprintType, EditInlineNew, meta = (DisplayName = "Movement"))
class PANGEADINOSAURAI_API UPangeaMovementFragment : public UPangeaDefinitionFragment
{
	GENERATED_BODY()

public:
	/** Speed when it roams, sneaks up on prey or follows a scent. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "1.0", Units = "cm/s"))
	float WalkSpeed = 180.0f;

	/** Speed when it investigates, searches or fights. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "1.0", Units = "cm/s"))
	float JogSpeed = 600.0f;

	/** Speed when it flees, or gallops with a rider. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "1.0", Units = "cm/s"))
	float SprintSpeed = 900.0f;

	/** Speed in the water at a jog. It swims slower at a walk and faster at a sprint. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "1.0", Units = "cm/s"))
	float SwimSpeed = 490.0f;

	/** Degrees per second while it moves. Standing, it turns half as fast, unless something alarms it. To flee it turns faster, see Creature Senses in the Project Settings. Low values look heavy. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "10.0", ClampMax = "720.0"))
	float TurnRate = 160.0f;

	/** How quickly it gets up to speed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "50.0", Units = "cm/s^2"))
	float Acceleration = 700.0f;

	/** How quickly it stops. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "50.0", Units = "cm/s^2"))
	float Braking = 700.0f;

	virtual void ApplyFragment_Implementation(APawn* Creature) override;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;

	/** Creatures in a running game take over the new values at once. */
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif
};
