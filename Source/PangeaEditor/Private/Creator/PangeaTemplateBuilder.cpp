#include "Creator/PangeaTemplateBuilder.h"

#include "AssetRegistry/IAssetRegistry.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/CurveTable.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "FileHelpers.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "ObjectTools.h"

#include "ACFGASTypes.h"
#include "ACMCollisionManagerComponent.h"
#include "ACMTypes.h"
#include "Actors/ACFCharacter.h"
#include "AGSGraph.h"
#include "AGSGraphNode.h"
#include "AQSQuestObjective.h"
#include "AQSTypes.h"
#include "Creator/PangeaCreatorHelpers.h"
#include "Creator/PangeaCreatorRequests.h"
#include "Creator/PangeaCreatorRules.h"
#include "Data/ACFCharacterFragment.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Graph/AQSObjectiveNode.h"
#include "Graph/AQSQuest.h"
#include "Items/ACFItem.h"

using namespace PangeaCreatorHelpers;

namespace PangeaTemplateBuilderHelpers
{
static const TCHAR* const QuestTablePath = TEXT("/Game/_Game/Quests/DT_Pangea_Quests.DT_Pangea_Quests");

/** The one species that breeds already. Its rules, egg and nest are the templates for every other species. */
static const TCHAR* const ExampleAdultPath = TEXT("/Game/_Game/Characters/Dinosaurs/Triceratops/CD_Triceratops.CD_Triceratops");
static const TCHAR* const ExampleEggPath = TEXT("/Game/_Game/Items/BP_Pangea_Item_TriceratopsEgg.BP_Pangea_Item_TriceratopsEgg");
static const TCHAR* const ExampleNestPath = TEXT("/Game/_Game/BreedingSystem/BP_Pangea_WildNest_Triceratops.BP_Pangea_WildNest_Triceratops");
static const TCHAR* const ScalingPath = TEXT("/Game/_Game/Core/Attributes/CT_Pangea_AttributeScaling.CT_Pangea_AttributeScaling");

/** Size and strength of the young, compared to a grown one. The size is that of the young Triceratops. */
static constexpr float YoungSize = 0.3f;
static constexpr float YoungStrength = 0.35f;

/** The mesh hangs this much lower than the capsule on every creature. */
static constexpr float FloorGap = 2.1f;

/** Curve that turns Constitution into this statistic, or null. */
static const TCHAR* GetScalingRow(const FString& StatTag)
{
	if (StatTag == TEXT("RPG.Statistics.Health"))
	{
		return TEXT("ConstitutionToMaxHealth");
	}

	return StatTag == TEXT("RPG.Statistics.Equilibrium") ? TEXT("ConstitutionToEquilibium") : nullptr;
}

static const FACFAttributeInits* FindAttributes(const UPangeaCreatureDefinition& Creature)
{
	const UDataTable* const Table = Creature.CharacterRow.DataTable;
	return Table != nullptr ? Table->FindRow<FACFAttributeInits>(Creature.CharacterRow.RowName, TEXT("Breeding"), false) : nullptr;
}

/** Material the creature shows in this slot of its body. */
static const UMaterialInterface* GetBodyMaterial(const UPangeaCreatureDefinition& Creature, const int32 Slot)
{
	const USkeletalMesh* const Body = GetMesh(&Creature);
	if (Body == nullptr || !Body->GetMaterials().IsValidIndex(Slot))
	{
		return nullptr;
	}

	const FSkeletalMaterial& Material = Body->GetMaterials()[Slot];
	const FMaterialOverrideData* const Override = Creature.MeshComponents[0].MaterialOverrides.FindByPredicate(
		[&Material](const FMaterialOverrideData& Entry) { return Entry.SlotName == Material.MaterialSlotName && Entry.Material != nullptr; });
	return Override != nullptr ? static_cast<const UMaterialInterface*>(Override->Material) : static_cast<const UMaterialInterface*>(Material.MaterialInterface);
}
} // namespace PangeaTemplateBuilderHelpers

