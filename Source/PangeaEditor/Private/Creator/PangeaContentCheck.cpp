#include "Creator/PangeaContentCheck.h"

#include "Algo/AnyOf.h"
#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "HAL/FileManager.h"
#include "Internationalization/Regex.h"
#include "Logging/MessageLog.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"
#include "Misc/UObjectToken.h"

#include "AGSGraphNode.h"
#include "AQSQuestObjective.h"
#include "AQSTypes.h"
#include "Creator/PangeaCreatorHelpers.h"
#include "Creator/PangeaCreatorLibrary.h"
#include "Creator/PangeaCreatorRules.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Graph/AQSObjectiveNode.h"
#include "Graph/AQSQuest.h"

#define LOCTEXT_NAMESPACE "PangeaContentCheck"

using namespace PangeaCreatorHelpers;

namespace PangeaContentCheckHelpers
{
static const TCHAR* const DialogueClass = TEXT("/Script/AscentDialogueSystem.ADSDialogue");
static const TCHAR* const AnswerClass = TEXT("/Script/AscentDialogueSystem.ADSDialogueResponseNode");
static const TCHAR* const PickupClass = TEXT("/Script/InventorySystem.ACFWorldItem");

/** Things this far above the ground were placed by mistake. Creatures stand up to 1.5 m above it and drop down when the game starts. */
static constexpr double HangingHeight = 300.0;

/** The ground is searched from a little above an actor, because most actors stand slightly in it. */
static constexpr double TraceRise = 150.0;
static constexpr double TraceDepth = 20000.0;

static TArray<FAssetData> FindOwnAssets(const TCHAR* const ClassPath)
{
	FARFilter Filter;
	Filter.PackagePaths = { TEXT("/Game/_Game"), TEXT("/Game/Yarin") };
	Filter.bRecursivePaths = true;
	if (ClassPath != nullptr)
	{
		Filter.ClassPaths = { FTopLevelAssetPath(ClassPath) };
		Filter.bRecursiveClasses = true;
	}

	TArray<FAssetData> Assets;
	IAssetRegistry::GetChecked().GetAssets(Filter, Assets);
	return Assets;
}

/** True when something else than the asset itself names it. A creature and its Blueprint name each other; that does not count. */
static bool IsUsed(const FName Package)
{
	const IAssetRegistry& Registry = IAssetRegistry::GetChecked();
	TArray<FName> Dependencies;
	TArray<FName> Referencers;
	Registry.GetDependencies(Package, Dependencies);
	Registry.GetReferencers(Package, Referencers);

	TArray<FName> Group = { Package };
	for (const FName Referencer : Referencers)
	{
		if (Dependencies.Contains(Referencer))
		{
			Group.AddUnique(Referencer);
		}
	}

	const FName Log(FPackageName::ObjectPathToPackageName(FString(LogBlueprintPath)));
	for (const FName Member : Group)
	{
		Referencers.Reset();
		Registry.GetReferencers(Member, Referencers);
		if (Referencers.ContainsByPredicate([&Group, Log](const FName Referencer) { return Referencer != Log && !Group.Contains(Referencer); }))
		{
			return true;
		}
	}

	return false;
}

static bool IsPickup(const AActor& Actor)
{
	const UClass* const Pickup = LoadClass<AActor>(nullptr, PickupClass);
	return Pickup != nullptr && Actor.IsA(Pickup);
}

/** True for actors made for this game. Landscape, foliage and lights follow other rules. Pickups are of an ACF class. */
static bool IsOwnActor(const AActor& Actor)
{
	const FString Package = Actor.GetClass()->GetPackage()->GetName();
	return IsPickup(Actor) || IsOwnFolder(Package) || Package.StartsWith(TEXT("/Script/Pangea")) || Package.StartsWith(TEXT("/Script/GF_Pangea"));
}

/** True for actors with a visible body. Spawners and zones may hang above the ground. */
static bool HasBody(const AActor& Actor)
{
	TInlineComponentArray<UMeshComponent*> Meshes(&Actor);
	return Meshes.ContainsByPredicate([](const UMeshComponent* const Mesh)
	{
		const UStaticMeshComponent* const Static = Cast<UStaticMeshComponent>(Mesh);
		const USkeletalMeshComponent* const Skeletal = Cast<USkeletalMeshComponent>(Mesh);
		const bool bHasMesh = (Static != nullptr && Static->GetStaticMesh() != nullptr) || (Skeletal != nullptr && Skeletal->GetSkeletalMeshAsset() != nullptr);
		return bHasMesh && Mesh->GetVisibleFlag() && !Mesh->bHiddenInGame && !Mesh->IsEditorOnly();
	});
}
} // namespace PangeaContentCheckHelpers

