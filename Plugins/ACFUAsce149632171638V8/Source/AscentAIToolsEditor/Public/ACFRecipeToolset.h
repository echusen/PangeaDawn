// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "ACFAIToolsTypes.h"
#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"

#include "ACFRecipeToolset.generated.h"

/** An item and how many of it: one ingredient, one product, or one refund. */
USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFRecipeItemSpec
{
	GENERATED_BODY()

	/** Item class name or path, as listed by UACFItemToolset.ListItemClasses. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ItemClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 Count = 1;
};

/** A crafting recipe Data Asset: what it consumes, what it produces and what it costs. */
USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFCraftRecipeSpec
{
	GENERATED_BODY()

	/** DataAsset path, e.g. "/Game/MyProject/Crafting/DA_Recipe_IronSword". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString AssetPath;

	/** Optional UACFCraftRecipeDataAsset subclass for new assets; empty uses the base class. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString DataAssetClass;

	/** Must be true to update a Data Asset that already exists. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bOverwriteExisting = false;

	/** The item the recipe produces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FACFRecipeItemSpec OutputItem;

	/** The items the recipe consumes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FACFRecipeItemSpec> RequiredItems;

	/** Currency taken from the crafter on top of the items. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float CraftingCost = 0.f;
};

/** A building recipe Data Asset: the actor it places, its cost and what dismantling gives back. */
USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFBuildRecipeSpec
{
	GENERATED_BODY()

	/** DataAsset path, e.g. "/Game/MyProject/Building/DA_Build_WoodenWall". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString AssetPath;

	/** Optional UACFBuildRecipe subclass for new assets; empty uses the base class. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString DataAssetClass;

	/** Must be true to update a Data Asset that already exists. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bOverwriteExisting = false;

	/** Name shown in the building menu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString BuildingName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Description;

	/** Icon shown in the building menu, e.g. "/Game/UI/Icons/T_Wall.T_Wall". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString BuildingIcon;

	/** The actor that gets placed. It must implement ACFBuildableInterface (see ListBuildableClasses). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ItemType;

	/** The items the build consumes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FACFRecipeItemSpec> RequiredItems;

	/** The items dismantling the building gives back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FACFRecipeItemSpec> ReturnedItems;
};

/**
 * Create and edit the recipe Data Assets of ACF: crafting recipes, read by a crafting component on a vendor
 * or a crafting station, and building recipes, read by the building manager component of the player.
 * A recipe only reaches the game through a component that lists it, so saving one reports when nothing
 * references it yet.
 * Items come from UACFItemToolset: pass item class names or paths, never item Blueprint asset paths.
 */
UCLASS(BlueprintType, Hidden)
class ASCENTAITOOLSEDITOR_API UACFRecipeToolset : public UToolsetDefinition
{
	GENERATED_BODY()

public:
	/** Actor classes that implement ACFBuildableInterface and can be used as FACFBuildRecipeSpec.ItemType. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static TArray<FACFToolClassInfo> ListBuildableClasses();

	/**
	 * Reads a crafting recipe back as a spec that SaveCraftRecipe accepts.
	 * @param RecipePath DataAsset path.
	 */
	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static FACFCraftRecipeSpec ExportCraftRecipe(const FString& RecipePath);

	/** Checks a crafting recipe without writing anything and reports every error at once. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFToolReport ValidateCraftRecipe(const FACFCraftRecipeSpec& Spec);

	/** Creates or updates the crafting recipe and saves it. Fails without changes if the spec is invalid. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFToolReport SaveCraftRecipe(const FACFCraftRecipeSpec& Spec);

	/**
	 * Reads a building recipe back as a spec that SaveBuildRecipe accepts.
	 * @param RecipePath DataAsset path.
	 */
	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static FACFBuildRecipeSpec ExportBuildRecipe(const FString& RecipePath);

	/**
	 * Checks a building recipe without writing anything and reports every error at once, including whether
	 * ItemType really implements ACFBuildableInterface: without it the building system cannot place it.
	 */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFToolReport ValidateBuildRecipe(const FACFBuildRecipeSpec& Spec);

	/** Creates or updates the building recipe and saves it. Fails without changes if the spec is invalid. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFToolReport SaveBuildRecipe(const FACFBuildRecipeSpec& Spec);
};
