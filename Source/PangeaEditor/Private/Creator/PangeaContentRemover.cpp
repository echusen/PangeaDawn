#include "Creator/PangeaContentRemover.h"

#include "Animation/AnimMontage.h"
#include "Animation/BlendSpace.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "GameFramework/Actor.h"
#include "GameplayTagsEditorModule.h"
#include "GameplayTagsManager.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "ObjectTools.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/ReferencerFinder.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"

#include "ACFGASTypes.h"
#include "AQSTypes.h"
#include "Creator/PangeaContentCheck.h"
#include "Creator/PangeaCreatorHelpers.h"
#include "Creator/PangeaCreatorRequests.h"
#include "Creator/PangeaCreatorRules.h"
#include "Creator/PangeaCreatureBuilder.h"
#include "Data/ACFCharacterFragment.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Graph/AQSQuest.h"

using namespace PangeaCreatorHelpers;

namespace PangeaContentRemoverHelpers
{
static const TCHAR* const EggClass = TEXT("/Script/PangeaBreedingSystem.PangeaEggItem");
static const TCHAR* const NestClass = TEXT("/Script/PangeaBreedingSystem.PangeaWildNest");

/** Rule of the kind this asset is, or null. */
static const FPangeaTemplateRule* FindRule(const FAssetData& Asset)
{
	const UEnum* const Kinds = StaticEnum<EPangeaTemplateKind>();
	for (int32 Index = 0; Index < Kinds->NumEnums() - 1; ++Index)
	{
		const FPangeaTemplateRule& Rule = PangeaCreatorRules::Get(static_cast<EPangeaTemplateKind>(Kinds->GetValueByIndex(Index)));
		if (Rule.Asset.Accepts(Asset))
		{
			return &Rule;
		}
	}

	return nullptr;
}

/** Defaults of a Blueprint, or the asset itself. */
static UObject* GetData(UObject& Asset)
{
	const UBlueprint* const Blueprint = Cast<UBlueprint>(&Asset);
	return Blueprint != nullptr && Blueprint->GeneratedClass != nullptr ? Blueprint->GeneratedClass->GetDefaultObject() : &Asset;
}

/** Blueprints of this class that name the asset in this property. */
template <typename T>
static TArray<UObject*> FindUsers(const UObject& Used, const TCHAR* const ClassPath, const TCHAR* const PropertyName, const T& Value)
{
	TArray<UObject*> Users;
	TArray<FName> Referencers;
	IAssetRegistry::GetChecked().GetReferencers(Used.GetPackage()->GetFName(), Referencers);
	const UClass* const Class = LoadClass<UObject>(nullptr, ClassPath);
	for (const FName Referencer : Referencers)
	{
		UBlueprint* const Blueprint =
			IsOwnFolder(Referencer.ToString()) ? LoadObject<UBlueprint>(nullptr, *Referencer.ToString(), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		const T* const Current = Blueprint != nullptr && Class != nullptr && Blueprint->GeneratedClass != nullptr && Blueprint->GeneratedClass->IsChildOf(Class)
			? FindValue<T>(Blueprint->GeneratedClass->GetDefaultObject(), PropertyName)
			: nullptr;
		if (Current != nullptr && *Current == Value)
		{
			Users.Add(Blueprint);
		}
	}

	return Users;
}

/** Name of a package for people: an actor file by the label of its actor. */
static FString DescribePackage(const FName Package)
{
	const FString Path = Package.ToString();
	FString Level;
	if (Path.Split(TEXT("/__ExternalActors__/"), nullptr, &Level))
	{
		TArray<FAssetData> Actors;
		IAssetRegistry::GetChecked().GetAssetsByPackageName(Package, Actors);
		FString Label;
		if (!Actors.IsEmpty() && Actors[0].GetTagValue(TEXT("ActorLabel"), Label))
		{
			return FString::Printf(TEXT("%s in the level"), *Label);
		}
	}

	return FPackageName::GetShortName(Path);
}

/** Takes the row out. Undo puts it back with its data. */
template <typename T>
static void TakeRow(UDataTable& Table, const FName Name, TArray<TFunction<void()>>& OutUndo)
{
	const T* const Found = Table.FindRow<T>(Name, TEXT("Remove"), false);
	if (Found == nullptr)
	{
		return;
	}

	OutUndo.Add([&Table, Name, Row = *Found]() { Table.AddRow(Name, Row); });
	Table.Modify();
	Table.RemoveRow(Name);
}

/** Saves and tells the asset registry at once. It reads saved files only some time later by itself, and the delete asks it who uses what. */
static bool Save(const TArray<UPackage*>& Packages)
{
	TArray<FString> Files;
	for (UPackage* const Package : Packages)
	{
		Package->MarkPackageDirty();
		Files.Add(FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension()));
	}

	const bool bSaved = Packages.IsEmpty() || UEditorLoadingAndSavingUtils::SavePackages(Packages, false);
	IAssetRegistry::GetChecked().ScanModifiedAssetFiles(Files);
	return bSaved;
}
} // namespace PangeaContentRemoverHelpers