FPangeaTemplateBuilder::FPangeaTemplateBuilder(const UPangeaNewFromTemplate& InRequest, TArray<FText>& InMessages)
	: Request(InRequest)
	, Rule(PangeaCreatorRules::Get(InRequest.Kind))
	, Messages(InMessages)
{
}

UObject* FPangeaTemplateBuilder::Build()
{
	Messages.Reset();
	if (Request.Template == nullptr || !Rule.Asset.Accepts(FAssetData(Request.Template)))
	{
		Fail(TEXT("Pick a template that fits."));
		return nullptr;
	}

	UObject* const Result = Request.Kind == EPangeaTemplateKind::BreedingSet ? BuildBreedingSet() : BuildCopy();
	if (Result == nullptr)
	{
		ObjectTools::ForceDeleteObjects(Created, false);
		return nullptr;
	}

	AddText(Messages, Rule.NextStep);

	// From here on the assets are complete, so a failed save keeps them: they stay unsaved in the Editor.
	if (!Save())
	{
		AddText(Messages, TEXT("Not everything could be saved. Look for assets with a star in the Content Browser and save them."));
	}

	return Result;
}

// ------------------------------------------------------------
// ----------------------- ONE NEW ASSET ----------------------
// ------------------------------------------------------------

UObject* FPangeaTemplateBuilder::BuildCopy()
{
	ReviewNaming(Request.Name, Request.Folder.Path, true, Messages);
	const FString AssetName = Rule.NewPrefix + Request.Name;
	if (AssetNameExists(AssetName) || (Rule.DataPrefix != nullptr && AssetNameExists(Rule.DataPrefix + Request.Name)))
	{
		AddText(Messages, FString::Printf(TEXT("%s exists already. Pick another name."), *AssetName));
	}

	if (!ReviewTags() || !Messages.IsEmpty())
	{
		return nullptr;
	}

	Asset = CopyAsset(*Request.Template, AssetName, Request.Folder.Path, Created, Messages);
	if (UAGSGraph* const Graph = Cast<UAGSGraph>(Asset))
	{
		RenewNodeIds(*Graph);
	}

	return Asset != nullptr && CopyOwnData() && SetTags() && AddQuestRow() ? Asset : nullptr;
}

/** Refuses tags that exist: they belong to something else, and the copy would react to it. */
bool FPangeaTemplateBuilder::ReviewTags()
{
	const bool bQuest = Request.Kind == EPangeaTemplateKind::Quest;
	if (Rule.Tags.IsEmpty() && !bQuest)
	{
		return true;
	}

	if (AreTagsLocked())
	{
		return Fail(TEXT("DefaultGameplayTags.ini is write-protected."));
	}

	TArray<FString> Tags;
	for (const FPangeaTagRule& Tag : Rule.Tags)
	{
		// The tag of a person may exist before the person does: quests and dialogues are often written first.
		if (Tag.Property != nullptr)
		{
			Tags.Add(FString(Tag.Format).Replace(TEXT("%s"), *Request.Name));
		}
	}

	if (bQuest)
	{
		Tags.Add(TEXT("Quest.") + Request.Name);
		const UDataTable* const Table = LoadObject<UDataTable>(nullptr, PangeaTemplateBuilderHelpers::QuestTablePath);
		if (Table == nullptr || Table->GetRowStruct() != FAQSQuestData::StaticStruct() || IsLocked(Table->GetPackage()->GetName()))
		{
			return Fail(TEXT("The quest table DT_Pangea_Quests is missing or write-protected."));
		}

		if (Table->FindRowUnchecked(*Request.Name) != nullptr)
		{
			return Fail(TEXT("DT_Pangea_Quests has a quest with this name. Pick another name."));
		}
	}

	for (const FString& Tag : Tags)
	{
		if (FGameplayTag::RequestGameplayTag(*Tag, false).IsValid())
		{
			return Fail(FString::Printf(TEXT("The gameplay tag %s exists already. Pick another name."), *Tag));
		}
	}

	return true;
}

