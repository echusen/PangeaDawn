#include "DataAssets/PangeaCreatureLogData.h"

#include "Actors/ACFCharacter.h"

const FPangeaCreatureLogEntry* UPangeaCreatureLogData::FindEntry(const AActor& Creature) const
{
	// Creatures can share a class and differ only in their ACF character data, as Doros and Korros do. Their name decides.
	const AACFCharacter* const Character = Cast<AACFCharacter>(&Creature);
	const FPangeaCreatureLogEntry* FirstMatch = nullptr;

	for (const FPangeaCreatureLogEntry& Entry : Entries)
	{
		for (const TSoftClassPtr<AACFCharacter>& CreatureClass : Entry.CreatureClasses)
		{
			// A class that is not loaded has no creatures in the world, so there is no need to load it.
			const UClass* const LoadedClass = CreatureClass.Get();
			if (LoadedClass != nullptr && Creature.IsA(LoadedClass))
			{
				if (Character == nullptr || Entry.Name.EqualTo(Character->GetCharacterName()))
				{
					return &Entry;
				}

				FirstMatch = FirstMatch != nullptr ? FirstMatch : &Entry;
			}
		}
	}

	return FirstMatch;
}