using namespace PangeaContentRemoverHelpers;

FPangeaContentRemover::FPangeaContentRemover(UObject* const InAsset)
	: Asset(InAsset)
{
	if (Asset == nullptr || !Accepts(FAssetData(Asset)))
	{
		AddText(Problems, TEXT("Pick something the Pangea menu can make."));
		return;
	}

	Collect();
	Review();
}

bool FPangeaContentRemover::Accepts(const FAssetData& Candidate)
{
	return IsOwnFolder(Candidate.PackageName.ToString()) && FindRule(Candidate) != nullptr;
}

// ------------------------------------------------------------
// ------------------------ WHAT BELONGS ----------------------
// ------------------------------------------------------------

void FPangeaContentRemover::Collect()
{
	Assets.Add(Asset);
	if (const UPangeaCreatureDefinition* const Creature = Cast<UPangeaCreatureDefinition>(Asset))
	{
		const TObjectPtr<UPangeaCreatureDefinition>* const Adult =
			FindValue<TObjectPtr<UPangeaCreatureDefinition>>(FindFragment(Creature, GrowthFragment), TEXT("AdultDefinition"));
		Parent = Adult != nullptr ? Adult->Get() : nullptr;
		AddBreedingSet(Parent != nullptr ? *Parent : *Creature);

		for (int32 Index = 0; Index < Assets.Num(); ++Index)
		{
			if (const UPangeaCreatureDefinition* const Member = Cast<UPangeaCreatureDefinition>(Assets[Index]))
			{
				AddOwnParts(*Member);
			}
		}
	}

	// A Blueprint with data of its own.
	const FPangeaTemplateRule* const Rule = FindRule(FAssetData(Asset));
	const TObjectPtr<UObject>* const Data = Rule->DataProperty != nullptr ? FindValue<TObjectPtr<UObject>>(GetData(*Asset), Rule->DataProperty) : nullptr;
	if (Data != nullptr && *Data != nullptr && IsOnlyUsedHere((*Data)->GetPackage()->GetFName()))
	{
		Assets.AddUnique(*Data);
	}

	for (UObject* const Member : Assets)
	{
		AddRows(*Member);
		AddTags(*Member);
	}
}

