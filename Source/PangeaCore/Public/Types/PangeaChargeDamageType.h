#pragma once

#include "CoreMinimal.h"
#include "GameFramework/DamageType.h"

#include "PangeaChargeDamageType.generated.h"

/** Marks the impact of a charging creature, so that only a charge can smash things that ignore every other hit. */
UCLASS()
class PANGEACORE_API UPangeaChargeDamageType : public UDamageType
{
	GENERATED_BODY()
};
