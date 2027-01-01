#include "Creator/PangeaCreatorRules.h"

#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/Blueprint.h"
#include "Misc/PackageName.h"

namespace PangeaCreatorRulesHelpers
{
static const TCHAR* const Harvestable = TEXT("/Script/GF_PangeaHarvestingSystemRuntime.PangeaHarvestable");
static const TCHAR* const WildNest = TEXT("/Script/PangeaBreedingSystem.PangeaWildNest");
static const TCHAR* const Item = TEXT("/Script/InventorySystem.ACFItem");
static const TCHAR* const Creature = TEXT("/Script/PangeaCore.PangeaCreatureDefinition");
static const TCHAR* const Person = TEXT("/Script/AscentCombatFramework.ACFCharacterDataAsset");
static const TCHAR* const Effect = TEXT("/Script/GameplayAbilities.GameplayEffect");
static const TCHAR* const Facility = TEXT("/Script/PangeaBaseUpgradeSystem.FacilityGroup");
static const TCHAR* const MiningDiscovery = TEXT("/Script/GF_PangeaMiningSystemRuntime.MiningDiscoveryNodeActor");
static const TCHAR* const Stockpile = TEXT("/Script/GF_PangeaMiningSystemRuntime.MiningSettlementStockpileActor");
static const TCHAR* const ConstructionSite = TEXT("/Script/PangeaQuests.PangeaConstructionSite");
static const TCHAR* const InspectSpot = TEXT("/Script/PangeaQuests.PangeaInspectSpot");

static const TArray<FPangeaTemplateRule>& GetTemplateRules()
{
	static const TArray<FPangeaTemplateRule> Rules = {
		{ EPangeaTemplateKind::ResourceNode,
			{ Harvestable },
			TEXT("BP_Pangea_Node_"),
			EPangeaPlaceKind::ResourceArea,
			TEXT("Set tool, yield and swings in the new harvest definition (DA_Pangea_Harvest_...), and the mesh in the Blueprint."),
			{},
			TEXT("Definition"),
			TEXT("DA_Pangea_Harvest_") },
		{ EPangeaTemplateKind::WildNest,
			{ WildNest },
			TEXT("BP_Pangea_WildNest_"),
			EPangeaPlaceKind::WildNest,
			TEXT("Pick the egg in Egg Item. Place adults of the species nearby: they guard the nest.") },
		{ EPangeaTemplateKind::BreedingSet,
			{ Creature },
			TEXT("BP_Pangea_WildNest_"),
			EPangeaPlaceKind::WildNest,
			TEXT("Place adults of the species near the nest: they guard it.") },
		{ EPangeaTemplateKind::Item,
			{ Item, TEXT(""), true },
			TEXT("BP_Pangea_Item_"),
			EPangeaPlaceKind::ItemPickup,
			TEXT("Set name, icon, world mesh and description in the item. Then name it in a harvest definition, recipe or quest.") },
		{ EPangeaTemplateKind::Recipe,
			{ TEXT("/Script/CraftingSystem.ACFCraftRecipeDataAsset") },
			TEXT("DA_Pangea_Recipe_"),
			{},
			TEXT("Set the needed items and the result. Then add it to Items Recipes in the crafting component of BP_Pangea_Blacksmith.") },
		{ EPangeaTemplateKind::SkillEffect,
			{ Effect, TEXT("GE_Pangea_Skill_") },
			TEXT("GE_Pangea_Skill_"),
			{},
			TEXT("Set the attribute and the amount. Then add a node for it in DA_Pangea_SkillTree_Survival.") },
		{ EPangeaTemplateKind::CompanionBonus,
			{ Effect, TEXT("GE_Pangea_Bonus_") },
			TEXT("GE_Pangea_Bonus_"),
			{},
			TEXT("Set the attribute and the amount. Then pick it as Companion Effect in the definition of a creature.") },
		{ EPangeaTemplateKind::Villager,
			{ Person, TEXT("DA_Pangea_") },
			TEXT("DA_Pangea_"),
			EPangeaPlaceKind::Villager,
			TEXT("Set the name and the look. Dialogue and quests are set on the placed person."),
			{ { nullptr, TEXT("Character.%s") } } },
		{ EPangeaTemplateKind::Dialogue,
			{ TEXT("/Script/AscentDialogueSystem.ADSDialogue"), TEXT("DLG_Pangea_") },
			TEXT("DLG_Pangea_"),
			{},
			TEXT("Write the lines and pick who speaks them. Then add it to the Dialogues of the placed person, or start it from a quest.") },
		{ EPangeaTemplateKind::Bark,
			{ TEXT("/Script/AscentDialogueSystem.ADSWorldDialogue"), TEXT("WDLG_Pangea_") },
			TEXT("WDLG_Pangea_"),
			{},
			TEXT("Write the line and pick who says it. Then start it from a quest or an actor.") },
		{ EPangeaTemplateKind::Quest,
			{ TEXT("/Script/AscentQuestSystem.AQSQuest"), TEXT("AQS_Pangea_") },
			TEXT("AQS_Pangea_"),
			{},
			TEXT(
				"Rewrite the texts, and check the targets, conditions and actions of every node: they still name the people, items, rewards and story flags of the template.") },
		{ EPangeaTemplateKind::ConstructionSite,
			{ ConstructionSite },
			TEXT("BP_Pangea_"),
			EPangeaPlaceKind::ConstructionSite,
			TEXT(
				"Set the meshes of the stages, the building time and the Speed Bonuses: their flags are still those of the template. A quest starts the building."),
			{ { TEXT("ProgressKey"), TEXT("Pangea.WorldState.%sProgress") }, { TEXT("StartedKey"), TEXT("Pangea.WorldState.%sStarted") } } },
		{ EPangeaTemplateKind::InspectSpot,
			{ InspectSpot },
			TEXT("BP_Pangea_"),
			EPangeaPlaceKind::InspectSpot,
			TEXT("Set the mesh, the found item, the chance and the messages."),
			{ { TEXT("FoundFlag"), TEXT("Pangea.WorldState.%sFound") } } },
		{ EPangeaTemplateKind::MiningSite,
			{ MiningDiscovery },
			TEXT("BP_Pangea_MiningDiscovery_"),
			EPangeaPlaceKind::MiningSite,
			TEXT(
				"Set levels, costs and output in the new DA_Pangea_MiningSite_... . Set Facility Tag and clear Unlocked in the Blueprint when the village must unlock it first."),
			{},
			TEXT("SiteDefinition"),
			TEXT("DA_Pangea_MiningSite_") },
		{ EPangeaTemplateKind::Facility,
			{ Facility },
			TEXT("BP_FG_Pangea_"),
			EPangeaPlaceKind::Facility,
			TEXT("Build it in the Blueprint. Then add it to the facility catalog of BUD_Village and to the level that unlocks it."),
			{ { TEXT("FacilityTag"), TEXT("Village.Facility.%s") } } },
	};
	return Rules;
}

static const TArray<FPangeaPlaceRule>& GetPlaceRules()
{
	static const TArray<FPangeaPlaceRule> Rules = {
		{ EPangeaPlaceKind::Creature, { Creature }, TEXT("Creatures") },
		{ EPangeaPlaceKind::CreatureGroup,
			{ Creature },
			TEXT("Creatures"),
			TEXT("/Game/_Game/Characters/Dinosaurs/Shared/BP_Pangea_AIGroupSpawner.BP_Pangea_AIGroupSpawner_C") },
		{ EPangeaPlaceKind::ResourceNode, { Harvestable }, TEXT("Gathering") },
		{ EPangeaPlaceKind::ResourceArea,
			{ Harvestable },
			TEXT("Gathering"),
			TEXT("/Game/_Game/HarvestingSystem/BP_Pangea_ResourceSpawner.BP_Pangea_ResourceSpawner_C") },
		{ EPangeaPlaceKind::ItemPickup,
			{ Item, TEXT(""), true },
			TEXT("Gathering"),
			TEXT("/Game/_Game/Quests/SideQuests/BP_Pangea_QuestPickup.BP_Pangea_QuestPickup_C") },
		{ EPangeaPlaceKind::WildNest, { WildNest }, TEXT("Creatures/WildNest") },
		{ EPangeaPlaceKind::NestRaid,
			{ TEXT("/Script/Engine.Actor"), TEXT("BP_Pangea_NestRaid") },
			TEXT("Creatures/WildNest"),
			nullptr,
			TEXT("Check in the Details which nest and creatures it uses.") },
		{ EPangeaPlaceKind::Villager, { Person, TEXT("DA_Pangea_") }, TEXT("Quests/NPCs"), TEXT("/Game/_Game/Characters/NPC/BP_Pangea_NPC.BP_Pangea_NPC_C") },
		{ EPangeaPlaceKind::InspectSpot, { InspectSpot }, TEXT("Quests") },
		{ EPangeaPlaceKind::ConstructionSite, { ConstructionSite }, TEXT("Quests") },
		{ EPangeaPlaceKind::SearchArea,
			{},
			TEXT("Quests"),
			TEXT("/Script/PangeaQuests.PangeaSearchArea"),
			TEXT("Set its Search Group, the Target Tag of its quest target and the radius of its sphere.") },
		{ EPangeaPlaceKind::TrackTrail,
			{ TEXT("/Script/GF_PangeaHuntingSystemRuntime.PangeaTrackTrail") },
			TEXT("Quests"),
			nullptr,
			TEXT("Pick the Creature at its end, bend the Trail spline over the ground and set the two objectives.") },
		{ EPangeaPlaceKind::MiningSite, { MiningDiscovery }, TEXT("Settlement") },
		{ EPangeaPlaceKind::MiningStockpile, { Stockpile }, TEXT("Settlement") },
		{ EPangeaPlaceKind::Facility, { Facility }, TEXT("Settlement") },
		{ EPangeaPlaceKind::Stable, { TEXT("/Script/PangeaBreedingSystem.PangeaBreedingStableActor") }, TEXT("Stable") },
		{ EPangeaPlaceKind::RestPoint, { TEXT("/Script/Engine.Actor"), TEXT("BP_Pangea_RestPoint") }, TEXT("Settlement") },
		{ EPangeaPlaceKind::RevivalStone,
			{ TEXT("/Script/PangeaQuests.PangeaRevivalStone") },
			TEXT("World/Revival"),
			nullptr,
			TEXT("It works when its Required Flag is set. Clear the flag for a stone that always works.") },
		{ EPangeaPlaceKind::DangerZone, { TEXT("/Script/Engine.Actor"), TEXT("BP_Pangea_DangerZone") }, TEXT("World/DangerZone") },
	};
	return Rules;
}
} // namespace PangeaCreatorRulesHelpers