void FPangeaContentRemover::AddBreedingSet(const UPangeaCreatureDefinition& Adult)
{
	const TObjectPtr<UPangeaCreatureDefinition>* const Young =
		FindValue<TObjectPtr<UPangeaCreatureDefinition>>(FindFragment(&Adult, BreedingFragment), TEXT("OffspringCreatureDefinition"));
	if (Young == nullptr || *Young == nullptr || *Young == &Adult)
	{
		return;
	}

	Assets.AddUnique(*Young);
	const TObjectPtr<UPangeaCreatureDefinition> Species = const_cast<UPangeaCreatureDefinition*>(&Adult);
	for (UObject* const Egg : FindUsers<TObjectPtr<UPangeaCreatureDefinition>>(Adult, EggClass, TEXT("CreatureDefinition"), Species))
	{
		Assets.AddUnique(Egg);
		const TSubclassOf<UObject> EggItem = CastChecked<UBlueprint>(Egg)->GeneratedClass.Get();
		for (UObject* const Nest : FindUsers<TSubclassOf<UObject>>(*Egg, NestClass, TEXT("EggItem"), EggItem))
		{
			Assets.AddUnique(Nest);
		}
	}
}

void FPangeaContentRemover::AddOwnParts(const UPangeaCreatureDefinition& Creature)
{
	const FString Folder = FPackageName::GetLongPackagePath(Creature.GetPackage()->GetName()) + TEXT("/");
	const IAssetRegistry& Registry = IAssetRegistry::GetChecked();
	TArray<FName> Open = { Creature.GetPackage()->GetFName() };

	// What names the creature, like its Blueprint, belongs to it even when others use it. The review then tells who they are.
	TArray<FName> Namers;
	Registry.GetReferencers(Open[0], Namers);

	// A part can be used by another part that is found later, so this repeats until nothing is added.
	for (bool bAdded = true; bAdded;)
	{
		bAdded = false;
		for (int32 Index = 0; Index < Open.Num(); ++Index)
		{
			TArray<FName> Dependencies;
			Registry.GetDependencies(Open[Index], Dependencies);
			for (const FName Dependency : Dependencies)
			{
				if (IsRemoved(Dependency) || !Dependency.ToString().StartsWith(Folder) || (!Namers.Contains(Dependency) && !IsOnlyUsedHere(Dependency)))
				{
					continue;
				}

				// Models, textures and clips were imported by somebody, so they stay.
				UObject* const Part =
					LoadObject<UObject>(nullptr, *FString::Printf(TEXT("%s.%s"), *Dependency.ToString(), *FPackageName::GetShortName(Dependency)));
				const bool bMade =
					Part != nullptr && (Part->IsA<UBlueprint>() || Part->IsA<UDataAsset>() || Part->IsA<UAnimMontage>() || Part->IsA<UBlendSpace>());
				if (bMade && !Part->IsA<UPangeaCreatureDefinition>())
				{
					Assets.Add(Part);
					Open.Add(Dependency);
					bAdded = true;
				}
			}
		}
	}
}

void FPangeaContentRemover::AddRows(UObject& Member)
{
	if (UAQSQuest* const Quest = Cast<UAQSQuest>(&Member))
	{
		UDataTable* const Table = LoadObject<UDataTable>(nullptr, QuestTablePath);
		if (Table == nullptr || Table->GetRowStruct() != FAQSQuestData::StaticStruct())
		{
			return;
		}

		for (const TPair<FName, uint8*>& Row : Table->GetRowMap())
		{
			if (reinterpret_cast<const FAQSQuestData*>(Row.Value)->Quest == Quest)
			{
				Rows.Add({ Table, Row.Key });
				Holders.Add(Table->GetPackage()->GetFName());
			}
		}

		return;
	}

	const UPangeaCreatureDefinition* const Creature = Cast<UPangeaCreatureDefinition>(&Member);
	if (Creature == nullptr || FindAttributes(*Creature) == nullptr || !IsOwnFolder(Creature->CharacterRow.DataTable->GetPackage()->GetName()))
	{
		return;
	}

	// Two creatures can share a row, for example the calm and the hostile Doro.
	const bool bShared = GetCreatures().ContainsByPredicate([this, Creature](const UPangeaCreatureDefinition* const Other)
	{
		return !Assets.Contains(Other) && Other->CharacterRow.DataTable == Creature->CharacterRow.DataTable
			&& Other->CharacterRow.RowName == Creature->CharacterRow.RowName;
	});
	if (!bShared)
	{
		Rows.Add({ const_cast<UDataTable*>(Creature->CharacterRow.DataTable.Get()), Creature->CharacterRow.RowName });
	}
}

