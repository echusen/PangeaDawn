#include "Creator/PangeaCreatorHelpers.h"

#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "GameplayTagsEditorModule.h"
#include "HAL/FileManager.h"
#include "IAssetTools.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

#include "Actors/ACFCharacter.h"
#include "Data/ACFCharacterFragment.h"
#include "Definitions/PangeaCreatureDefinition.h"

namespace PangeaCreatorHelpers
{
AACFCharacter* GetCreatureDefaults(const UPangeaCreatureDefinition* const Definition)
{
	const UClass* const Class = Definition != nullptr ? Definition->CreatureClass.LoadSynchronous() : nullptr;
	return Class != nullptr ? Cast<AACFCharacter>(Class->GetDefaultObject()) : nullptr;
}

UACFCharacterFragment* FindFragment(const UPangeaCreatureDefinition* const Definition, const TCHAR* const ClassPath)
{
	const UClass* const Class = FindObject<UClass>(nullptr, ClassPath);
	if (Definition == nullptr || Class == nullptr)
	{
		return nullptr;
	}

	UACFCharacterFragment* const* const Fragment =
		Definition->Fragments.FindByPredicate([Class](const UACFCharacterFragment* const Entry) { return Entry != nullptr && Entry->GetClass() == Class; });
	return Fragment != nullptr ? *Fragment : nullptr;
}

USkeletalMesh* GetMesh(const UPangeaCreatureDefinition* const Definition)
{
	return Definition != nullptr && !Definition->MeshComponents.IsEmpty() ? Definition->MeshComponents[0].SkeletalMesh : nullptr;
}

void AddText(TArray<FText>& Texts, const FString& Text)
{
	Texts.Add(FText::FromString(Text));
}

void ReviewNaming(const FString& Name, const FString& Folder, const bool bAllowUnderscore, TArray<FText>& OutProblems)
{
	bool bGoodName = !Name.IsEmpty() && FChar::IsAlpha(Name[0]);
	for (const TCHAR Letter : Name)
	{
		// Not IsAlnum alone: asset names and gameplay tags must stay plain ASCII.
		bGoodName &= (FChar::IsAlnum(Letter) && Letter < 128) || (bAllowUnderscore && Letter == TEXT('_'));
	}

	if (!bGoodName)
	{
		AddText(OutProblems, TEXT("Give it a name of letters and digits that starts with a letter."));
	}

	const bool bOwnFolder = Folder.StartsWith(TEXT("/Game/_Game")) || Folder.StartsWith(TEXT("/Game/Yarin"));
	if (!bOwnFolder || !FPackageName::IsValidLongPackageName(Folder))
	{
		AddText(OutProblems, TEXT("Pick a folder in /Game/Yarin or /Game/_Game. The other folders belong to plugins and models."));
	}

	if (GEditor == nullptr || GEditor->PlayWorld != nullptr)
	{
		AddText(OutProblems, TEXT("Stop the running game first."));
	}
}

bool AssetNameExists(const FString& AssetName)
{
	FARFilter Filter;
	Filter.PackagePaths.Add(TEXT("/Game"));
	Filter.bRecursivePaths = true;
	bool bExists = false;
	IAssetRegistry::GetChecked().EnumerateAssets(Filter,
		[&AssetName, &bExists](const FAssetData& Asset)
	{
		bExists = Asset.AssetName.ToString().Equals(AssetName, ESearchCase::IgnoreCase);
		return !bExists;
	});
	return bExists;
}

bool IsLocked(const FString& PackageName)
{
	FString File;
	return FPackageName::DoesPackageExist(PackageName, &File) && IFileManager::Get().IsReadOnly(*File);
}

bool AreTagsLocked()
{
	return IFileManager::Get().IsReadOnly(*(FPaths::ProjectConfigDir() / TEXT("DefaultGameplayTags.ini")));
}

FGameplayTag AddTag(const FString& Tag, const FString& Comment)
{
	const FGameplayTag Existing = FGameplayTag::RequestGameplayTag(*Tag, false);
	if (Existing.IsValid())
	{
		return Existing;
	}

	IGameplayTagsEditorModule::Get().AddNewGameplayTagToINI(Tag, Comment, TEXT("DefaultGameplayTags.ini"));
	return FGameplayTag::RequestGameplayTag(*Tag, false);
}

UObject* CopyAsset(UObject& Original, const FString& AssetName, const FString& Folder, TArray<UObject*>& Created, TArray<FText>& OutMessages)
{
	UObject* const Asset = IAssetTools::Get().DuplicateAsset(AssetName, Folder, &Original);
	if (Asset == nullptr)
	{
		AddText(OutMessages, FString::Printf(TEXT("%s could not be created."), *AssetName));
		return nullptr;
	}

	Created.Add(Asset);
	return Asset;
}

bool Compile(UBlueprint& Blueprint)
{
	FBlueprintEditorUtils::MarkBlueprintAsModified(&Blueprint);
	FKismetEditorUtilities::CompileBlueprint(&Blueprint, EBlueprintCompileOptions::SkipGarbageCollection);
	return Blueprint.Status != BS_Error && Blueprint.GeneratedClass != nullptr;
}
} // namespace PangeaCreatorHelpers