/** Without its own data, changing the copy would change the template too. */
bool FPangeaTemplateBuilder::CopyOwnData()
{
	if (Rule.DataProperty == nullptr)
	{
		return true;
	}

	UBlueprint* const Blueprint = CastChecked<UBlueprint>(Asset);
	UObject* const Defaults = Blueprint->GeneratedClass->GetDefaultObject();
	const TObjectPtr<UObject>* const Data = FindValue<TObjectPtr<UObject>>(Defaults, Rule.DataProperty);
	if (Data == nullptr || *Data == nullptr)
	{
		return Fail(TEXT("The template has no definition to copy."));
	}

	UObject* const NewData = CopyAsset(**Data, Rule.DataPrefix + Request.Name, Request.Folder.Path, Created, Messages);
	if (NewData == nullptr)
	{
		return false;
	}

	Defaults->Modify();
	SetValue<TObjectPtr<UObject>>(Defaults, Rule.DataProperty, NewData);
	return Compile(*Blueprint) ? true : Fail(TEXT("The new Blueprint does not compile."));
}

void FPangeaTemplateBuilder::RenewNodeIds(UAGSGraph& Graph)
{
	Graph.Modify();
	for (UAGSGraphNode* const Node : Graph.GetAllNodes())
	{
		if (Node != nullptr)
		{
			Node->Modify();
			Node->SetNodeId(FGuid::NewGuid());
		}
	}
}

