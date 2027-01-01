#pragma once

#include "CoreMinimal.h"

class UPackage;
class UPangeaCreatureDefinition;

/** Where a column of the balance table keeps its value. */
enum class EPangeaBalanceSource : uint8
{
	/** Attribute in the row of the creature. */
	Attribute,
	/** Result of an attribute. Cannot be changed itself. */
	Health,
	/** Damage of all traces of the creature Blueprint. */
	Damage,
	/** Number in a fragment of the creature definition. */
	Fragment
};

/** One number that is compared between creatures. */
struct FPangeaBalanceColumn
{
	const TCHAR* Name = nullptr;
	const TCHAR* ToolTip = nullptr;
	EPangeaBalanceSource Source = EPangeaBalanceSource::Fragment;

	/** Attribute, or property of the fragment. */
	const TCHAR* Property = nullptr;
	const TCHAR* Fragment = nullptr;
};

/** Reads and writes the numbers that decide how strong, fast and alert a creature is. They live in three kinds of assets. */
namespace PangeaBalanceSheet
{
const TArray<FPangeaBalanceColumn>& GetColumns();
const FPangeaBalanceColumn* FindColumn(FName Name);

/** Unset when the creature has no such value, for example a growth time of an adult. */
TOptional<float> Get(const UPangeaCreatureDefinition& Creature, const FPangeaBalanceColumn& Column);

/** Changes the value and returns the package to save, or null with the reason. The value is kept inside the limits of its property. */
UPackage* Set(UPangeaCreatureDefinition& Creature, const FPangeaBalanceColumn& Column, float Value, FText& OutProblem);

/** Other creatures that use the same value, so they change too. */
TArray<FString> GetSharers(const UPangeaCreatureDefinition& Creature, const FPangeaBalanceColumn& Column);
} // namespace PangeaBalanceSheet