const TArray<FPangeaFinding>& FPangeaContentCheck::Run()
{
	Findings.Reset();
	Sources = LoadSources();

	FScopedSlowTask Task(6.0f, LOCTEXT("Checking", "Checking all content..."));
	Task.MakeDialog();
	Task.EnterProgressFrame();
	CheckCreatures();
	Task.EnterProgressFrame();
	CheckQuests();
	Task.EnterProgressFrame();
	CheckDialogues();
	Task.EnterProgressFrame();
	CheckUse();
	Task.EnterProgressFrame();
	CheckLevel();
	Task.EnterProgressFrame();
	CheckPaths();

	Findings.StableSort([](const FPangeaFinding& Left, const FPangeaFinding& Right) { return Left.Severity < Right.Severity; });
	return Findings;
}

void FPangeaContentCheck::Show()
{
	FPangeaContentCheck Check;
	FMessageLog Log(TEXT("AssetCheck"));
	Log.NewPage(LOCTEXT("Page", "Pangea content"));

	int32 Errors = 0;
	for (const FPangeaFinding& Finding : Check.Run())
	{
		Errors += Finding.Severity == EMessageSeverity::Error ? 1 : 0;
		const TSharedRef<FTokenizedMessage> Line = Log.Message(Finding.Severity);
		if (Finding.Subject.IsValid())
		{
			const AActor* const Actor = Cast<AActor>(Finding.Subject.Get());
			Line->AddToken(FUObjectToken::Create(Finding.Subject.Get(), Actor != nullptr ? FText::FromString(Actor->GetActorLabel()) : FText::GetEmpty()));
		}

		Line->AddToken(FTextToken::Create(FText::FromString(Finding.Text)));
	}

	Log.Info(FText::Format(
		LOCTEXT(
			"Result", "Checked: creatures, quests, dialogues, unused assets, paths in code, and the loaded part of the open level. {0} errors, {1} warnings."),
		Errors,
		Check.Findings.Num() - Errors));
	Log.Open(EMessageSeverity::Info, true);
}

TMap<FString, FString> FPangeaContentCheck::LoadSources()
{
	TArray<FString> Files;
	for (const FString& Root : { FPaths::GameSourceDir(), FPaths::ProjectPluginsDir() / TEXT("GameFeatures"), FPaths::ProjectConfigDir() })
	{
		for (const TCHAR* const Type : { TEXT("*.h"), TEXT("*.cpp"), TEXT("*.ini") })
		{
			IFileManager::Get().FindFilesRecursive(Files, *Root, Type, true, false, false);
		}
	}

	TMap<FString, FString> Result;
	for (const FString& File : Files)
	{
		FString Text;
		if (!File.Contains(TEXT("/Intermediate/")) && !File.EndsWith(TEXT("DefaultGameplayTags.ini")) && FFileHelper::LoadFileToString(Text, *File))
		{
			Result.Add(File, MoveTemp(Text));
		}
	}

	return Result;
}

void FPangeaContentCheck::Add(const EMessageSeverity::Type Severity, const UObject* const Subject, const FString& Text)
{
	Findings.Add({ Severity, Subject, Text });
}

// ------------------------------------------------------------
// -------------------------- ASSETS --------------------------
// ------------------------------------------------------------