/** Only tags that carry the name of the asset. The menu made those; others may have a meaning elsewhere. */
void FPangeaContentRemover::AddTags(UObject& Member)
{
	if (const UPangeaCreatureDefinition* const Creature = Cast<UPangeaCreatureDefinition>(&Member))
	{
		// The young and the hostile variant of a species have no entry of their own.
		const FString LogTag = FPangeaCreatureBuilder::GetLogTag(Creature->SpeciesId.ToString());
		const FGameplayTag* const Identified = FindValue<FGameplayTag>(FindFragment(Creature, LogFragment), TEXT("IdentifiedFlag"));
		if (Identified != nullptr && Identified->ToString() == LogTag)
		{
			AddTag(LogTag);
		}

		return;
	}

	const FPangeaTemplateRule* const Rule = FindRule(FAssetData(&Member));
	FString Name = Member.GetName();
	if (Rule == nullptr || !Name.RemoveFromStart(Rule->NewPrefix))
	{
		return;
	}

	for (const FPangeaTagRule& Tag : Rule->Tags)
	{
		AddTag(FString(Tag.Format).Replace(TEXT("%s"), *Name));
	}

	if (Member.IsA<UAQSQuest>())
	{
		const FString QuestTag = TEXT("Quest.") + Name;
		const FGameplayTag Root = FGameplayTag::RequestGameplayTag(*QuestTag, false);
		for (const FGameplayTag& Step : UGameplayTagsManager::Get().RequestGameplayTagChildren(Root))
		{
			AddTag(Step.ToString());
		}

		AddTag(QuestTag);
	}
}

void FPangeaContentRemover::AddTag(const FString& Tag)
{
	if (FGameplayTag::RequestGameplayTag(*Tag, false).IsValid())
	{
		Tags.AddUnique(Tag);
	}
}

bool FPangeaContentRemover::IsRemoved(const FName Package) const
{
	return Assets.ContainsByPredicate([Package](const UObject* const Member) { return Member->GetPackage()->GetFName() == Package; });
}

bool FPangeaContentRemover::IsOnlyUsedHere(const FName Package) const
{
	TArray<FName> Referencers;
	IAssetRegistry::GetChecked().GetReferencers(Package, Referencers);
	return IsOwnFolder(Package.ToString())
		&& !Referencers.ContainsByPredicate([this, Package](const FName Referencer) { return Referencer != Package && !IsRemoved(Referencer); });
}

// ------------------------------------------------------------
// -------------------------- REVIEW --------------------------
// ------------------------------------------------------------

void FPangeaContentRemover::Review()
{
	if (GEditor == nullptr || GEditor->PlayWorld != nullptr)
	{
		AddText(Problems, TEXT("Stop the running game first."));
		return;
	}

	const TArray<TObjectPtr<UPangeaCreatureDefinition>>* const Species = FindLogSpecies();
	for (const UObject* const Member : Assets)
	{
		if (Species != nullptr && Species->ContainsByPredicate([Member](const UPangeaCreatureDefinition* const Entry) { return Entry == Member; }))
		{
			Holders.Add(*FPackageName::ObjectPathToPackageName(FString(LogBlueprintPath)));
		}
	}

	if (Parent != nullptr)
	{
		Holders.Add(Parent->GetPackage()->GetFName());
	}

	TSet<FName> Written = Holders;
	for (const FRow& Row : Rows)
	{
		Written.Add(Row.Table->GetPackage()->GetFName());
	}

	for (const UObject* const Member : Assets)
	{
		const FName Package = Member->GetPackage()->GetFName();
		Written.Add(Package);
		ReviewUsers(FAssetIdentifier(Package), Member->GetName());
	}

	ReviewTags();

	for (const FName Package : Written)
	{
		if (IsLocked(Package.ToString()))
		{
			AddText(Problems, FString::Printf(TEXT("%s is write-protected."), *FPackageName::GetShortName(Package)));
		}
	}

	if (!Tags.IsEmpty() && AreTagsLocked())
	{
		AddText(Problems, TEXT("DefaultGameplayTags.ini is write-protected."));
	}

	if (Problems.IsEmpty())
	{
		ReviewLevel();
	}
}

