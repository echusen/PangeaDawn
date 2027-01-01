#include "Creator/PangeaBalanceSheet.h"

#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/CurveTable.h"
#include "Engine/DataTable.h"
#include "ScopedTransaction.h"

#include "ACFGASTypes.h"
#include "ACMCollisionManagerComponent.h"
#include "ACMTypes.h"
#include "Actors/ACFCharacter.h"
#include "Creator/PangeaCreatorHelpers.h"
#include "Data/ACFCharacterFragment.h"
#include "Definitions/PangeaCreatureDefinition.h"

using namespace PangeaCreatorHelpers;

namespace PangeaBalanceSheetHelpers
{
static const TCHAR* const Movement = TEXT("/Script/PangeaDinosaurAI.PangeaMovementFragment");
static const TCHAR* const Senses = TEXT("/Script/PangeaSensesSystem.PangeaSensesFragment");

static FAttributeInit* FindAttribute(const UPangeaCreatureDefinition& Creature, const TCHAR* const Name)
{
	// The table is const only because the definition does not own it.
	FACFAttributeInits* const Row = const_cast<FACFAttributeInits*>(FindAttributes(Creature));
	return Row != nullptr ? Row->PawnAttributesInit.FindByPredicate([Name](const FAttributeInit& Entry) { return Entry.Attribute.GetName() == Name; })
						  : nullptr;
}

static UActorComponent* FindCollisions(const UPangeaCreatureDefinition& Creature)
{
	const AACFCharacter* const Defaults = GetCreatureDefaults(&Creature);
	return Defaults != nullptr ? Defaults->FindComponentByClass<UACMCollisionManagerComponent>() : nullptr;
}

static TMap<FName, FTraceInfo>* FindTraces(UObject* const Collisions)
{
	return FindValue<TMap<FName, FTraceInfo>>(Collisions, TEXT("DamageTraces"));
}

static const FNumericProperty* FindNumber(const UObject* const Fragment, const FPangeaBalanceColumn& Column)
{
	return Fragment != nullptr ? CastField<FNumericProperty>(Fragment->GetClass()->FindPropertyByName(Column.Property)) : nullptr;
}

/** Limits from the property, which only the Details panel applies by itself. */
static float ClampToProperty(const FProperty& Property, const float Value)
{
	const FString Low = Property.GetMetaData(TEXT("ClampMin"));
	const FString High = Property.GetMetaData(TEXT("ClampMax"));
	const float AtLeast = Low.IsEmpty() ? Value : FMath::Max(Value, FCString::Atof(*Low));
	return High.IsEmpty() ? AtLeast : FMath::Min(AtLeast, FCString::Atof(*High));
}

static bool SetDamage(const UPangeaCreatureDefinition& Creature, const float Value)
{
	UBlueprint* const Blueprint = UBlueprint::GetBlueprintFromClass(Creature.CreatureClass.LoadSynchronous());
	UObject* const Collisions = FindCollisions(Creature);
	TMap<FName, FTraceInfo>* const Traces = FindTraces(Collisions);
	if (Blueprint == nullptr || Traces == nullptr)
	{
		return false;
	}

	// Placed creatures have a copy of the traces. One that still has the old damage must follow, or it counts as changed there.
	TArray<UObject*> Holders;
	Collisions->GetArchetypeInstances(Holders);
	for (UObject* const Holder : Holders)
	{
		if (TMap<FName, FTraceInfo>* const HeldTraces = FindTraces(Holder))
		{
			for (TPair<FName, FTraceInfo>& Held : *HeldTraces)
			{
				const FTraceInfo* const Old = Traces->Find(Held.Key);
				if (Old != nullptr && Held.Value.BaseDamage == Old->BaseDamage)
				{
					Held.Value.BaseDamage = Value;
				}
			}
		}
	}

	Collisions->Modify();
	for (TPair<FName, FTraceInfo>& Trace : *Traces)
	{
		Trace.Value.BaseDamage = Value;
	}

	return Compile(*Blueprint);
}
} // namespace PangeaBalanceSheetHelpers

using namespace PangeaBalanceSheetHelpers;