FString FPangeaTemplateBuilder::GetQuestTag(const FString& TemplateTag) const
{
	FString Step;
	TemplateTag.Split(TEXT("."), nullptr, &Step, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
	return FString::Printf(TEXT("Quest.%s.%s"), *Request.Name, *Step);
}

bool FPangeaTemplateBuilder::SetTags()
{
	struct FNewTag
	{
		UObject* Owner;
		const TCHAR* Property;
		FString Tag;
	};
	TArray<FNewTag> NewTags;

	UBlueprint* const Blueprint = Cast<UBlueprint>(Asset);
	UObject* const Defaults = Blueprint != nullptr ? Blueprint->GeneratedClass->GetDefaultObject() : Asset;
	for (const FPangeaTagRule& Tag : Rule.Tags)
	{
		NewTags.Add({ Defaults, Tag.Property, FString(Tag.Format).Replace(TEXT("%s"), *Request.Name) });
	}

	if (UAQSQuest* const Quest = Cast<UAQSQuest>(Asset))
	{
		NewTags.Add({ Quest, TEXT("QuestTag"), TEXT("Quest.") + Request.Name });
		for (UAGSGraphNode* const Node : Quest->GetAllNodes())
		{
			const UAQSObjectiveNode* const Step = Cast<UAQSObjectiveNode>(Node);
			UAQSQuestObjective* const Objective = Step != nullptr ? Step->GetQuestObjective() : nullptr;
			const FGameplayTag* const Old = FindValue<FGameplayTag>(Objective, TEXT("ObjectiveTag"));
			if (Old != nullptr && Old->IsValid())
			{
				NewTags.Add({ Objective, TEXT("ObjectiveTag"), GetQuestTag(Old->ToString()) });
			}
		}

		if (!SetValue<FText>(Quest, TEXT("QuestName"), FText::FromString(Request.Name)))
		{
			return Fail(TEXT("The quest has no name property. Run the test Pangea.Editor.Creator: something was renamed."));
		}
	}

	// Before the first tag is written: a tag cannot be taken back.
	for (const FNewTag& Tag : NewTags)
	{
		if (Tag.Property != nullptr && FindValue<FGameplayTag>(Tag.Owner, Tag.Property) == nullptr)
		{
			return Fail(FString::Printf(TEXT("%s was not found. Run the test Pangea.Editor.Creator: something was renamed."), Tag.Property));
		}
	}

	bool bSet = true;
	for (const FNewTag& Tag : NewTags)
	{
		const FGameplayTag Added = AddTag(Tag.Tag, FString());
		if (!Added.IsValid())
		{
			return Fail(FString::Printf(TEXT("The gameplay tag %s could not be added."), *Tag.Tag));
		}

		if (Tag.Property != nullptr)
		{
			Tag.Owner->Modify();
			bSet &= SetValue<FGameplayTag>(Tag.Owner, Tag.Property, Added);
		}
	}

	if (!NewTags.IsEmpty() && Blueprint != nullptr)
	{
		bSet &= Compile(*Blueprint);
	}

	return bSet ? true : Fail(TEXT("The new tags could not be set."));
}

bool FPangeaTemplateBuilder::AddQuestRow()
{
	UAQSQuest* const Quest = Cast<UAQSQuest>(Asset);
	if (Quest == nullptr)
	{
		return true;
	}

	UDataTable* const Table = LoadObject<UDataTable>(nullptr, PangeaTemplateBuilderHelpers::QuestTablePath);
	FAQSQuestData Row;
	Row.Quest = Quest;
	Table->Modify();
	Table->AddRow(*Request.Name, Row);
	Table->MarkPackageDirty();
	Shared.Add(Table->GetPackage());
	return true;
}

// ------------------------------------------------------------
// ------------------------- BREEDING -------------------------
// ------------------------------------------------------------

UObject* FPangeaTemplateBuilder::BuildBreedingSet()
{
	using namespace PangeaTemplateBuilderHelpers;

	UPangeaCreatureDefinition* const Adult = CastChecked<UPangeaCreatureDefinition>(Request.Template);
	const FString Species = Adult->SpeciesId.ToString();
	ReviewNaming(Species, Request.Folder.Path, false, Messages);
	if (FindFragment(Adult, BreedingFragment) != nullptr || FindFragment(Adult, GrowthFragment) != nullptr)
	{
		AddText(Messages, TEXT("This creature breeds already, or is a young one."));
	}

	UDataTable* const Table = const_cast<UDataTable*>(Adult->CharacterRow.DataTable.Get());
	const FName YoungRow(*(Species + TEXT("_Child")));
	if (GetCreatureDefaults(Adult) == nullptr || GetMesh(Adult) == nullptr || FindAttributes(*Adult) == nullptr)
	{
		AddText(Messages, TEXT("The creature is incomplete. It needs a Blueprint, a mesh and an attribute row."));
	}
	else if (IsLocked(Table->GetPackage()->GetName()) || IsLocked(Adult->GetPackage()->GetName()))
	{
		AddText(Messages, TEXT("The attribute table or the creature definition is write-protected."));
	}
	else if (Table->FindRowUnchecked(YoungRow) != nullptr)
	{
		AddText(Messages, FString::Printf(TEXT("The attribute table has a row %s already."), *YoungRow.ToString()));
	}

	for (const FString& Name : { FString::Printf(TEXT("BP_Pangea_%sChild"), *Species),
			 FString::Printf(TEXT("CD_Pangea_%s_Child"), *Species),
			 FString::Printf(TEXT("BP_Pangea_Item_%sEgg"), *Species),
			 FString::Printf(TEXT("BP_Pangea_WildNest_%s"), *Species) })
	{
		if (AssetNameExists(Name))
		{
			AddText(Messages, FString::Printf(TEXT("%s exists already."), *Name));
		}
	}

	if (!Messages.IsEmpty() || !MakeYoung(*Adult, Species) || !MakeEggAndNest(*Adult, Species))
	{
		return nullptr;
	}

	FACFAttributeInits Row = *FindAttributes(*Adult);
	for (FAttributeInit& Attribute : Row.PawnAttributesInit)
	{
		Attribute.InitValue = FMath::RoundToFloat(Attribute.InitValue * YoungStrength);
	}

	Table->Modify();
	Table->AddRow(YoungRow, Row);
	Table->MarkPackageDirty();
	Shared.Add(Table->GetPackage());
	LinkAdult(*Adult);
	return Nest;
}

bool FPangeaTemplateBuilder::MakeYoung(UPangeaCreatureDefinition& Adult, const FString& Species)
{
	using namespace PangeaTemplateBuilderHelpers;

	const UPangeaCreatureDefinition* const Example = LoadObject<UPangeaCreatureDefinition>(nullptr, ExampleAdultPath);
	const TObjectPtr<UPangeaCreatureDefinition>* const ExampleYoung =
		FindValue<TObjectPtr<UPangeaCreatureDefinition>>(FindFragment(Example, BreedingFragment), TEXT("OffspringCreatureDefinition"));
	UACFCharacterFragment* const ExampleGrowth = ExampleYoung != nullptr ? FindFragment(*ExampleYoung, GrowthFragment) : nullptr;
	UBlueprint* const AdultBlueprint = UBlueprint::GetBlueprintFromClass(Adult.CreatureClass.LoadSynchronous());
	if (ExampleGrowth == nullptr || AdultBlueprint == nullptr)
	{
		return Fail(TEXT("The young Triceratops was not found. It is the example for all young creatures."));
	}

	const FString& Folder = Request.Folder.Path;
	UBlueprint* const Blueprint = Cast<UBlueprint>(CopyAsset(*AdultBlueprint, FString::Printf(TEXT("BP_Pangea_%sChild"), *Species), Folder, Created, Messages));
	Young = Cast<UPangeaCreatureDefinition>(CopyAsset(Adult, FString::Printf(TEXT("CD_Pangea_%s_Child"), *Species), Folder, Created, Messages));
	if (Blueprint == nullptr || Young == nullptr)
	{
		return false;
	}

	// The body.
	const float HalfHeight = Adult.CapsuleHalfHeight * YoungSize;
	AACFCharacter* const Defaults = CastChecked<AACFCharacter>(Blueprint->GeneratedClass->GetDefaultObject());
	Defaults->Modify();
	bool bSet = SetValue<TObjectPtr<UPangeaCreatureDefinition>>(Defaults, TEXT("CreatureDefinition"), Young);
	Defaults->GetMesh()->SetRelativeScale3D(Defaults->GetMesh()->GetRelativeScale3D() * YoungSize);
	Defaults->GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, -HalfHeight - FloorGap));
	Defaults->GetCapsuleComponent()->InitCapsuleSize(Adult.CapsuleRadius * YoungSize, HalfHeight);
	TMap<FName, FTraceInfo>* const Traces =
		FindValue<TMap<FName, FTraceInfo>>(Defaults->FindComponentByClass<UACMCollisionManagerComponent>(), TEXT("DamageTraces"));
	bSet &= Traces != nullptr;
	if (Traces != nullptr)
	{
		for (TPair<FName, FTraceInfo>& Trace : *Traces)
		{
			Trace.Value.Radius *= YoungSize;
			Trace.Value.BaseDamage *= YoungStrength;
		}
	}

	if (!bSet || !Compile(*Blueprint))
	{
		return Fail(TEXT("The Blueprint of the young one could not be set up."));
	}

	// The definition. It can not be tamed, identified or bred: that starts when it is grown.
	Young->Modify();
	Young->CreatureClass = Blueprint->GeneratedClass.Get();
	Young->CapsuleRadius = Adult.CapsuleRadius * YoungSize;
	Young->CapsuleHalfHeight = HalfHeight;
	Young->CharacterRow.RowName = *(Species + TEXT("_Child"));
	Young->Team = FGameplayTag::RequestGameplayTag(CalmTeam);
	Young->CompanionEffect = nullptr;
	Young->CompanionEffectText = FText::GetEmpty();
	if (Young->MeshComponents[0].bOverrideScale)
	{
		Young->MeshComponents[0].Scale *= YoungSize;
	}

	const bool bTameable = Young->Fragments.Remove(FindFragment(Young, TamingFragment)) > 0;
	Young->Fragments.Remove(FindFragment(Young, LogFragment));
	Young->Fragments.Remove(nullptr);

	UACFCharacterFragment* const Growth = DuplicateObject<UACFCharacterFragment>(ExampleGrowth, Young);
	Young->Fragments.Add(Growth);
	Young->MarkPackageDirty();
	if (!bTameable)
	{
		AddText(Messages, TEXT("The species cannot be tamed, so a grown one becomes wild. Add a Taming fragment to its definition to keep it."));
	}

	return SetValue<TObjectPtr<UPangeaCreatureDefinition>>(Growth, TEXT("AdultDefinition"), &Adult) && SetValue<bool>(Growth, TEXT("bTameWhenGrown"), bTameable)
		? true
		: Fail(TEXT("The growth of the young one could not be set. Run the test Pangea.Editor.Creator: something was renamed."));
}