bool FPangeaAssetRule::Accepts(const FAssetData& Asset) const
{
	const FString Folder = Asset.PackagePath.ToString() + TEXT("/");
	const bool bOwn = Folder.StartsWith(TEXT("/Game/_Game/")) || Folder.StartsWith(TEXT("/Game/Yarin/"));
	if (Class == nullptr || (!bOwn && !bAnyFolder) || (*Prefix != TEXT('\0') && !Asset.AssetName.ToString().StartsWith(Prefix)))
	{
		return false;
	}

	// Blueprints are judged by what they make. Reading the tag does not load them.
	FString NativeClass;
	const bool bBlueprint = Asset.GetTagValue(FBlueprintTags::NativeParentClassPath, NativeClass);
	const UClass* const AssetClass =
		bBlueprint ? FindObject<UClass>(nullptr, *FPackageName::ExportTextPathToObjectPath(NativeClass)) : Asset.GetClass(EResolveClass::No);
	const UClass* const Wanted = LoadClass<UObject>(nullptr, Class);
	if (AssetClass == nullptr || Wanted == nullptr || !AssetClass->IsChildOf(Wanted))
	{
		return false;
	}

	// A creature definition is a character too, but not a person.
	return FCString::Strcmp(Class, PangeaCreatorRulesHelpers::Person) != 0
		|| !AssetClass->IsChildOf(LoadClass<UObject>(nullptr, PangeaCreatorRulesHelpers::Creature));
}