const TArray<FPangeaBalanceColumn>& PangeaBalanceSheet::GetColumns()
{
	using enum EPangeaBalanceSource;

	static const TArray<FPangeaBalanceColumn> Columns = {
		{ TEXT("Health"), TEXT("Comes from Constitution. At level 1; ACF gives the members of a group twice as much."), Health, TEXT("Constitution") },
		{ TEXT("Constitution"), TEXT("Decides the health."), Attribute, TEXT("Constitution") },
		{ TEXT("Strength"), TEXT("Adds to the damage of its attacks."), Attribute, TEXT("Strength") },
		{ TEXT("Endurance"), TEXT("Decides the stamina."), Attribute, TEXT("Endurance") },
		{ TEXT("Bite"), TEXT("Damage of an attack before strength and armour count. Sets all attacks of its Blueprint."), Damage },
		{ TEXT("Walk"), TEXT("Speed when it roams or sneaks, in cm/s."), Fragment, TEXT("WalkSpeed"), Movement },
		{ TEXT("Jog"), TEXT("Speed when it searches or fights, in cm/s."), Fragment, TEXT("JogSpeed"), Movement },
		{ TEXT("Sprint"), TEXT("Speed when it flees, or gallops with a rider, in cm/s."), Fragment, TEXT("SprintSpeed"), Movement },
		{ TEXT("Sight"), TEXT("How far it sees, in cm."), Fragment, TEXT("SightRange"), Senses },
		{ TEXT("Hearing"), TEXT("1 is normal. 2 hears twice as far."), Fragment, TEXT("Hearing"), Senses },
		{ TEXT("Nose"), TEXT("1 is normal. Higher smells further."), Fragment, TEXT("Nose"), Senses },
		{ TEXT("Feedings"),
			TEXT("How often the player feeds it before it is tame. 0: one round is enough."),
			Fragment,
			TEXT("FeedingsToTame"),
			TamingFragment },
		{ TEXT("Hits"), TEXT("Good presses that win one taming round."), Fragment, TEXT("HitsToCalm"), TamingFragment },
		{ TEXT("Mistakes"), TEXT("Bad presses it forgives in one taming round."), Fragment, TEXT("MistakesAllowed"), TamingFragment },
		{ TEXT("Calm zone"), TEXT("Width of the calm zone in the taming round. Smaller is harder."), Fragment, TEXT("CalmZoneSize"), TamingFragment },
		{ TEXT("Tame XP"), TEXT("Experience for taming it."), Fragment, TEXT("TameExperience"), TamingFragment },
		{ TEXT("Grow time"), TEXT("Seconds of play until a young one is grown."), Fragment, TEXT("SecondsToGrowUp"), GrowthFragment },
		{ TEXT("Grown size"),
			TEXT("Size of a young one just before it is grown, compared to a newborn. Too small, and it jumps to the size of the adult."),
			Fragment,
			TEXT("SizeWhenGrown"),
			GrowthFragment },
	};
	return Columns;
}

const FPangeaBalanceColumn* PangeaBalanceSheet::FindColumn(const FName Name)
{
	return GetColumns().FindByPredicate([Name](const FPangeaBalanceColumn& Column) { return Name == Column.Name; });
}

TOptional<float> PangeaBalanceSheet::Get(const UPangeaCreatureDefinition& Creature, const FPangeaBalanceColumn& Column)
{
	switch (Column.Source)
	{
		case EPangeaBalanceSource::Attribute:
		{
			const FAttributeInit* const Attribute = FindAttribute(Creature, Column.Property);
			return Attribute != nullptr ? Attribute->InitValue : TOptional<float>();
		}
		case EPangeaBalanceSource::Health:
		{
			const FAttributeInit* const Attribute = FindAttribute(Creature, Column.Property);
			const UCurveTable* const Scaling = LoadObject<UCurveTable>(nullptr, ScalingPath);
			const FRealCurve* const Curve = Scaling != nullptr ? Scaling->FindCurve(HealthCurve, TEXT("Balance"), false) : nullptr;
			return Attribute != nullptr && Curve != nullptr ? Curve->Eval(Attribute->InitValue) : TOptional<float>();
		}
		case EPangeaBalanceSource::Damage:
		{
			TOptional<float> Highest;
			if (const TMap<FName, FTraceInfo>* const Traces = FindTraces(FindCollisions(Creature)))
			{
				for (const TPair<FName, FTraceInfo>& Trace : *Traces)
				{
					Highest = FMath::Max(Highest.Get(0.0f), Trace.Value.BaseDamage);
				}
			}

			return Highest;
		}
		case EPangeaBalanceSource::Fragment:
		{
			const UObject* const Fragment = FindFragment(&Creature, Column.Fragment);
			const FNumericProperty* const Number = FindNumber(Fragment, Column);
			if (Number == nullptr)
			{
				return TOptional<float>();
			}

			const void* const Value = Number->ContainerPtrToValuePtr<void>(Fragment);
			return Number->IsInteger() ? static_cast<float>(Number->GetSignedIntPropertyValue(Value))
									   : static_cast<float>(Number->GetFloatingPointPropertyValue(Value));
		}
	}

	return TOptional<float>();
}

