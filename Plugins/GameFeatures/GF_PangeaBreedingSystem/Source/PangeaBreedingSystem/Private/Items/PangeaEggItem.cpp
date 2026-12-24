// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#include "Items/PangeaEggItem.h"

#include "Definitions/PangeaCreatureDefinition.h"

UPangeaEggItem::UPangeaEggItem()
{
	ItemInfo.ItemType = EItemType::Material;
	ItemInfo.MaxInventoryStack = 5;
}

FParentSnapshot UPangeaEggItem::BuildWildParentSnapshot() const
{
	FParentSnapshot Snapshot;
	Snapshot.SpeciesID = CreatureDefinition != nullptr ? CreatureDefinition->SpeciesId : NAME_None;
	Snapshot.CreatureId = FGuid::NewGuid();

	for (const FPangeaInheritedStatValue& Stat : WildParentStats)
	{
		const float Value = Stat.Value * FMath::FRandRange(1.0f - StatVariation, 1.0f + StatVariation);

		switch (Stat.StatType)
		{
			case EPangeaInheritedStatType::Statistic:
				Snapshot.InheritedStatistics.Add(Stat.StatTag, Value);
				break;
			case EPangeaInheritedStatType::PrimaryAttribute:
				Snapshot.InheritedPrimaryAttributes.Add(Stat.StatTag, Value);
				break;
			case EPangeaInheritedStatType::Attribute:
				Snapshot.InheritedAttributes.Add(Stat.StatTag, Value);
				break;
		}
	}

	return Snapshot;
}
