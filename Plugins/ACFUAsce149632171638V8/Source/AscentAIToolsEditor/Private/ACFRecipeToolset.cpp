// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ACFRecipeToolset.h"

#include "ACFAIToolsUtils.h"
#include "ACFBuildRecipe.h"
#include "ACFBuildableInterface.h"
#include "ACFCraftRecipeDataAsset.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/BlueprintSupport.h"
#include "Engine/Blueprint.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "Items/ACFItem.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/PackageName.h"
#include "UObject/UObjectIterator.h"

namespace ACFRecipeToolsetImpl
{
	/** Resolves one spec entry into a runtime item, keeping the GUID of the entry it replaces. */
	static bool BuildItem(const FACFRecipeItemSpec& Spec, const FString& Label, const FBaseItem* Previous,
		FBaseItem& OutItem, TArray<FString>& OutErrors)
	{
		if (Spec.ItemClass.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("%s: ItemClass is empty"), *Label));
			return false;
		}
		FString Error;
		UClass* Class = ACFAIToolsUtils::ResolveClass(UACFItem::StaticClass(), Spec.ItemClass, Error);
		if (!Class)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: %s"), *Label, *Error));
			return false;
		}
		if (Spec.Count <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("%s: Count must be at least 1"), *Label));
			return false;
		}

		OutItem.ItemClass = Class;
		OutItem.Count = Spec.Count;
		// Re-saving a recipe must not change the identity of an entry a save game may already carry.
		if (Previous && Previous->ItemClass == Class)
		{
			OutItem.ForceGuid(Previous->GetItemGuid());
		}
		return true;
	}

	/** Builds a whole item list and reports the duplicates that would make the cost ambiguous. */
	static bool BuildItemList(const TArray<FACFRecipeItemSpec>& Specs, const TArray<FBaseItem>& Previous, const FString& Label,
		TArray<FBaseItem>& OutItems, FACFToolReport& Report)
	{
		bool bOk = true;
		TSet<UClass*> Seen;
		for (int32 Index = 0; Index < Specs.Num(); ++Index)
		{
			FBaseItem Item;
			const FBaseItem* PreviousItem = Previous.IsValidIndex(Index) ? &Previous[Index] : nullptr;
			if (!BuildItem(Specs[Index], FString::Printf(TEXT("%s[%d]"), *Label, Index), PreviousItem, Item, Report.Errors))
			{
				bOk = false;
				continue;
			}
			if (Seen.Contains(Item.ItemClass.Get()))
			{
				Report.Warnings.Add(FString::Printf(TEXT("%s[%d]: '%s' is listed twice; the two entries are counted separately"),
					*Label, Index, *Specs[Index].ItemClass));
			}
			Seen.Add(Item.ItemClass.Get());
			OutItems.Add(Item);
		}
		return bOk;
	}

	static UTexture2D* ResolveTexture(const FString& Path)
	{
		const FString Trimmed = Path.TrimStartAndEnd();
		if (Trimmed.IsEmpty())
		{
			return nullptr;
		}
		if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Trimmed, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return Texture;
		}
		if (Trimmed.Contains(TEXT(".")))
		{
			return nullptr;
		}
		const FString ObjectPath = FString::Printf(TEXT("%s.%s"), *Trimmed, *FPackageName::GetShortName(Trimmed));
		return LoadObject<UTexture2D>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** Warns when no asset references the recipe, which means no component offers it in game. */
	static void ReportReferencers(const FString& ObjectPath, const TCHAR* Component, FACFToolReport& Report)
	{
		FString PackageName = ObjectPath;
		int32 Dot = INDEX_NONE;
		if (PackageName.FindChar(TEXT('.'), Dot))
		{
			PackageName = PackageName.Left(Dot);
		}
		const FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
		TArray<FName> Referencers;
		Registry.Get().GetReferencers(FName(*PackageName), Referencers);
		if (Referencers.IsEmpty())
		{
			Report.Warnings.Add(FString::Printf(TEXT("no asset references this recipe; add it to a %s for it to be offered in game"), Component));
		}
	}

	// ------------------------------------------------------------------
	// Crafting
	// ------------------------------------------------------------------

	static FACFToolReport RunCraft(const FACFCraftRecipeSpec& Spec, bool bSave)
	{
		UClass* Class = UACFCraftRecipeDataAsset::StaticClass();
		if (!Spec.DataAssetClass.IsEmpty())
		{
			FString Error;
			Class = ACFAIToolsUtils::ResolveClass(UACFCraftRecipeDataAsset::StaticClass(), Spec.DataAssetClass, Error);
			if (!Class)
			{
				FACFToolReport Report;
				Report.Errors.Add(Error);
				return Report;
			}
		}

		return ACFAIToolsUtils::RunDataAssetRequest(Spec.AssetPath, Class, Spec.bOverwriteExisting, bSave, [&Spec](UObject* Target, FACFToolReport& Report)
		{
			UACFCraftRecipeDataAsset* Asset = CastChecked<UACFCraftRecipeDataAsset>(Target);
			const FACFCraftingRecipe Previous = Asset->GetCraftingRecipe();

			FACFCraftingRecipe Recipe;
			if (!BuildItem(Spec.OutputItem, TEXT("OutputItem"), &Previous.OutputItem, Recipe.OutputItem, Report.Errors))
			{
				return;
			}
			if (!BuildItemList(Spec.RequiredItems, Previous.RequiredItems, TEXT("RequiredItems"), Recipe.RequiredItems, Report))
			{
				return;
			}
			if (Spec.CraftingCost < 0.f)
			{
				Report.Errors.Add(TEXT("CraftingCost cannot be negative"));
				return;
			}
			Recipe.CraftingCost = Spec.CraftingCost;

			if (Recipe.RequiredItems.IsEmpty() && Recipe.CraftingCost <= 0.f)
			{
				Report.Warnings.Add(TEXT("the recipe has no required item and no cost, so the item is crafted for free"));
			}
			for (const FBaseItem& Required : Recipe.RequiredItems)
			{
				if (Required.ItemClass == Recipe.OutputItem.ItemClass)
				{
					Report.Warnings.Add(TEXT("the output item is also a required item; crafting consumes it and gives it back"));
				}
			}

			Asset->SetCraftingRecipe(Recipe);
			Report.AppliedProperties.Add(TEXT("RecipeConfig"));
			if (!Report.bCreatesAsset)
			{
				ReportReferencers(Report.AssetPath, TEXT("crafting component (ItemsRecipes)"), Report);
			}
		});
	}

	// ------------------------------------------------------------------
	// Building
	// ------------------------------------------------------------------

	/**
	 * Resolves against the buildable set only: every actor class in the project would be a huge list to
	 * search, and a class that is not buildable has to be refused anyway.
	 */
	static UClass* ResolveBuildableClass(const FString& NameOrPath, FString& OutError)
	{
		const FString Wanted = NameOrPath.TrimStartAndEnd();
		for (const FACFToolClassInfo& Info : UACFRecipeToolset::ListBuildableClasses())
		{
			const bool bHit = Info.Name.Equals(Wanted, ESearchCase::IgnoreCase)
				|| (Info.Name + TEXT("_C")).Equals(Wanted, ESearchCase::IgnoreCase)
				|| Info.ClassPath.Equals(Wanted, ESearchCase::IgnoreCase)
				|| Info.ClassPath.StartsWith(Wanted + TEXT("."), ESearchCase::IgnoreCase);
			if (!bHit)
			{
				continue;
			}
			UClass* Loaded = LoadClass<AActor>(nullptr, *Info.ClassPath);
			if (Loaded && Loaded->ImplementsInterface(UACFBuildableInterface::StaticClass()))
			{
				return Loaded;
			}
			OutError = FString::Printf(TEXT("'%s' resolved to '%s', which does not implement ACFBuildableInterface, so the building system cannot place it"),
				*Wanted, *Info.ClassPath);
			return nullptr;
		}
		OutError = FString::Printf(TEXT("'%s' is not an actor class implementing ACFBuildableInterface (see ListBuildableClasses)"), *Wanted);
		return nullptr;
	}

	static FACFToolReport RunBuild(const FACFBuildRecipeSpec& Spec, bool bSave)
	{
		UClass* Class = UACFBuildRecipe::StaticClass();
		if (!Spec.DataAssetClass.IsEmpty())
		{
			FString Error;
			Class = ACFAIToolsUtils::ResolveClass(UACFBuildRecipe::StaticClass(), Spec.DataAssetClass, Error);
			if (!Class)
			{
				FACFToolReport Report;
				Report.Errors.Add(Error);
				return Report;
			}
		}

		return ACFAIToolsUtils::RunDataAssetRequest(Spec.AssetPath, Class, Spec.bOverwriteExisting, bSave, [&Spec](UObject* Target, FACFToolReport& Report)
		{
			UACFBuildRecipe* Asset = CastChecked<UACFBuildRecipe>(Target);

			FString Error;
			if (Spec.ItemType.IsEmpty())
			{
				Report.Errors.Add(TEXT("ItemType is empty; the recipe places nothing"));
				return;
			}
			UClass* Buildable = ResolveBuildableClass(Spec.ItemType, Error);
			if (!Buildable)
			{
				Report.Errors.Add(Error);
				return;
			}

			TArray<FBaseItem> Required;
			TArray<FBaseItem> Returned;
			const bool bRequiredOk = BuildItemList(Spec.RequiredItems, Asset->RequiredItems, TEXT("RequiredItems"), Required, Report);
			const bool bReturnedOk = BuildItemList(Spec.ReturnedItems, Asset->ReturnedItems, TEXT("ReturnedItems"), Returned, Report);
			if (!bRequiredOk || !bReturnedOk)
			{
				return;
			}

			UTexture2D* Icon = nullptr;
			if (!Spec.BuildingIcon.IsEmpty())
			{
				Icon = ResolveTexture(Spec.BuildingIcon);
				if (!Icon)
				{
					Report.Errors.Add(FString::Printf(TEXT("no Texture2D at '%s'"), *Spec.BuildingIcon));
					return;
				}
			}

			Asset->ItemType = TSoftClassPtr<AActor>(Buildable);
			Asset->RequiredItems = Required;
			Asset->ReturnedItems = Returned;
			if (!Spec.BuildingName.IsEmpty())
			{
				Asset->BuildingName = FText::FromString(Spec.BuildingName);
			}
			if (!Spec.Description.IsEmpty())
			{
				Asset->Description = FText::FromString(Spec.Description);
			}
			if (Icon)
			{
				Asset->BuildingIcon = Icon;
			}
			Report.AppliedProperties.Append({ TEXT("ItemType"), TEXT("RequiredItems"), TEXT("ReturnedItems") });

			if (Asset->BuildingName.IsEmpty())
			{
				Report.Warnings.Add(TEXT("BuildingName is empty; the building menu shows no name"));
			}
			if (!Asset->BuildingIcon)
			{
				Report.Warnings.Add(TEXT("BuildingIcon is not set; the building menu shows no icon"));
			}
			if (Required.IsEmpty())
			{
				Report.Warnings.Add(TEXT("RequiredItems is empty, so the building costs nothing"));
			}
			if (!Report.bCreatesAsset)
			{
				ReportReferencers(Report.AssetPath, TEXT("building manager component (Recipes)"), Report);
			}
		});
	}

	static TArray<FACFRecipeItemSpec> ExportItems(const TArray<FBaseItem>& Items)
	{
		TArray<FACFRecipeItemSpec> Result;
		for (const FBaseItem& Item : Items)
		{
			FACFRecipeItemSpec Spec;
			Spec.ItemClass = Item.ItemClass ? Item.ItemClass->GetPathName() : FString();
			Spec.Count = Item.Count;
			Result.Add(Spec);
		}
		return Result;
	}
}