UPackage* PangeaBalanceSheet::Set(UPangeaCreatureDefinition& Creature, const FPangeaBalanceColumn& Column, const float Value, FText& OutProblem)
{
	const TOptional<float> Old = Get(Creature, Column);
	UDataTable* const Table = const_cast<UDataTable*>(Creature.CharacterRow.DataTable.Get());
	UPackage* Package = Creature.GetPackage();
	if (Column.Source == EPangeaBalanceSource::Attribute && Table != nullptr)
	{
		Package = Table->GetPackage();
	}
	else if (Column.Source == EPangeaBalanceSource::Damage && !Creature.CreatureClass.IsNull())
	{
		Package = Creature.CreatureClass.LoadSynchronous()->GetPackage();
	}

	OutProblem = FText::GetEmpty();
	if (GEditor == nullptr || GEditor->PlayWorld != nullptr)
	{
		OutProblem = NSLOCTEXT("PangeaBalance", "Playing", "Stop the running game first.");
	}
	else if (!Old.IsSet() || Column.Source == EPangeaBalanceSource::Health)
	{
		OutProblem = NSLOCTEXT("PangeaBalance", "NoValue", "This creature has no such value to change.");
	}
	else if (!FMath::IsFinite(Value) || Value < 0.0f)
	{
		OutProblem = NSLOCTEXT("PangeaBalance", "BadValue", "Use a number of 0 or more.");
	}
	else if (IsLocked(Package->GetName()))
	{
		OutProblem = FText::Format(NSLOCTEXT("PangeaBalance", "Locked", "{0} is write-protected."), FText::FromString(Package->GetName()));
	}

	if (!OutProblem.IsEmpty())
	{
		return nullptr;
	}

	FScopedTransaction Transaction(NSLOCTEXT("PangeaBalance", "Change", "Change creature balance"));
	if (Column.Source == EPangeaBalanceSource::Attribute)
	{
		Table->Modify();
		FindAttribute(Creature, Column.Property)->InitValue = Value;
		Table->HandleDataTableChanged(Creature.CharacterRow.RowName);
	}
	else if (Column.Source == EPangeaBalanceSource::Damage)
	{
		// A compiled Blueprint has new defaults, so undo could only restore half of it.
		Transaction.Cancel();
		if (!SetDamage(Creature, Value))
		{
			OutProblem = NSLOCTEXT("PangeaBalance", "NotCompiled", "The Blueprint of the creature has errors.");
			return nullptr;
		}
	}
	else
	{
		UObject* const Fragment = FindFragment(&Creature, Column.Fragment);
		const FNumericProperty* const Number = FindNumber(Fragment, Column);
		const float Allowed = ClampToProperty(*Number, Value);
		void* const Target = Number->ContainerPtrToValuePtr<void>(Fragment);
		Fragment->Modify();
		if (Number->IsInteger())
		{
			Number->SetIntPropertyValue(Target, static_cast<int64>(FMath::RoundToInt(Allowed)));
		}
		else
		{
			Number->SetFloatingPointPropertyValue(Target, Allowed);
		}

		Creature.PostEditChange();
	}

	Package->MarkPackageDirty();
	return Package;
}

TArray<FString> PangeaBalanceSheet::GetSharers(const UPangeaCreatureDefinition& Creature, const FPangeaBalanceColumn& Column)
{
	TArray<FString> Sharers;
	if (Column.Source == EPangeaBalanceSource::Fragment)
	{
		return Sharers;
	}

	for (const UPangeaCreatureDefinition* const Other : GetCreatures())
	{
		const bool bSame = Column.Source == EPangeaBalanceSource::Damage
			? Other->CreatureClass == Creature.CreatureClass
			: Other->CharacterRow.DataTable == Creature.CharacterRow.DataTable && Other->CharacterRow.RowName == Creature.CharacterRow.RowName;
		if (Other != &Creature && bSame)
		{
			Sharers.Add(Other->GetName());
		}
	}

	return Sharers;
}