bool FPangeaTemplateBuilder::MakeEggAndNest(UPangeaCreatureDefinition& Adult, const FString& Species)
{
	using namespace PangeaTemplateBuilderHelpers;

	UBlueprint* const ExampleEgg = LoadObject<UBlueprint>(nullptr, ExampleEggPath);
	UBlueprint* const ExampleNest = LoadObject<UBlueprint>(nullptr, ExampleNestPath);
	if (ExampleEgg == nullptr || ExampleNest == nullptr)
	{
		return Fail(TEXT("The egg or the nest of the Triceratops was not found. They are the example for all species."));
	}

	const FString& Folder = Request.Folder.Path;
	UBlueprint* const Egg = Cast<UBlueprint>(CopyAsset(*ExampleEgg, FString::Printf(TEXT("BP_Pangea_Item_%sEgg"), *Species), Folder, Created, Messages));
	Nest = Cast<UBlueprint>(CopyAsset(*ExampleNest, FString::Printf(TEXT("BP_Pangea_WildNest_%s"), *Species), Folder, Created, Messages));
	if (Egg == nullptr || Nest == nullptr)
	{
		return false;
	}

	UObject* const EggDefaults = Egg->GeneratedClass->GetDefaultObject();
	EggDefaults->Modify();
	FItemDescriptor* const Info = FindValue<FItemDescriptor>(EggDefaults, TEXT("ItemInfo"));
	if (Info == nullptr || !SetValue<TObjectPtr<UPangeaCreatureDefinition>>(EggDefaults, TEXT("CreatureDefinition"), &Adult)
		|| !SetWildParentStats(*EggDefaults, Adult))
	{
		return Fail(TEXT("The egg could not be set up. Run the test Pangea.Editor.Creator: something was renamed."));
	}

	const FText SpeciesName = Adult.ChatacterName.IsEmpty() ? FText::FromString(Species) : Adult.ChatacterName;
	Info->Name = FText::Format(NSLOCTEXT("PangeaCreator", "EggName", "{0} Egg"), SpeciesName);
	if (!Compile(*Egg))
	{
		return Fail(TEXT("The egg does not compile."));
	}

	UObject* const NestDefaults = Nest->GeneratedClass->GetDefaultObject();
	NestDefaults->Modify();
	if (!SetValue<TSubclassOf<UObject>>(NestDefaults, TEXT("EggItem"), Egg->GeneratedClass.Get()) || !Compile(*Nest))
	{
		return Fail(TEXT("The nest could not be set up."));
	}

	return true;
}

