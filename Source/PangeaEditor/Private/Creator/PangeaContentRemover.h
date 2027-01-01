#pragma once

#include "CoreMinimal.h"

class UDataTable;
class UPackage;
class UPangeaCreatureDefinition;
struct FAssetData;
struct FAssetIdentifier;

/**
 * Takes back what the Pangea menu made: the asset, what belongs to it alone, its rows in shared tables and its gameplay tags.
 * Refuses when anything else still uses it, and never breaks such a link by force.
 *
 * Hold no reference to the asset while this runs. The Editor does not delete what is in use.
 */
class FPangeaContentRemover
{
public:
	explicit FPangeaContentRemover(UObject* InAsset);

	/** Assets the menu can make, in the folders of this project. */
	static bool Accepts(const FAssetData& Candidate);

	/** What goes, one line each. */
	TArray<FText> Describe() const;

	/** What stops the removal. */
	const TArray<FText>& GetProblems() const
	{
		return Problems;
	}

	/** All or nothing for the assets; they are copied to Saved/Yarin/Backup/removed first. */
	bool Remove(TArray<FText>& OutMessages);

private:
	struct FRow
	{
		UDataTable* Table;
		FName Name;
	};

	void Collect();

	/** Young, egg and nest of a species. Without them the adult stays, but it cannot breed any more. */
	void AddBreedingSet(const UPangeaCreatureDefinition& Adult);

	/** Assets in the folder of the creature that name it, or that only it uses, for example its montages. */
	void AddOwnParts(const UPangeaCreatureDefinition& Creature);
	void AddRows(UObject& Member);
	void AddTags(UObject& Member);
	void AddTag(const FString& Tag);

	void Review();

	/** One problem for everything outside that uses this asset or gameplay tag. */
	void ReviewUsers(const FAssetIdentifier& Used, const FString& Name);
	void ReviewTags();
	void ReviewLevel();

	bool IsRemoved(FName Package) const;
	bool IsOnlyUsedHere(FName Package) const;
	bool BackUp(const TArray<UPackage*>& Shared, FString& OutFolder) const;

	/** Takes the assets out of the shared ones. Undo puts them back. */
	TArray<UPackage*> Unlink(TArray<TFunction<void()>>& OutUndo);

	/** Menu pages keep the last picked asset, which would count as a use. */
	void ClearPages() const;
	void ClearPreviews() const;

	UObject* Asset = nullptr;
	TArray<UObject*> Assets;
	TArray<FRow> Rows;
	TArray<FString> Tags;

	/** Stays, but loses its breeding fragment. */
	UPangeaCreatureDefinition* Parent = nullptr;

	/** Shared packages that name the assets and are changed by the removal itself. */
	TSet<FName> Holders;
	TArray<FText> Problems;
};
