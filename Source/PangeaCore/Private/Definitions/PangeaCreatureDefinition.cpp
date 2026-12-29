#include "Definitions/PangeaCreatureDefinition.h"

#if WITH_EDITOR
#include "Data/ACFCharacterFragment.h"
#include "Engine/DataTable.h"
#include "GameFramework/Actor.h"
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "PangeaDefinition"

EDataValidationResult UPangeaCreatureDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Result != EDataValidationResult::Invalid)
	{
		Result = EDataValidationResult::Valid;
	}

	const auto AddError = [&Context, &Result](const FText& Message)
	{
		Context.AddError(Message);
		Result = EDataValidationResult::Invalid;
	};

	if (SpeciesId.IsNone())
	{
		AddError(LOCTEXT("MissingSpecies", "A creature definition requires a Species Id."));
	}

	const UClass* const SpawnClass = CreatureClass.IsNull() ? nullptr : CreatureClass.LoadSynchronous();
	if (!SpawnClass || !SpawnClass->IsChildOf(AActor::StaticClass()) || SpawnClass->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
	{
		AddError(LOCTEXT("InvalidClass", "Creature Class must resolve to a concrete, non-deprecated actor class."));
	}

	TSet<const UClass*> FragmentClasses;
	for (const UACFCharacterFragment* const Fragment : Fragments)
	{
		if (!Fragment)
		{
			AddError(LOCTEXT("NullFragment", "Remove empty entries from the creature definition's Fragments array."));
			continue;
		}

		if (FragmentClasses.Contains(Fragment->GetClass()))
		{
			AddError(FText::Format(LOCTEXT("DuplicateFragment", "Only one fragment of class {0} is supported."), FText::FromString(Fragment->GetClass()->GetName())));
		}

		FragmentClasses.Add(Fragment->GetClass());
		if (Fragment->IsDataValid(Context) == EDataValidationResult::Invalid)
		{
			Result = EDataValidationResult::Invalid;
		}
	}

	if (!HasCharacterProfile())
	{
		Context.AddWarning(LOCTEXT("MissingTeam", "No Team is set, so ACF does not apply the attributes, abilities, mesh and capsule of this definition."));
		return Result;
	}

	if (!FMath::IsFinite(CapsuleRadius) || !FMath::IsFinite(CapsuleHalfHeight) || CapsuleRadius <= 0.f || CapsuleHalfHeight < CapsuleRadius)
	{
		AddError(LOCTEXT("InvalidCapsule", "The capsule needs a positive radius and a finite half-height at least as large as its radius."));
	}

	if (LevelingType == ELevelingType::EGenerateNewStatsFromCurves)
	{
		if (!AttributesByLevelCurve)
		{
			AddError(LOCTEXT("MissingCurve", "Curve-based leveling requires Attributes By Level Curve."));
		}
	}
	else if (CharacterRow.DataTable || !CharacterRow.RowName.IsNone())
	{
		const UScriptStruct* const RowStruct = CharacterRow.DataTable ? CharacterRow.DataTable->GetRowStruct() : nullptr;
		if (!RowStruct || !RowStruct->IsChildOf(FACFAttributeInits::StaticStruct()) || !CharacterRow.DataTable->FindRowUnchecked(CharacterRow.RowName))
		{
			AddError(LOCTEXT("InvalidStatRow", "Character Row must resolve to an existing ACFAttributeInits row; a row name without a table is not valid."));
		}
	}
	else
	{
		// Empty is supported by ACF when the Blueprint initializes attributes through StartingEffects.
		Context.AddWarning(LOCTEXT("EffectBasedStats", "No attribute row is assigned. Verify that the Blueprint's Starting Effects initialize all required attributes."));
	}

	return Result;
}

#undef LOCTEXT_NAMESPACE
#endif