void FPangeaContentRemover::ReviewUsers(const FAssetIdentifier& Used, const FString& Name)
{
	using namespace UE::AssetRegistry;

	TArray<FAssetIdentifier> Referencers;
	IAssetRegistry::GetChecked().GetReferencers(Used, Referencers, Used.IsPackage() ? EDependencyCategory::Package : EDependencyCategory::SearchableName);
	for (const FAssetIdentifier& Referencer : Referencers)
	{
		if (!IsRemoved(Referencer.PackageName) && !Holders.Contains(Referencer.PackageName))
		{
			AddText(Problems, FString::Printf(TEXT("%s still uses %s. Take it out there first."), *DescribePackage(Referencer.PackageName), *Name));
		}
	}
}

/** Dialogues start a quest by its tag, so they do not name the asset. */
void FPangeaContentRemover::ReviewTags()
{
	const TMap<FString, FString> Sources = Tags.IsEmpty() ? TMap<FString, FString>() : FPangeaContentCheck::LoadSources();
	for (const FString& Tag : Tags)
	{
		ReviewUsers(FAssetIdentifier(FGameplayTag::StaticStruct(), FName(*Tag)), FString::Printf(TEXT("the gameplay tag %s"), *Tag));
		const FString Quoted = TEXT("\"") + Tag + TEXT("\"");
		for (const TPair<FString, FString>& Source : Sources)
		{
			if (Source.Value.Contains(Quoted, ESearchCase::CaseSensitive))
			{
				AddText(Problems, FString::Printf(TEXT("%s uses the gameplay tag %s. Ask a programmer."), *FPaths::GetCleanFilename(Source.Key), *Tag));
			}
		}
	}
}

/** The asset registry only knows saved actors. One that was placed a moment ago is found in memory. */
void FPangeaContentRemover::ReviewLevel()
{
	TArray<UObject*> Used = Assets;
	for (UObject* const Member : Assets)
	{
		const UBlueprint* const Blueprint = Cast<UBlueprint>(Member);
		if (Blueprint != nullptr && Blueprint->GeneratedClass != nullptr)
		{
			Used.Add(Blueprint->GeneratedClass);
		}
	}

	TSet<const AActor*> Actors;
	const UWorld* const World = GEditor->GetEditorWorldContext().World();
	for (const UObject* const User : FReferencerFinder::GetAllReferencers(Used, nullptr))
	{
		const AActor* const Actor = User->IsA<AActor>() ? CastChecked<AActor>(User) : User->GetTypedOuter<AActor>();
		if (Actor != nullptr && IsValid(Actor) && Actor->GetWorld() == World)
		{
			Actors.Add(Actor);
		}
	}

	for (const AActor* const Actor : Actors)
	{
		AddText(Problems, FString::Printf(TEXT("%s in the level still uses it. Delete it there and save the level first."), *Actor->GetActorLabel()));
	}
}

