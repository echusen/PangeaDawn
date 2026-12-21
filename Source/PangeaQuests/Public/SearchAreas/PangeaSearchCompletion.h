#pragma once

#include "CoreMinimal.h"
#include "PangeaSearchCompletion.generated.h"

/** Which searched area completes a search objective. */
UENUM(BlueprintType)
enum class EPangeaSearchCompletion : uint8
{
	/** The first area of the group the player searches completes the objective. */
	FirstArea,

	/** Only the last unsearched area of the group completes it; every earlier area comes up empty. */
	LastArea
};