TArray<FACFToolClassInfo> UACFRecipeToolset::ListBuildableClasses()
{
	TMap<FString, FACFToolClassInfo> ByPath;

	for (TObjectIterator<UClass> It; It; ++It)
	{
		UClass* Class = *It;
		if (!Class->IsChildOf(AActor::StaticClass()) || !Class->ImplementsInterface(UACFBuildableInterface::StaticClass()))
		{
			continue;
		}
		if (Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
		{
			continue;
		}
		if (Class->GetName().StartsWith(TEXT("SKEL_")) || Class->GetName().StartsWith(TEXT("REINST_")))
		{
			continue;
		}

		FACFToolClassInfo Info;
		Info.Name = Class->GetName();
		Info.ClassPath = Class->GetPathName();
		Info.Description = Class->GetToolTipText(true).ToString();
		ByPath.Add(Info.ClassPath, Info);
	}

	// Blueprints are matched through the asset registry, so unloaded ones are listed too.
	const FAssetRegistryModule& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	TArray<FAssetData> Blueprints;
	Registry.Get().GetAssetsByClass(UBlueprint::StaticClass()->GetClassPathName(), Blueprints, true);
	for (const FAssetData& Asset : Blueprints)
	{
		const FString NativeParent = FPackageName::ExportTextPathToObjectPath(Asset.GetTagValueRef<FString>(FBlueprintTags::NativeParentClassPath));
		const UClass* NativeClass = NativeParent.IsEmpty() ? nullptr : FindObject<UClass>(nullptr, *NativeParent);
		const bool bNativeImplements = NativeClass && NativeClass->IsChildOf(AActor::StaticClass())
			&& NativeClass->ImplementsInterface(UACFBuildableInterface::StaticClass());
		const bool bBlueprintImplements = NativeClass && NativeClass->IsChildOf(AActor::StaticClass())
			&& Asset.GetTagValueRef<FString>(FBlueprintTags::ImplementedInterfaces).Contains(TEXT("ACFBuildableInterface"));
		if (!bNativeImplements && !bBlueprintImplements)
		{
			continue;
		}

		FACFToolClassInfo Info;
		Info.Name = Asset.AssetName.ToString();
		Info.ClassPath = FString::Printf(TEXT("%s.%s_C"), *Asset.PackageName.ToString(), *Info.Name);
		Info.Description = Asset.GetTagValueRef<FString>(FBlueprintTags::BlueprintDescription);
		ByPath.Add(Info.ClassPath, Info);
	}

	TArray<FACFToolClassInfo> Result;
	ByPath.GenerateValueArray(Result);
	Result.Sort([](const FACFToolClassInfo& A, const FACFToolClassInfo& B) { return A.Name < B.Name; });
	return Result;
}

FACFCraftRecipeSpec UACFRecipeToolset::ExportCraftRecipe(const FString& RecipePath)
{
	FACFCraftRecipeSpec Spec;
	FString Package, Error;
	if (!ACFAIToolsUtils::SplitAssetPath(RecipePath, Package, Spec.AssetPath, Error))
	{
		UKismetSystemLibrary::RaiseScriptError(Error);
		return Spec;
	}
	const UACFCraftRecipeDataAsset* Asset = Cast<UACFCraftRecipeDataAsset>(ACFAIToolsUtils::FindExistingAsset(Package, Spec.AssetPath));
	if (!Asset)
	{
		UKismetSystemLibrary::RaiseScriptError(FString::Printf(TEXT("'%s' is not a crafting recipe Data Asset"), *RecipePath));
		return Spec;
	}

	if (Asset->GetClass() != UACFCraftRecipeDataAsset::StaticClass())
	{
		Spec.DataAssetClass = Asset->GetClass()->GetPathName();
	}
	Spec.bOverwriteExisting = true;
	const FACFCraftingRecipe Recipe = Asset->GetCraftingRecipe();
	Spec.OutputItem.ItemClass = Recipe.OutputItem.ItemClass ? Recipe.OutputItem.ItemClass->GetPathName() : FString();
	Spec.OutputItem.Count = Recipe.OutputItem.Count;
	Spec.RequiredItems = ACFRecipeToolsetImpl::ExportItems(Recipe.RequiredItems);
	Spec.CraftingCost = Recipe.CraftingCost;
	return Spec;
}

FACFToolReport UACFRecipeToolset::ValidateCraftRecipe(const FACFCraftRecipeSpec& Spec)
{
	return ACFAIToolsUtils::Finish(ACFRecipeToolsetImpl::RunCraft(Spec, false), false);
}

FACFToolReport UACFRecipeToolset::SaveCraftRecipe(const FACFCraftRecipeSpec& Spec)
{
	return ACFAIToolsUtils::SaveChecked([&Spec](bool bSave) { return ACFRecipeToolsetImpl::RunCraft(Spec, bSave); });
}

FACFBuildRecipeSpec UACFRecipeToolset::ExportBuildRecipe(const FString& RecipePath)
{
	FACFBuildRecipeSpec Spec;
	FString Package, Error;
	if (!ACFAIToolsUtils::SplitAssetPath(RecipePath, Package, Spec.AssetPath, Error))
	{
		UKismetSystemLibrary::RaiseScriptError(Error);
		return Spec;
	}
	const UACFBuildRecipe* Asset = Cast<UACFBuildRecipe>(ACFAIToolsUtils::FindExistingAsset(Package, Spec.AssetPath));
	if (!Asset)
	{
		UKismetSystemLibrary::RaiseScriptError(FString::Printf(TEXT("'%s' is not a building recipe Data Asset"), *RecipePath));
		return Spec;
	}

	if (Asset->GetClass() != UACFBuildRecipe::StaticClass())
	{
		Spec.DataAssetClass = Asset->GetClass()->GetPathName();
	}
	Spec.bOverwriteExisting = true;
	Spec.BuildingName = Asset->BuildingName.ToString();
	Spec.Description = Asset->Description.ToString();
	Spec.BuildingIcon = Asset->BuildingIcon ? Asset->BuildingIcon->GetPathName() : FString();
	Spec.ItemType = Asset->ItemType.ToString();
	Spec.RequiredItems = ACFRecipeToolsetImpl::ExportItems(Asset->RequiredItems);
	Spec.ReturnedItems = ACFRecipeToolsetImpl::ExportItems(Asset->ReturnedItems);
	return Spec;
}

FACFToolReport UACFRecipeToolset::ValidateBuildRecipe(const FACFBuildRecipeSpec& Spec)
{
	return ACFAIToolsUtils::Finish(ACFRecipeToolsetImpl::RunBuild(Spec, false), false);
}

FACFToolReport UACFRecipeToolset::SaveBuildRecipe(const FACFBuildRecipeSpec& Spec)
{
	return ACFAIToolsUtils::SaveChecked([&Spec](bool bSave) { return ACFRecipeToolsetImpl::RunBuild(Spec, bSave); });
}