TArray<FText> FPangeaContentRemover::Describe() const
{
	TArray<FText> Lines;
	for (const UObject* const Member : Assets)
	{
		AddText(Lines, FString::Printf(TEXT("The asset %s"), *Member->GetPackage()->GetName()));
	}

	for (const FRow& Row : Rows)
	{
		AddText(Lines, FString::Printf(TEXT("The row %s in %s"), *Row.Name.ToString(), *Row.Table->GetName()));
	}

	if (Holders.Contains(*FPackageName::ObjectPathToPackageName(FString(LogBlueprintPath))))
	{
		AddText(Lines, TEXT("Its entry in the creature log"));
	}

	if (Parent != nullptr)
	{
		AddText(Lines, FString::Printf(TEXT("The breeding of %s. The creature itself stays"), *Parent->GetName()));
	}

	for (const FString& Tag : Tags)
	{
		AddText(Lines, FString::Printf(TEXT("The gameplay tag %s"), *Tag));
	}

	return Lines;
}

// ------------------------------------------------------------
// -------------------------- REMOVAL -------------------------
// ------------------------------------------------------------

bool FPangeaContentRemover::Remove(TArray<FText>& OutMessages)
{
	OutMessages = Problems;
	if (!Problems.IsEmpty())
	{
		return false;
	}

	TArray<UPackage*> Backups;
	for (const FName Holder : Holders)
	{
		Backups.AddUnique(LoadPackage(nullptr, *Holder.ToString(), LOAD_None));
	}

	for (const FRow& Row : Rows)
	{
		Backups.AddUnique(Row.Table->GetPackage());
	}

	FString Folder;
	if (!BackUp(Backups, Folder))
	{
		AddText(OutMessages, FString::Printf(TEXT("Nothing was removed: the backup in %s could not be written."), *Folder));
		return false;
	}

	ClearPages();
	UAssetEditorSubsystem* const Editors = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
	for (UObject* const Member : Assets)
	{
		Editors->CloseAllEditorsForAsset(Member);
	}

	TArray<TFunction<void()>> Undo;
	const TArray<UPackage*> Shared = Unlink(Undo);
	const int32 Expected = Assets.Num();
	const bool bUnlinked = Save(Shared);

	ClearPreviews();

	// The old version of a compiled Blueprint still names the assets until it is collected.
	CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
	const int32 Deleted = bUnlinked ? ObjectTools::DeleteObjects(Assets, false, ObjectTools::EAllowCancelDuringDelete::CancelNotAllowed) : 0;
	Asset = nullptr;
	if (Deleted == 0)
	{
		for (const TFunction<void()>& Step : Undo)
		{
			Step();
		}

		Save(Shared);
		AddText(OutMessages, TEXT("Nothing was removed: the Editor still uses it. Close its windows, or restart the Editor, and try again."));
		return false;
	}

	Assets.Reset();
	if (Deleted < Expected)
	{
		AddText(OutMessages, FString::Printf(TEXT("Only %d of %d assets could be deleted. Delete the others in the Content Browser."), Deleted, Expected));
	}

	// Steps of a quest before the quest.
	Tags.Sort([](const FString& Left, const FString& Right) { return Left.Len() > Right.Len(); });
	for (const FString& Tag : Tags)
	{
		TArray<FText> Errors;
		if (!IGameplayTagsEditorModule::Get().DeleteTagFromINI(UGameplayTagsManager::Get().FindTagNode(FName(*Tag)), &Errors))
		{
			AddText(OutMessages, FString::Printf(TEXT("The gameplay tag %s could not be deleted. Delete it in the gameplay tag manager."), *Tag));
		}
	}

	AddText(OutMessages, FString::Printf(TEXT("Removed. A copy of the files is in %s."), *Folder));
	return true;
}