/** A stolen egg has no parents to ask, so it carries their usual values. A missing value would be inherited as zero. */
bool FPangeaTemplateBuilder::SetWildParentStats(UObject& EggDefaults, const UPangeaCreatureDefinition& Adult) const
{
	using namespace PangeaTemplateBuilderHelpers;

	const FAttributeInit* const Constitution = FindAttributes(Adult)->PawnAttributesInit.FindByPredicate(
		[](const FAttributeInit& Entry) { return Entry.Attribute.GetName() == TEXT("Constitution"); });
	const UCurveTable* const Scaling = LoadObject<UCurveTable>(nullptr, ScalingPath);
	const FArrayProperty* const List = CastField<FArrayProperty>(EggDefaults.GetClass()->FindPropertyByName(TEXT("WildParentStats")));
	const FStructProperty* const Entry = List != nullptr ? CastField<FStructProperty>(List->Inner) : nullptr;
	const FProperty* const Tag = Entry != nullptr ? Entry->Struct->FindPropertyByName(TEXT("StatTag")) : nullptr;
	const FFloatProperty* const Value = Entry != nullptr ? CastField<FFloatProperty>(Entry->Struct->FindPropertyByName(TEXT("Value"))) : nullptr;
	if (Constitution == nullptr || Scaling == nullptr || Tag == nullptr || Tag->GetSize() != sizeof(FGameplayTag) || Value == nullptr)
	{
		return false;
	}

	FScriptArrayHelper Stats(List, List->ContainerPtrToValuePtr<void>(&EggDefaults));
	for (int32 Index = 0; Index < Stats.Num(); ++Index)
	{
		const TCHAR* const RowName = GetScalingRow(Tag->ContainerPtrToValuePtr<FGameplayTag>(Stats.GetRawPtr(Index))->ToString());
		const FRealCurve* const Curve = RowName != nullptr ? Scaling->FindCurve(RowName, TEXT("Breeding"), false) : nullptr;
		if (Curve == nullptr)
		{
			return false;
		}

		Value->SetPropertyValue_InContainer(Stats.GetRawPtr(Index), FMath::RoundToFloat(Curve->Eval(Constitution->InitValue)));
	}

	return Stats.Num() > 0;
}