void FPangeaContentCheck::CheckCreatures()
{
	for (const UPangeaCreatureDefinition* const Creature : GetCreatures())
	{
		TArray<FText> Errors;
		TArray<FText> Warnings;
		UPangeaCreatorLibrary::CheckCreature(Creature, Errors, Warnings);
		for (const FText& Error : Errors)
		{
			Add(EMessageSeverity::Error, Creature, Error.ToString());
		}

		for (const FText& Warning : Warnings)
		{
			Add(EMessageSeverity::Warning, Creature, Warning.ToString());
		}
	}
}

/** Quests find their steps by tag and node id among all running quests, so two that share one finish each other's steps. */
void FPangeaContentCheck::CheckQuests()
{
	TMap<FGameplayTag, const UAQSQuest*> Tags;
	TMap<FGuid, const UAQSQuest*> NodeIds;
	TSet<const UAQSQuest*> Listed;

	const UDataTable* const Table = LoadObject<UDataTable>(nullptr, QuestTablePath);
	if (Table != nullptr && Table->GetRowStruct() == FAQSQuestData::StaticStruct())
	{
		for (const TPair<FName, uint8*>& Row : Table->GetRowMap())
		{
			const UAQSQuest* const Quest = reinterpret_cast<const FAQSQuestData*>(Row.Value)->Quest;
			Listed.Add(Quest);
			if (Quest == nullptr)
			{
				Add(EMessageSeverity::Error, Table, FString::Printf(TEXT("The row %s has no quest."), *Row.Key.ToString()));
			}
		}
	}

	const auto CheckTag = [this, &Tags](const UAQSQuest& Quest, const FGameplayTag* const Tag, const FString& Owner)
	{
		if (Tag == nullptr || !Tag->IsValid())
		{
			Add(EMessageSeverity::Error, &Quest, FString::Printf(TEXT("%s has no tag, so nothing can start or finish it by name."), *Owner));
			return;
		}

		const UAQSQuest* const Other = Tags.FindRef(*Tag);
		if (Other != nullptr)
		{
			Add(EMessageSeverity::Error, &Quest, FString::Printf(TEXT("%s has the tag %s, which %s uses too."), *Owner, *Tag->ToString(), *Other->GetName()));
		}

		Tags.Add(*Tag, &Quest);
	};

	for (const FAssetData& Asset : PangeaContentCheckHelpers::FindOwnAssets(TEXT("/Script/AscentQuestSystem.AQSQuest")))
	{
		UAQSQuest* const Quest = Cast<UAQSQuest>(Asset.GetAsset());
		if (Quest == nullptr)
		{
			continue;
		}

		CheckTag(*Quest, FindValue<FGameplayTag>(Quest, TEXT("QuestTag")), TEXT("The quest"));
		if (!Listed.Contains(Quest))
		{
			Add(EMessageSeverity::Warning, Quest, TEXT("It has no row in DT_Pangea_Quests, so it cannot be started."));
		}

		for (UAGSGraphNode* const Node : Quest->GetAllNodes())
		{
			if (Node == nullptr)
			{
				continue;
			}

			if (const UAQSQuest* const Other = NodeIds.FindRef(Node->GetNodeId()))
			{
				Add(EMessageSeverity::Error,
					Quest,
					FString::Printf(TEXT("The step %s has the same id as a step of %s."), *Node->GetNodeTitle().ToString(), *Other->GetName()));
			}

			NodeIds.Add(Node->GetNodeId(), Quest);
			const UAQSObjectiveNode* const Step = Cast<UAQSObjectiveNode>(Node);
			if (UAQSQuestObjective* const Objective = Step != nullptr ? Step->GetQuestObjective() : nullptr)
			{
				CheckTag(
					*Quest, FindValue<FGameplayTag>(Objective, TEXT("ObjectiveTag")), FString::Printf(TEXT("The step %s"), *Node->GetNodeTitle().ToString()));
			}
		}
	}
}