bool FPangeaContentRemover::BackUp(const TArray<UPackage*>& Shared, FString& OutFolder) const
{
	OutFolder = FPaths::ConvertRelativePathToFull(
		FPaths::ProjectSavedDir() / TEXT("Yarin/Backup/removed") / FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S-")) + Asset->GetName());
	TArray<FString> Packages;
	for (const UObject* const Member : Assets)
	{
		Packages.AddUnique(Member->GetPackage()->GetName());
	}

	for (const UPackage* const Package : Shared)
	{
		Packages.AddUnique(Package->GetName());
	}

	const FString TagFile = TEXT("DefaultGameplayTags.ini");
	bool bCopied = IFileManager::Get().Copy(*(OutFolder / TEXT("Config") / TagFile), *(FPaths::ProjectConfigDir() / TagFile)) == COPY_OK;
	for (const FString& Package : Packages)
	{
		FString File;
		FString Path = Package;
		Path.RemoveFromStart(TEXT("/Game/"));
		const FString Copy = OutFolder / TEXT("Content") / Path + FPackageName::GetAssetPackageExtension();

		// An asset that was never saved has no file to keep.
		bCopied &= !FPackageName::DoesPackageExist(Package, &File) || IFileManager::Get().Copy(*Copy, *File) == COPY_OK;
	}

	return bCopied;
}

TArray<UPackage*> FPangeaContentRemover::Unlink(TArray<TFunction<void()>>& OutUndo)
{
	TArray<UPackage*> Shared;
	for (const FRow& Row : Rows)
	{
		if (Row.Table->GetRowStruct() == FAQSQuestData::StaticStruct())
		{
			TakeRow<FAQSQuestData>(*Row.Table, Row.Name, OutUndo);
		}
		else
		{
			TakeRow<FACFAttributeInits>(*Row.Table, Row.Name, OutUndo);
		}

		Shared.AddUnique(Row.Table->GetPackage());
	}

	for (UObject* const Member : Assets)
	{
		UPangeaCreatureDefinition* const Creature = Cast<UPangeaCreatureDefinition>(Member);
		UPackage* const Log = Creature != nullptr ? SetInLog(*Creature, false) : nullptr;
		if (Log != nullptr)
		{
			Shared.AddUnique(Log);
			OutUndo.Add([Creature]() { SetInLog(*Creature, true); });
		}
	}

	UACFCharacterFragment* const Breeding = FindFragment(Parent, BreedingFragment);
	if (Breeding != nullptr)
	{
		// The fragment stays in memory as a part of the creature, so it must not name the young any more.
		TObjectPtr<UPangeaCreatureDefinition>* const Young = FindValue<TObjectPtr<UPangeaCreatureDefinition>>(Breeding, TEXT("OffspringCreatureDefinition"));
		OutUndo.Add([Adult = Parent, Kept = TStrongObjectPtr<UACFCharacterFragment>(Breeding), Young, Old = *Young]()
		{
			*Young = Old;
			Adult->Fragments.Add(Kept.Get());
		});
		Parent->Modify();
		Parent->Fragments.Remove(Breeding);
		*Young = nullptr;
		Shared.AddUnique(Parent->GetPackage());
	}

	return Shared;
}

/** The Editor keeps the actor of the last Blueprint thumbnail it drew, and that actor keeps its Blueprint. It draws a new one when needed. */
void FPangeaContentRemover::ClearPreviews() const
{
	for (AActor* const Actor : TObjectRange<AActor>())
	{
		const UWorld* const World = Actor->GetWorld();
		if (World != nullptr && World->WorldType == EWorldType::EditorPreview && Assets.Contains(Actor->GetClass()->ClassGeneratedBy))
		{
			Actor->Destroy();
		}
	}
}

void FPangeaContentRemover::ClearPages() const
{
	for (UObject* const Page : TObjectRange<UObject>())
	{
		if (!Page->IsA<UPangeaPlacement>() && !Page->IsA<UPangeaNewFromTemplate>() && !Page->IsA<UPangeaNewCreature>() && !Page->IsA<UPangeaRemoval>())
		{
			continue;
		}

		for (const FObjectProperty* const Property : TFieldRange<FObjectProperty>(Page->GetClass()))
		{
			if (Assets.Contains(Property->GetObjectPropertyValue_InContainer(Page)))
			{
				Property->SetObjectPropertyValue_InContainer(Page, nullptr);
			}
		}
	}
}