UObject* FPangeaAssetRule::FindOnlyAsset() const
{
	if (Class == nullptr)
	{
		return nullptr;
	}

	FARFilter Filter;
	Filter.PackagePaths = { TEXT("/Game/_Game"), TEXT("/Game/Yarin") };
	Filter.bRecursivePaths = true;
	FAssetData Found;
	int32 Count = 0;
	IAssetRegistry::GetChecked().EnumerateAssets(Filter,
		[this, &Found, &Count](const FAssetData& Asset)
	{
		if (Accepts(Asset))
		{
			Found = Asset;
			++Count;
		}

		return Count < 2;
	});
	return Count == 1 ? Found.GetAsset() : nullptr;
}

const FPangeaTemplateRule& PangeaCreatorRules::Get(const EPangeaTemplateKind Kind)
{
	const FPangeaTemplateRule* const Rule =
		PangeaCreatorRulesHelpers::GetTemplateRules().FindByPredicate([Kind](const FPangeaTemplateRule& Entry) { return Entry.Kind == Kind; });
	check(Rule != nullptr);
	return *Rule;
}

const FPangeaPlaceRule& PangeaCreatorRules::Get(const EPangeaPlaceKind Kind)
{
	const FPangeaPlaceRule* const Rule =
		PangeaCreatorRulesHelpers::GetPlaceRules().FindByPredicate([Kind](const FPangeaPlaceRule& Entry) { return Entry.Kind == Kind; });
	check(Rule != nullptr);
	return *Rule;
}
