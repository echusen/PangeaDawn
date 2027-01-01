#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/SkeletalMesh.h"
#include "UObject/EnumProperty.h"

#include "AGSGraphNode.h"
#include "AQSQuestObjective.h"
#include "Creator/PangeaCreatorHelpers.h"
#include "Creator/PangeaCreatorLibrary.h"
#include "Creator/PangeaCreatorRequests.h"
#include "Creator/PangeaCreatorRules.h"
#include "Creator/PangeaTemplateBuilder.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Graph/AQSQuest.h"

namespace PangeaCreatorTestsHelpers
{
static const TCHAR* const TacoPath = TEXT("/Game/_Game/Characters/Dinosaurs/Taco/CD_Pangea_Taco.CD_Pangea_Taco");
static const TCHAR* const RamphyMesh = TEXT("/Game/Entities/Creatures/Companion/Ramphy/SK_Creat_Ramphorincus_M_AA.SK_Creat_Ramphorincus_M_AA");
static const TCHAR* const NestPath = TEXT("/Game/_Game/BreedingSystem/BP_Pangea_WildNest_Triceratops.BP_Pangea_WildNest_Triceratops");
static const TCHAR* const QuestPath = TEXT("/Game/_Game/Quests/SideQuests/AQS_Pangea_WaterReeds.AQS_Pangea_WaterReeds");
} // namespace PangeaCreatorTestsHelpers

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPangeaCreatorTest, "Pangea.Editor.Creator", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaCreatorTest::RunTest(const FString& Parameters)
{
	using namespace PangeaCreatorHelpers;
	using namespace PangeaCreatorTestsHelpers;

	// The creator reaches these by name only, so a rename compiles and breaks the wizard.
	const auto TestProperty = [this](const TCHAR* const ClassPath, const TCHAR* const PropertyName)
	{
		const UClass* const Class = LoadClass<UObject>(nullptr, ClassPath);
		TestTrue(FString::Printf(TEXT("%s has %s"), ClassPath, PropertyName), Class != nullptr && Class->FindPropertyByName(PropertyName) != nullptr);
	};
	for (const TCHAR* const PropertyName : { TEXT("bCanBeMount"), TEXT("bOnlyRaised"), TEXT("WildTeamTag"), TEXT("StruggleClass") })
	{
		TestProperty(TamingFragment, PropertyName);
	}

	for (const TCHAR* const PropertyName : { TEXT("IdentifiedFlag"), TEXT("Description"), TEXT("Facts") })
	{
		TestProperty(LogFragment, PropertyName);
	}

	for (const TCHAR* const PropertyName : { TEXT("OffspringCreatureDefinition"), TEXT("bInheritParentMaterials"), TEXT("InheritanceMaterialSlot") })
	{
		TestProperty(BreedingFragment, PropertyName);
	}

	TestProperty(GrowthFragment, TEXT("AdultDefinition"));
	TestProperty(GrowthFragment, TEXT("bTameWhenGrown"));
	TestProperty(GrowthFragment, TEXT("SizeWhenGrown"));
	TestProperty(TEXT("/Script/AscentDialogueSystem.ADSDialogueResponseNode"), TEXT("ActivationConditions"));
	TestProperty(TEXT("/Script/PangeaBreedingSystem.PangeaEggItem"), TEXT("WildParentStats"));
	TestProperty(TEXT("/Script/PangeaBreedingSystem.PangeaEggItem"), TEXT("CreatureDefinition"));
	TestProperty(TEXT("/Script/PangeaBreedingSystem.PangeaWildNest"), TEXT("EggItem"));
	TestProperty(TEXT("/Script/GF_PangeaMiningSystemRuntime.MiningDiscoveryNodeActor"), TEXT("SettlementResourceActor"));
	TestProperty(TEXT("/Script/InventorySystem.ACFWorldItem"), TEXT("ObjectMesh"));
	TestProperty(TEXT("/Script/InventorySystem.ACFWorldItem"), TEXT("bUseWorldMeshFromFirstItem"));
	TestProperty(TEXT("/Script/InventorySystem.ACFStorageComponent"), TEXT("Items"));
	TestProperty(TEXT("/Script/AscentQuestSystem.AQSQuestTargetComponent"), TEXT("TargetTag"));
	TestProperty(TEXT("/Script/AscentDialogueSystem.ADSBaseDialoguePartecipantComponent"), TEXT("PartecipantTag"));
	TestProperty(TEXT("/Script/AscentQuestSystem.AQSQuest"), TEXT("QuestTag"));
	TestProperty(TEXT("/Script/AscentQuestSystem.AQSQuest"), TEXT("QuestName"));
	TestProperty(TEXT("/Script/AscentQuestSystem.AQSQuestObjective"), TEXT("ObjectiveTag"));
	TestProperty(TEXT("/Script/GF_PangeaHarvestingSystemRuntime.PangeaHarvestable"), TEXT("Definition"));
	TestProperty(TEXT("/Script/GF_PangeaHarvestingSystemRuntime.PangeaResourceSpawner"), TEXT("NodeClasses"));
	TestProperty(TEXT("/Script/GF_PangeaHarvestingSystemRuntime.PangeaResourceSpawner"), TEXT("NodeCount"));
	TestProperty(TEXT("/Script/AIFramework.ACFAIGroupSpawner"), TEXT("bSpawnOnBeginPlay"));
	TestProperty(TEXT("/Script/AIFramework.ACFGroupAIComponent"), TEXT("bOverrideAgentTeam"));
	TestProperty(TEXT("/Script/AscentTeams.ACFTeamComponent"), TEXT("CurrentTeam"));
	TestProperty(TEXT("/Script/AscentCombatFramework.ACFCharacterInitializerComponent"), TEXT("CharacterInitDataAsset"));

	// Every kind in the menus finds its class and at least one asset to start from.
	FARFilter Filter;
	Filter.PackagePaths = { TEXT("/Game/_Game") };
	Filter.bRecursivePaths = true;
	TArray<FAssetData> Assets;
	IAssetRegistry::GetChecked().GetAssets(Filter, Assets);
	const auto TestAssets = [this, &Assets](const FString& Kind, const FPangeaAssetRule& Rule)
	{
		if (Rule.Class != nullptr)
		{
			TestNotNull(Kind + TEXT(": class"), LoadClass<UObject>(nullptr, Rule.Class));
			TestTrue(Kind + TEXT(": an asset fits"), Assets.ContainsByPredicate([&Rule](const FAssetData& Asset) { return Rule.Accepts(Asset); }));
		}
	};

	const UEnum* const TemplateKinds = StaticEnum<EPangeaTemplateKind>();
	for (int32 Index = 0; Index < TemplateKinds->NumEnums() - 1; ++Index)
	{
		const FString Kind = TemplateKinds->GetNameStringByIndex(Index);
		const FPangeaTemplateRule& Rule = PangeaCreatorRules::Get(static_cast<EPangeaTemplateKind>(TemplateKinds->GetValueByIndex(Index)));
		TestAssets(Kind, Rule.Asset);
		for (const FPangeaTagRule& Tag : Rule.Tags)
		{
			if (Tag.Property != nullptr)
			{
				TestProperty(Rule.Asset.Class, Tag.Property);
			}
		}

		if (Rule.DataProperty != nullptr)
		{
			TestProperty(Rule.Asset.Class, Rule.DataProperty);
		}
	}

	const UEnum* const PlaceKinds = StaticEnum<EPangeaPlaceKind>();
	for (int32 Index = 0; Index < PlaceKinds->NumEnums() - 1; ++Index)
	{
		const FString Kind = PlaceKinds->GetNameStringByIndex(Index);
		const FPangeaPlaceRule& Rule = PangeaCreatorRules::Get(static_cast<EPangeaPlaceKind>(PlaceKinds->GetValueByIndex(Index)));
		TestAssets(Kind, Rule.Asset);
		if (Rule.ActorClass != nullptr)
		{
			TestNotNull(Kind + TEXT(": actor"), LoadClass<AActor>(nullptr, Rule.ActorClass));
		}
	}

	// A copied quest that kept the node ids would finish the steps of its template.
	UAQSQuest* const Quest = LoadObject<UAQSQuest>(nullptr, QuestPath);
	if (TestNotNull(TEXT("Quest"), Quest))
	{
		UAQSQuest* const Copy = DuplicateObject<UAQSQuest>(Quest, GetTransientPackage());
		FPangeaTemplateBuilder::RenewNodeIds(*Copy);
		TestEqual(TEXT("The copy has all nodes"), Copy->GetAllNodes().Num(), Quest->GetAllNodes().Num());
		for (const UAGSGraphNode* const Node : Copy->GetAllNodes())
		{
			TestNull(TEXT("A copied node has an id of its own"), Quest->GetNodeById(Node->GetNodeId()));
		}
	}

	// These are refused before anything is written.
	UPangeaNewFromTemplate* const Copying = NewObject<UPangeaNewFromTemplate>();
	TArray<FText> Messages;
	Copying->Kind = EPangeaTemplateKind::Quest;
	Copying->Template = Quest;
	Copying->Name = TEXT("WaterReeds");
	TestTrue(TEXT("A loaded quest fits"), PangeaCreatorRules::Get(EPangeaTemplateKind::Quest).Asset.Accepts(FAssetData(Quest)));
	TestTrue(TEXT("A loaded Blueprint fits"),
		PangeaCreatorRules::Get(EPangeaTemplateKind::WildNest).Asset.Accepts(FAssetData(LoadObject<UObject>(nullptr, NestPath))));
	TestNull(TEXT("A used quest name is refused"), UPangeaCreatorLibrary::CreateFromTemplate(Copying, Messages));
	TestTrue(TEXT("The message names the used name"),
		Messages.ContainsByPredicate([](const FText& Message) { return Message.ToString().Contains(TEXT("AQS_Pangea_WaterReeds exists already")); }));
	Copying->Kind = EPangeaTemplateKind::Recipe;
	Copying->Name = TEXT("CreatorTest");
	TestNull(TEXT("A template of another kind is refused"), UPangeaCreatorLibrary::CreateFromTemplate(Copying, Messages));

	// Picking a template and a body fills in the answers. Nothing is created here: that writes to shared assets.
	UPangeaNewCreature* const Request = NewObject<UPangeaNewCreature>();
	TArray<FText> Problems;
	TArray<FText> Hints;
	UPangeaCreatorLibrary::ReviewNewCreature(Request, Problems, Hints);
	TestTrue(TEXT("An empty request has problems"), !Problems.IsEmpty());

	Request->Template = LoadObject<UPangeaCreatureDefinition>(nullptr, TacoPath);
	Request->Name = TEXT("CreatorTest");
	if (!TestNotNull(TEXT("Taco"), Request->Template.Get()))
	{
		return false;
	}

	Request->FillFromTemplate();
	TestFalse(TEXT("A variant keeps the rig"), Request->bNewRig);
	TestEqual(TEXT("Five attributes"), Request->Attributes.Num(), 5);
	UPangeaCreatorLibrary::ReviewNewCreature(Request, Problems, Hints);
	for (const FText& Problem : Problems)
	{
		AddError(TEXT("Variant: ") + Problem.ToString());
	}

	Request->Mesh = LoadObject<USkeletalMesh>(nullptr, RamphyMesh);
	Request->FillFromMesh();
	TestTrue(TEXT("Another skeleton is a new rig"), Request->bNewRig);
	TestNotNull(TEXT("Idle found"), Request->Idle.Get());
	TestNotNull(TEXT("Walk found"), Request->Walk.Get());
	TestNotNull(TEXT("Death found"), Request->Death.Get());
	TestEqual(TEXT("Head"), Request->HeadBone, FName(TEXT("Head")));
	TestEqual(TEXT("Mouth"), Request->MouthBone, FName(TEXT("Jaw")));
	UPangeaCreatorLibrary::ReviewNewCreature(Request, Problems, Hints);
	for (const FText& Problem : Problems)
	{
		AddError(TEXT("New body: ") + Problem.ToString());
	}

	Request->Name = TEXT("Taco");
	UPangeaCreatorLibrary::ReviewNewCreature(Request, Problems, Hints);
	TestTrue(TEXT("A used name is refused"), !Problems.IsEmpty());

	TArray<FText> Errors;
	TArray<FText> Warnings;
	UPangeaCreatorLibrary::CheckCreature(Request->Template, Errors, Warnings);
	for (const FText& Error : Errors)
	{
		AddError(TEXT("Taco: ") + Error.ToString());
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
