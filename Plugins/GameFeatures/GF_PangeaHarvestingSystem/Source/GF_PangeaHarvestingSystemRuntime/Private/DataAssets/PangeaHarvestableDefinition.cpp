#include "DataAssets/PangeaHarvestableDefinition.h"

int32 UPangeaHarvestableDefinition::RollYieldCount() const
{
	return FMath::RandRange(YieldMin, FMath::Max(YieldMin, YieldMax));
}