void FPangeaTemplateBuilder::LinkAdult(UPangeaCreatureDefinition& Adult)
{
	using namespace PangeaTemplateBuilderHelpers;

	const UPangeaCreatureDefinition* const Example = LoadObject<UPangeaCreatureDefinition>(nullptr, ExampleAdultPath);
	Adult.Modify();
	UACFCharacterFragment* const Breeding = DuplicateObject<UACFCharacterFragment>(FindFragment(Example, BreedingFragment), &Adult);
	Adult.Fragments.Add(Breeding);
	SetValue<TObjectPtr<UPangeaCreatureDefinition>>(Breeding, TEXT("OffspringCreatureDefinition"), Young);

	// Colours are inherited by parameter name, so only a body with the same base material has them.
	const int32* const ExampleSlot = FindValue<int32>(Breeding, TEXT("InheritanceMaterialSlot"));
	const UMaterialInterface* const ExampleMaterial = ExampleSlot != nullptr ? GetBodyMaterial(*Example, *ExampleSlot) : nullptr;
	int32 ColourSlot = INDEX_NONE;
	for (int32 Slot = 0; ExampleMaterial != nullptr && ColourSlot == INDEX_NONE && Slot < GetMesh(&Adult)->GetMaterials().Num(); ++Slot)
	{
		const UMaterialInterface* const Material = GetBodyMaterial(Adult, Slot);
		ColourSlot = Material != nullptr && Material->GetMaterial() == ExampleMaterial->GetMaterial() ? Slot : INDEX_NONE;
	}

	SetValue<bool>(Breeding, TEXT("bInheritParentMaterials"), ColourSlot != INDEX_NONE);
	if (ColourSlot != INDEX_NONE)
	{
		SetValue<int32>(Breeding, TEXT("InheritanceMaterialSlot"), ColourSlot);
	}
	else
	{
		AddText(Messages, TEXT("The young ones look alike: the material of this body has no colours that can be inherited."));
	}

	Adult.PostEditChange();
	Adult.MarkPackageDirty();
	Shared.Add(Adult.GetPackage());
	AddText(Messages, FString::Printf(TEXT("%s can breed now. Its young is %s."), *Adult.GetName(), *Young->GetName()));
}

// ------------------------------------------------------------
// -------------------------- COMMON --------------------------
// ------------------------------------------------------------

bool FPangeaTemplateBuilder::Fail(const FString& Reason)
{
	AddText(Messages, Reason);
	return false;
}

bool FPangeaTemplateBuilder::Save()
{
	TArray<UPackage*> Packages = Shared;
	for (const UObject* const Made : Created)
	{
		Packages.Add(Made->GetPackage());
	}

	return UEditorLoadingAndSavingUtils::SavePackages(Packages, false);
}