void FPangeaContentCheck::CheckDialogues()
{
	const UClass* const AnswerClass = LoadClass<UAGSGraphNode>(nullptr, PangeaContentCheckHelpers::AnswerClass);
	for (const FAssetData& Asset : PangeaContentCheckHelpers::FindOwnAssets(PangeaContentCheckHelpers::DialogueClass))
	{
		const UAGSGraph* const Dialogue = Cast<UAGSGraph>(Asset.GetAsset());
		if (Dialogue == nullptr || AnswerClass == nullptr)
		{
			continue;
		}

		for (UAGSGraphNode* const Node : Dialogue->GetAllNodes())
		{
			const TArray<UObject*>* const Conditions =
				Node != nullptr && Node->IsA(AnswerClass) ? FindValue<TArray<UObject*>>(Node, TEXT("ActivationConditions")) : nullptr;
			if (Conditions != nullptr && !Conditions->IsEmpty())
			{
				const FText* const Text = FindValue<FText>(Node, TEXT("Text"));
				Add(EMessageSeverity::Error,
					Dialogue,
					FString::Printf(TEXT("The answer \"%s\" has conditions, but ACF ignores them there. Put them on the arrow that leads to the answer."),
						Text != nullptr ? *Text->ToString() : *Node->GetNodeTitle().ToString()));
			}
		}
	}
}

void FPangeaContentCheck::CheckUse()
{
	const UEnum* const Kinds = StaticEnum<EPangeaTemplateKind>();
	for (const FAssetData& Asset : PangeaContentCheckHelpers::FindOwnAssets(nullptr))
	{
		bool bKnownKind = false;
		for (int32 Index = 0; !bKnownKind && Index < Kinds->NumEnums() - 1; ++Index)
		{
			bKnownKind = PangeaCreatorRules::Get(static_cast<EPangeaTemplateKind>(Kinds->GetValueByIndex(Index))).Asset.Accepts(Asset);
		}

		const FString Name = Asset.AssetName.ToString();
		const auto IsNamed = [&Name](const TPair<FString, FString>& Source) { return Source.Value.Contains(Name, ESearchCase::CaseSensitive); };
		if (bKnownKind && !PangeaContentCheckHelpers::IsUsed(Asset.PackageName) && !Algo::AnyOf(Sources, IsNamed))
		{
			Add(EMessageSeverity::Warning, Asset.GetAsset(), TEXT("Nothing uses it: no level, quest, recipe or other asset. The player never sees it."));
		}
	}
}

// ------------------------------------------------------------
// --------------------------- LEVEL --------------------------
// ------------------------------------------------------------

void FPangeaContentCheck::CheckLevel()
{
	const UWorld* const World = GEditor != nullptr ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (World == nullptr)
	{
		return;
	}

	for (const AActor* const Actor : TActorRange<AActor>(World))
	{
		// Attached actors follow another one, which is checked itself.
		if (Actor->IsListedInSceneOutliner() && !Actor->IsChildActor() && Actor->GetAttachParentActor() == nullptr && !Actor->HasAnyFlags(RF_Transient)
			&& PangeaContentCheckHelpers::IsOwnActor(*Actor))
		{
			CheckActor(*Actor);
		}
	}
}

