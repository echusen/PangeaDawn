#pragma once

#include "CoreMinimal.h"

#include "PangeaCompanionOrder.generated.h"

/** What the player told a tamed creature to do. */
UENUM(BlueprintType)
enum class EPangeaCompanionOrder : uint8
{
	/** Walk with the player and join their fights. */
	Follow,
	/** Go to the place the player looks at and wait there. */
	GoThere,
	/** Wait on the spot. */
	Stay,
	/** Fight the creature the player looks at, then go back to the previous order. */
	Attack
};
