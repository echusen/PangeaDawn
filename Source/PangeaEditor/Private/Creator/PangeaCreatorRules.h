#pragma once

#include "CoreMinimal.h"

#include "Creator/PangeaCreatorRequests.h"

struct FAssetData;

/** A gameplay tag that names one asset. A copy that kept the tag of its template would answer to events of the template. */
struct FPangeaTagRule
{
	/** Property that holds the tag. */
	const TCHAR* Property = nullptr;

	/** The new tag, with %s for the name. */
	const TCHAR* Format = nullptr;
};

/** Which assets a template or placement kind accepts. */
struct FPangeaAssetRule
{
	/** Native class of the asset, or of what the Blueprint makes. Null: this kind needs no asset. */
	const TCHAR* Class = nullptr;

	/** Start of the asset name, for kinds that a class alone does not tell apart. */
	const TCHAR* Prefix = TEXT("");

	/** Also accepts assets of the plugins. Copying those is allowed; changing them is not. */
	bool bAnyFolder = false;

	bool Accepts(const FAssetData& Asset) const;

	/** The asset, when exactly one fits. Null otherwise. */
	UObject* FindOnlyAsset() const;
};

/** Everything that differs between the kinds of New From Template. */
struct FPangeaTemplateRule
{
	EPangeaTemplateKind Kind;
	FPangeaAssetRule Asset;

	/** Start of the name of the copy. */
	const TCHAR* NewPrefix = nullptr;

	/** What the finished asset is placed as. Unset: it is not placed. */
	TOptional<EPangeaPlaceKind> Placement;

	/** What is left to do by hand. */
	const TCHAR* NextStep = nullptr;

	TArray<FPangeaTagRule> Tags;

	/** Data asset that belongs to one Blueprint only and is copied with it, and the start of the name of that copy. */
	const TCHAR* DataProperty = nullptr;
	const TCHAR* DataPrefix = nullptr;
};

/** Everything that differs between the kinds of Place In Level, apart from the set-up in UPangeaCreatorLibrary::Place. */
struct FPangeaPlaceRule
{
	EPangeaPlaceKind Kind;
	FPangeaAssetRule Asset;

	/** World Outliner folder. */
	const TCHAR* Folder = nullptr;

	/** Actor to place when the asset is not an actor itself. */
	const TCHAR* ActorClass = nullptr;

	/** What to set on the placed actor. */
	const TCHAR* NextStep = TEXT("");
};

namespace PangeaCreatorRules
{
const FPangeaTemplateRule& Get(EPangeaTemplateKind Kind);
const FPangeaPlaceRule& Get(EPangeaPlaceKind Kind);
} // namespace PangeaCreatorRules