void FPangeaContentCheck::CheckActor(const AActor& Actor)
{
	using namespace PangeaContentCheckHelpers;

	if (Actor.GetFolderPath().IsNone())
	{
		Add(EMessageSeverity::Warning, &Actor, TEXT("It is in no folder of the World Outliner."));
	}

	if (IsPickup(Actor))
	{
		const TObjectPtr<UStaticMeshComponent>* const Body = FindValue<TObjectPtr<UStaticMeshComponent>>(const_cast<AActor*>(&Actor), TEXT("ObjectMesh"));
		if (Body != nullptr && *Body != nullptr && (*Body)->GetStaticMesh() == nullptr)
		{
			Add(EMessageSeverity::Error, &Actor, TEXT("The pickup has no mesh, so nobody sees it. Set the mesh of its ObjectMesh."));
		}
	}

	if (!HasBody(Actor))
	{
		return;
	}

	FVector Foot = Actor.GetActorLocation();
	Foot.Z -= Actor.IsA<ACharacter>() ? Actor.GetSimpleCollisionHalfHeight() : 0.0;
	const FVector Up(0.0, 0.0, TraceRise);
	const FVector Down(0.0, 0.0, TraceDepth);
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(PangeaContentCheck), false, &Actor);
	FHitResult Ground;

	// Only solid, static things count as ground. Trigger volumes are dynamic.
	if (!Actor.GetWorld()->LineTraceSingleByObjectType(Ground, Foot + Up, Foot - Down, FCollisionObjectQueryParams(ECC_WorldStatic), Query))
	{
		Add(EMessageSeverity::Warning, &Actor, TEXT("No ground was found under it. Load the area around it and check again."));
	}
	else if (Foot.Z - Ground.ImpactPoint.Z > HangingHeight)
	{
		Add(EMessageSeverity::Warning, &Actor, FString::Printf(TEXT("It hangs %.0f m above the ground."), (Foot.Z - Ground.ImpactPoint.Z) / 100.0));
	}
}

// ------------------------------------------------------------
// ------------------------ PATHS IN CODE ---------------------
// ------------------------------------------------------------

/** The cook follows references between assets. It cannot see a path that is only written in code, so that asset is missing in the package. */
void FPangeaContentCheck::CheckPaths()
{
	TArray<FString> CookedFolders;
	GConfig->GetArray(TEXT("/Script/UnrealEd.ProjectPackagingSettings"), TEXT("DirectoriesToAlwaysCook"), CookedFolders, GGameIni);

	// The same paths that Scripts/Test-PangeaPackage.ps1 checks, apart from those of the sample content.
	const FRegexPattern CodePattern(TEXT("(?<![\\w/])/(?:Game/_Game|GF_Pangea\\w*)/[\\w/]*\\w"));
	const IAssetRegistry& Registry = IAssetRegistry::GetChecked();
	TSet<FString> Done;
	for (const TPair<FString, FString>& Source : Sources)
	{
		const FString& File = Source.Key;
		const FString Name = FPaths::GetCleanFilename(File);
		if (File.Contains(TEXT("/Tests/")) || File.Contains(TEXT("Editor/")) || Name.StartsWith(TEXT("DefaultEditor")))
		{
			continue;
		}

		TArray<FString> Lines;
		Source.Value.ParseIntoArrayLines(Lines);
		for (const FString& Line : Lines)
		{
			const FString Start = Line.TrimStart();
			if (Start.StartsWith(TEXT("//")) || Start.StartsWith(TEXT("*")) || Start.StartsWith(TEXT("/*")) || Start.StartsWith(TEXT("#include")))
			{
				continue;
			}

			FRegexMatcher Matcher(CodePattern, Line);
			while (Matcher.FindNext())
			{
				const FString Path = Matcher.GetCaptureGroup(0);
				bool bKnown = false;
				Done.Add(Path, &bKnown);
				if (bKnown || Registry.HasAssets(*Path, true))
				{
					continue;
				}

				TArray<FName> Referencers;
				Registry.GetReferencers(*Path, Referencers);
				if (!FPackageName::DoesPackageExist(Path))
				{
					Add(EMessageSeverity::Error, nullptr, FString::Printf(TEXT("%s names %s, which does not exist."), *Name, *Path));
				}
				else if (Referencers.IsEmpty() && !File.EndsWith(TEXT(".ini"))
					&& !CookedFolders.ContainsByPredicate([&Path](const FString& Folder)
				{
					FString Cooked;
					return FParse::Value(*Folder, TEXT("Path="), Cooked) && Path.StartsWith(Cooked + TEXT("/"));
				}))
				{
					Add(EMessageSeverity::Warning,
						nullptr,
						FString::Printf(
							TEXT("%s is only named in %s, so it is missing in the packaged game. Add its folder to Additional Asset Directories to Cook."),
							*Path,
							*Name));
				}
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
