#include "Creator/PangeaCreatorLibrary.h"

#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "AnimNotifyState_MotionWarping.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/Blueprint.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "LevelEditorViewport.h"
#include "Misc/DataValidation.h"
#include "Misc/PackageName.h"
#include "Misc/ScopedSlowTask.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "RootMotionModifier.h"
#include "ScopedTransaction.h"

#include "ACFAbilitySet.h"
#include "ACFAITypes.h"
#include "ACFGameplayAbility.h"
#include "ACMCollisionManagerComponent.h"
#include "ACMTypes.h"
#include "Actors/ACFCharacter.h"
#include "Animation/ACFActivateDamageNotifyState.h"
#include "AQSQuestTargetComponent.h"
#include "Components/ACFGroupAIComponent.h"
#include "Components/ACFRagdollComponent.h"
#include "Components/ACFStorageComponent.h"
#include "Components/ACFTeamComponent.h"
#include "Creator/PangeaBalanceSheet.h"
#include "Creator/PangeaContentCheck.h"
#include "Creator/PangeaContentRemover.h"
#include "Creator/PangeaCreatorHelpers.h"
#include "Creator/PangeaCreatorRequests.h"
#include "Creator/PangeaCreatorRules.h"
#include "Creator/PangeaCreatureBuilder.h"
#include "Creator/PangeaTemplateBuilder.h"
#include "Data/ACFCharacterDataAsset.h"
#include "Data/ACFCharacterFragment.h"
#include "Data/ACFCharacterInitializerComponent.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Groups/ACFAIGroupSpawner.h"
#include "Items/ACFItem.h"

#define LOCTEXT_NAMESPACE "PangeaCreator"

namespace PangeaCreatorLibraryHelpers
{
/** Creatures of a group start this far from the spawner, at least. */
static constexpr float GroupSpacing = 200.0f;

/** Longest distance at which Place In Level finds the ground. */
static constexpr double ViewRange = 100000.0;

/** Damage traces run between bones or sockets. */
static bool IsAttachPoint(const USkeletalMesh& Body, const FName Name)
{
	return Body.GetRefSkeleton().FindBoneIndex(Name) != INDEX_NONE || Body.FindSocket(Name) != nullptr;
}

/** Physics asset of the body the request describes. A creature Blueprint may replace the one of the mesh. */
static const UPhysicsAsset* FindPhysics(const UPangeaCreatureDefinition* const Definition, const USkeletalMesh& Body)
{
	const AACFCharacter* const Defaults = PangeaCreatorHelpers::GetCreatureDefaults(Definition);
	const UPhysicsAsset* const Override = Defaults != nullptr ? Defaults->GetMesh()->PhysicsAssetOverride.Get() : nullptr;
	return Override != nullptr && PangeaCreatorHelpers::GetMesh(Definition) == &Body ? Override : Body.GetPhysicsAsset();
}

static void ReviewClips(const UPangeaNewCreature& Request, TArray<FText>& OutProblems, TArray<FText>& OutHints)
{
	using namespace PangeaCreatorHelpers;

	if (Request.Idle == nullptr || Request.Walk == nullptr)
	{
		AddText(OutProblems, TEXT("This body has another skeleton than the template, so it needs at least an idle and a walk animation."));
	}

	for (const UAnimSequence* const Clip : { Request.Idle, Request.Walk, Request.Run, Request.Attack, Request.Hit, Request.Death })
	{
		if (Clip != nullptr && Clip->GetSkeleton() != Request.Mesh->GetSkeleton())
		{
			AddText(OutProblems, FString::Printf(TEXT("%s belongs to another skeleton."), *Clip->GetName()));
		}
	}

	if (Request.Attack == nullptr)
	{
		AddText(OutHints, TEXT("Without an attack animation it cannot fight back."));
	}
	else if (Request.AttackHitTime >= Request.Attack->GetPlayLength())
	{
		AddText(OutProblems, TEXT("The bite lands after the end of the attack animation. Lower Attack Hit Time."));
	}
	else
	{
		AddText(OutHints, TEXT("Open the new attack montage once and check that the bite lands inside the damage window."));
	}

	if (Request.Run == nullptr)
	{
		AddText(OutHints, TEXT("Without a run animation it walks faster instead."));
	}

	if (Request.Hit == nullptr)
	{
		AddText(OutHints, TEXT("Without a hit animation it does not flinch."));
	}

	AddText(OutHints, TEXT("Watch its feet in the game. If they slide, change the rate of the samples in its blend space."));
}

/** Errors in the attack: without these notifies a bite does no damage or misses. */
static void CheckAttack(const UAnimMontage& Attack, TArray<FText>& OutErrors, TArray<FText>& OutWarnings)
{
	using namespace PangeaCreatorHelpers;

	bool bDamages = false;
	bool bWarps = false;
	for (const FAnimNotifyEvent& Notify : Attack.Notifies)
	{
		if (UACFActivateDamageNotifyState* const Damage = Cast<UACFActivateDamageNotifyState>(Notify.NotifyStateClass))
		{
			const EDamageActivationType* const Type = PangeaCreatorHelpers::FindValue<EDamageActivationType>(Damage, TEXT("DamageToActivate"));
			bDamages |= Type != nullptr && *Type == EDamageActivationType::EPhysical;
		}

		const UAnimNotifyState_MotionWarping* const Warping = Cast<UAnimNotifyState_MotionWarping>(Notify.NotifyStateClass);
		bWarps |= Warping != nullptr && Warping->RootMotionModifier != nullptr;
	}

	if (!bDamages)
	{
		AddText(OutErrors, FString::Printf(TEXT("%s does no damage: it needs an Activate Damage notify set to Physical Damage."), *Attack.GetName()));
	}

	if (!bWarps)
	{
		AddText(OutWarnings, FString::Printf(TEXT("%s has no motion warping, so the bite may miss."), *Attack.GetName()));
	}
	else if (!Attack.HasRootMotion())
	{
		AddText(OutWarnings, FString::Printf(TEXT("%s has motion warping but no root motion, so the warping does nothing."), *Attack.GetName()));
	}
}

/** Name without the project prefixes, for the World Outliner. */
static FString GetShortName(const UObject& Asset)
{
	FString Name = Asset.GetName();
	for (const TCHAR* const Prefix : { TEXT("BP_Pangea_Node_"), TEXT("BP_Pangea_Item_"), TEXT("BP_FG_Pangea_"), TEXT("BP_Pangea_"), TEXT("DA_Pangea_") })
	{
		if (Name.RemoveFromStart(Prefix))
		{
			break;
		}
	}

	return Name;
}

/** First loaded actor of a class this module does not link, or null. */
static AActor* FindActor(const UWorld& World, const TCHAR* const ClassPath)
{
	UClass* const Class = LoadClass<AActor>(nullptr, ClassPath);
	if (Class == nullptr)
	{
		return nullptr;
	}

	const TActorIterator<AActor> Found(&World, Class);
	return Found ? *Found : nullptr;
}

/** Gives a placed person its look and the tag by which quests and dialogues find it. */
static bool SetUpPerson(AActor& Actor, const UACFCharacterDataAsset& Person, const FString& Name, FString& OutNextStep)
{
	const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(*(TEXT("Character.") + Name), false);
	if (Tag.IsValid())
	{
		UObject* const QuestTarget = Actor.FindComponentByClass<UAQSQuestTargetComponent>();
		UActorComponent* Dialogue = nullptr;
		for (UActorComponent* const Component : Actor.GetComponents())
		{
			Dialogue = Component != nullptr && Component->GetClass()->FindPropertyByName(TEXT("PartecipantTag")) != nullptr ? Component : Dialogue;
		}

		if (!PangeaCreatorHelpers::SetValue<FGameplayTag>(QuestTarget, TEXT("TargetTag"), Tag)
			|| !PangeaCreatorHelpers::SetValue<FGameplayTag>(Dialogue, TEXT("PartecipantTag"), Tag))
		{
			return false;
		}

		OutNextStep = FString::Printf(TEXT("Quests and dialogues find it as %s."), *Tag.ToString());
	}
	else
	{
		OutNextStep = TEXT("Set the tags of its dialogue and quest target components.");
	}

	return PangeaCreatorHelpers::SetValue<TObjectPtr<UACFCharacterDataAsset>>(
		Actor.FindComponentByClass<UACFCharacterInitializerComponent>(), TEXT("CharacterInitDataAsset"), const_cast<UACFCharacterDataAsset*>(&Person));
}

/** Puts the item into a placed pickup. The mesh is set here, because a pickup does not take it from the item when it is placed. */
static bool SetUpPickup(AActor& Actor, UClass* const ItemClass, const int32 Count, FString& OutNextStep)
{
	const UACFItem* const Item = ItemClass != nullptr ? Cast<UACFItem>(ItemClass->GetDefaultObject()) : nullptr;
	const TObjectPtr<UStaticMeshComponent>* const Body = PangeaCreatorHelpers::FindValue<TObjectPtr<UStaticMeshComponent>>(&Actor, TEXT("ObjectMesh"));
	if (Item == nullptr || Body == nullptr || *Body == nullptr)
	{
		return false;
	}

	UStaticMesh* const Mesh = Item->GetItemInfo().WorldMesh.LoadSynchronous();
	(*Body)->SetStaticMesh(Mesh);
	OutNextStep = Mesh != nullptr ? TEXT("") : TEXT("The item has no World Mesh: pick a mesh on the placed pickup, or nobody sees it.");
	return PangeaCreatorHelpers::SetValue<TArray<FBaseItem>>(
			   Actor.FindComponentByClass<UACFStorageComponent>(), TEXT("Items"), { FBaseItem(TSubclassOf<UACFItem>(ItemClass), Count) })
		&& PangeaCreatorHelpers::SetValue<bool>(&Actor, TEXT("bUseWorldMeshFromFirstItem"), false);
}

/** Turns a freshly placed spawner into a group of the requested creatures. */
static bool SetUpGroup(AActor& Actor, const UPangeaCreatureDefinition& Creature, const UPangeaPlacement& Request)
{
	AACFAIGroupSpawner* const Spawner = Cast<AACFAIGroupSpawner>(&Actor);
	UACFGroupAIComponent* const Group = Spawner != nullptr ? Spawner->GetAIGroupComponent() : nullptr;
	const TSoftClassPtr<AACFCharacter> CreatureClass(Creature.CreatureClass.ToSoftObjectPath());
	if (Group == nullptr || CreatureClass.LoadSynchronous() == nullptr)
	{
		return false;
	}

	// The list of the Blueprint names other creatures, so it is replaced and not extended.
	TArray<FAISpawnInfo> Members;
	const float Radius = FMath::Max(GroupSpacing, Creature.CapsuleRadius * 1.5f * Request.Count / UE_PI);
	for (int32 Index = 0; Index < Request.Count; ++Index)
	{
		FAISpawnInfo& Member = Members.AddDefaulted_GetRef();
		Member.AIClassBP = CreatureClass;
		Member.AIConfig = const_cast<UPangeaCreatureDefinition*>(&Creature);
		Member.AILevel = Request.Level;
		const FRotator Direction(0.0, 360.0 * Index / Request.Count, 0.0);
		Member.SpawnTransform = FTransform(Direction, Direction.RotateVector(FVector(Radius, 0.0, 0.0)));
	}

	Group->Modify();
	Group->ReplaceAIToSpawn(Members);

	// Each creature keeps the team of its own definition; the spawner only needs it to alert the others.
	UActorComponent* const Team = Spawner->FindComponentByClass<UACFTeamComponent>();
	return PangeaCreatorHelpers::SetValue<bool>(Group, TEXT("bOverrideAgentTeam"), false)
		&& PangeaCreatorHelpers::SetValue<bool>(Spawner, TEXT("bSpawnOnBeginPlay"), true)
		&& PangeaCreatorHelpers::SetValue<FGameplayTag>(Team, TEXT("CurrentTeam"), Creature.Team);
}
} // namespace PangeaCreatorLibraryHelpers

// ------------------------------------------------------------
// ----------------------- NEW CREATURE -----------------------
// ------------------------------------------------------------

void UPangeaCreatorLibrary::ReviewNewCreature(const UPangeaNewCreature* const Request, TArray<FText>& OutProblems, TArray<FText>& OutHints)
{
	using namespace PangeaCreatorLibraryHelpers;
	using namespace PangeaCreatorHelpers;

	OutProblems.Reset();
	OutHints.Reset();
	if (Request == nullptr)
	{
		AddText(OutProblems, TEXT("Nothing to make."));
		return;
	}

	ReviewNaming(Request->Name, Request->Folder.Path, false, OutProblems);

	const UPangeaCreatureDefinition* const Template = Request->Template;
	if (Template == nullptr)
	{
		AddText(OutProblems, TEXT("Pick a creature to start from."));
		return;
	}

	const USkeletalMesh* const Body = Request->GetBody();
	if (PangeaCreatorHelpers::GetCreatureDefaults(Template) == nullptr || PangeaCreatorHelpers::GetMesh(Template) == nullptr || Body == nullptr
		|| Body->GetSkeleton() == nullptr || Template->DefaultAbilitySet == nullptr || Template->CharacterRow.DataTable == nullptr)
	{
		AddText(OutProblems, TEXT("The template or the body is incomplete. A template needs a Blueprint, a mesh, an ability set and an attribute row."));
		return;
	}

	if (!Request->Name.IsEmpty())
	{
		TArray<FAssetData> Creatures;
		IAssetRegistry::GetChecked().GetAssetsByClass(UPangeaCreatureDefinition::StaticClass()->GetClassPathName(), Creatures);
		const bool bSpeciesExists = Creatures.ContainsByPredicate([Request](const FAssetData& Asset)
		{
			const UPangeaCreatureDefinition* const Creature = Cast<UPangeaCreatureDefinition>(Asset.GetAsset());
			return Creature != nullptr && Creature->SpeciesId == *Request->Name;
		});
		if (bSpeciesExists || AssetNameExists(TEXT("BP_Pangea_") + Request->Name) || AssetNameExists(TEXT("CD_Pangea_") + Request->Name)
			|| IAssetRegistry::GetChecked().HasAssets(*(Request->Folder.Path / Request->Name), true)
			|| Template->CharacterRow.DataTable->FindRowUnchecked(*Request->Name) != nullptr)
		{
			AddText(OutProblems, FString::Printf(TEXT("%s exists already. Pick another name."), *Request->Name));
		}
	}

	if (Request->CapsuleRadius <= 0.0f || Request->CapsuleHalfHeight < Request->CapsuleRadius)
	{
		AddText(OutProblems, TEXT("The capsule must be at least as high as it is wide."));
	}

	if (Request->Materials.Num() != Body->GetMaterials().Num())
	{
		AddText(OutProblems, TEXT("The materials do not match the body. Pick the body again."));
	}

	if (!IsAttachPoint(*Body, Request->HeadBone) || !IsAttachPoint(*Body, Request->MouthBone))
	{
		AddText(OutProblems, TEXT("Pick the head and mouth bones on the Body page."));
	}

	const UPhysicsAsset* const Physics = FindPhysics(Template, *Body);
	const bool bFalls = Request->bNewRig ? Request->Death == nullptr : true;
	if (Physics == nullptr || Physics->FindBodyIndex(Request->BodyBone) == INDEX_NONE)
	{
		AddText(bFalls ? OutProblems : OutHints,
			TEXT(
				"The physics asset of the body has no shape for the Body Bone, so a dead creature cannot fall down properly. Pick another bone or add the shape."));
	}

	if (AreTagsLocked() || IsLocked(Template->CharacterRow.DataTable->GetPackage()->GetName())
		|| IsLocked(FPackageName::ObjectPathToPackageName(FString(PangeaCreatorHelpers::LogBlueprintPath))))
	{
		AddText(OutProblems, TEXT("The attribute table, the creature log or DefaultGameplayTags.ini is write-protected."));
	}

	if (Request->bNewRig)
	{
		if (Request->Mesh != nullptr)
		{
			ReviewClips(*Request, OutProblems, OutHints);
		}
	}
	else
	{
		AddText(OutHints, FString::Printf(TEXT("It shares animations and abilities with %s: changing those changes both."), *Template->SpeciesId.ToString()));
	}

	if (Request->bCanBeTamed)
	{
		AddText(OutHints, TEXT("Check the food it wants in the Taming fragment of its definition."));
	}

	if (Request->bCanBeTamed && Request->bCanBeRidden)
	{
		AddText(OutHints, TEXT("Move the mount point in its Blueprint to where the rider sits."));
	}

	if (Request->LogDescription.IsEmpty())
	{
		AddText(OutHints, TEXT("The creature log shows no text yet. You can write it later in the Creature Log fragment."));
	}
}

UPangeaCreatureDefinition* UPangeaCreatorLibrary::CreateCreature(const UPangeaNewCreature* const Request, TArray<FText>& OutMessages)
{
	TArray<FText> Hints;
	ReviewNewCreature(Request, OutMessages, Hints);
	if (!OutMessages.IsEmpty())
	{
		return nullptr;
	}

	FScopedSlowTask Task(0.0f, LOCTEXT("Creating", "Making the creature..."));
	Task.MakeDialog();

	UPangeaCreatureDefinition* const Creature = FPangeaCreatureBuilder(*Request, OutMessages).Build();
	if (Creature != nullptr)
	{
		// Reads everything back, so a setting that got lost on the way does not stay unnoticed.
		TArray<FText> Errors;
		TArray<FText> Warnings;
		CheckCreature(Creature, Errors, Warnings);
		OutMessages.Append(Errors);
		OutMessages.Append(Warnings);
		OutMessages.Append(Hints);
	}

	return Creature;
}

// ------------------------------------------------------------
// ----------------------- OTHER ASSETS -----------------------
// ------------------------------------------------------------

UObject* UPangeaCreatorLibrary::CreateFromTemplate(const UPangeaNewFromTemplate* const Request, TArray<FText>& OutMessages)
{
	OutMessages.Reset();
	if (Request == nullptr || GEditor == nullptr || GEditor->PlayWorld != nullptr)
	{
		PangeaCreatorHelpers::AddText(OutMessages, TEXT("Stop the running game first."));
		return nullptr;
	}

	FScopedSlowTask Task(0.0f, LOCTEXT("Copying", "Making the assets..."));
	Task.MakeDialog();
	return FPangeaTemplateBuilder(*Request, OutMessages).Build();
}

// ------------------------------------------------------------
// -------------------------- CHECKS --------------------------
// ------------------------------------------------------------

bool UPangeaCreatorLibrary::CheckCreature(const UPangeaCreatureDefinition* const Definition, TArray<FText>& OutErrors, TArray<FText>& OutWarnings)
{
	using namespace PangeaCreatorLibraryHelpers;
	using namespace PangeaCreatorHelpers;

	OutErrors.Reset();
	OutWarnings.Reset();
	if (Definition == nullptr)
	{
		AddText(OutErrors, TEXT("No creature."));
		return false;
	}

	FDataValidationContext Context;
	Definition->IsDataValid(Context);
	Context.SplitIssues(OutWarnings, OutErrors);

	AACFCharacter* const Defaults = GetCreatureDefaults(Definition);
	const USkeletalMesh* const Body = GetMesh(Definition);
	if (Defaults == nullptr || Body == nullptr)
	{
		AddText(OutErrors, TEXT("It has no creature Blueprint or no mesh."));
		return false;
	}

	const UAnimBlueprintGeneratedClass* const Animation = Cast<UAnimBlueprintGeneratedClass>(Definition->MeshComponents[0].AnimInstance.Get());
	if (Animation == nullptr)
	{
		AddText(OutErrors, TEXT("It has no animation Blueprint."));
	}
	else if (Animation->TargetSkeleton != Body->GetSkeleton())
	{
		AddText(OutErrors, TEXT("Its animation Blueprint is made for another skeleton."));
	}

	const EDeathType* const DeathType = FindValue<EDeathType>(Defaults, TEXT("DeathType"));
	const bool bFalls = DeathType != nullptr && *DeathType == EDeathType::EGoRagdoll;
	const FName* const Pelvis = FindValue<FName>(Defaults->FindComponentByClass<UACFRagdollComponent>(), TEXT("PelvisBone"));
	const UPhysicsAsset* const Physics = FindPhysics(Definition, *Body);
	if (Pelvis == nullptr || Physics == nullptr || Physics->FindBodyIndex(*Pelvis) == INDEX_NONE)
	{
		AddText(bFalls ? OutErrors : OutWarnings,
			FString::Printf(TEXT("Its physics asset has no shape for the ragdoll bone %s."), Pelvis != nullptr ? *Pelvis->ToString() : TEXT("(none)")));
	}

	const UACMCollisionManagerComponent* const Collisions = Defaults->FindComponentByClass<UACMCollisionManagerComponent>();
	const TMap<FName, FTraceInfo> Traces = Collisions != nullptr ? Collisions->GetDamageTraces() : TMap<FName, FTraceInfo>();
	if (Traces.IsEmpty())
	{
		AddText(OutWarnings, TEXT("Its Blueprint has no damage trace, so a bite cannot hit."));
	}

	for (const TPair<FName, FTraceInfo>& Trace : Traces)
	{
		for (const FName Point : { Trace.Value.StartSocket, Trace.Value.EndSocket })
		{
			if (!IsAttachPoint(*Body, Point))
			{
				AddText(OutErrors,
					FString::Printf(TEXT("The damage trace %s uses %s, which is not a bone of the body."), *Trace.Key.ToString(), *Point.ToString()));
			}
		}
	}

	bool bHasDeath = false;
	bool bHasAttack = false;
	if (Definition->DefaultAbilitySet != nullptr)
	{
		for (const FActionAbilityConfig& Ability : Definition->DefaultAbilitySet->ActionAbilities)
		{
			const FString Tag = Ability.TriggeringTag.ToString();
			const UAnimMontage* const Montage = Ability.Action != nullptr ? Ability.Action->GetAnimMontage() : nullptr;
			bHasDeath |= Tag == TEXT("Actions.Death");
			if (Montage != nullptr && Montage->GetSkeleton() != Body->GetSkeleton())
			{
				AddText(OutErrors, FString::Printf(TEXT("%s is made for another skeleton."), *Montage->GetName()));
			}

			if (Tag == TEXT("Actions.Attack") && Montage != nullptr)
			{
				bHasAttack = true;
				CheckAttack(*Montage, OutErrors, OutWarnings);
			}
		}
	}

	if (!bHasAttack)
	{
		AddText(OutWarnings, TEXT("It has no attack."));
	}

	if (DeathType != nullptr && *DeathType == EDeathType::EDeathAction && !bHasDeath)
	{
		AddText(OutErrors, TEXT("Its Blueprint waits for a death action, but the ability set has no Actions.Death."));
	}

	const TArray<TObjectPtr<UPangeaCreatureDefinition>>* const Species = FindLogSpecies();
	if (FindFragment(Definition, LogFragment) != nullptr && Species != nullptr && !Species->Contains(Definition))
	{
		AddText(OutWarnings, TEXT("It has a creature log text, but is not in the list Species of BPC_Pangea_CreatureLog, so the player cannot identify it."));
	}

	return OutErrors.IsEmpty();
}

void UPangeaCreatorLibrary::CheckAllContent(TArray<FText>& OutErrors, TArray<FText>& OutWarnings)
{
	OutErrors.Reset();
	OutWarnings.Reset();
	FPangeaContentCheck Check;
	for (const FPangeaFinding& Finding : Check.Run())
	{
		const AActor* const Actor = Cast<AActor>(Finding.Subject.Get());
		const FString Name = Actor != nullptr ? Actor->GetActorLabel() : GetNameSafe(Finding.Subject.Get());
		PangeaCreatorHelpers::AddText(
			Finding.Severity == EMessageSeverity::Error ? OutErrors : OutWarnings, Finding.Subject.IsValid() ? Name + TEXT(": ") + Finding.Text : Finding.Text);
	}
}

// ------------------------------------------------------------
// -------------------------- REMOVAL -------------------------
// ------------------------------------------------------------

void UPangeaCreatorLibrary::ReviewRemoval(const FSoftObjectPath& Asset, TArray<FText>& OutParts, TArray<FText>& OutProblems)
{
	const FPangeaContentRemover Remover(Asset.TryLoad());
	OutParts = Remover.Describe();
	OutProblems = Remover.GetProblems();
}

bool UPangeaCreatorLibrary::RemoveContent(const FSoftObjectPath& Asset, TArray<FText>& OutMessages)
{
	return FPangeaContentRemover(Asset.TryLoad()).Remove(OutMessages);
}

// ------------------------------------------------------------
// -------------------------- BALANCE -------------------------
// ------------------------------------------------------------

bool UPangeaCreatorLibrary::GetBalance(const UPangeaCreatureDefinition* const Creature, const FName Column, float& OutValue)
{
	const FPangeaBalanceColumn* const Found = PangeaBalanceSheet::FindColumn(Column);
	const TOptional<float> Value = Creature != nullptr && Found != nullptr ? PangeaBalanceSheet::Get(*Creature, *Found) : TOptional<float>();
	OutValue = Value.Get(0.0f);
	return Value.IsSet();
}

bool UPangeaCreatorLibrary::SetBalance(UPangeaCreatureDefinition* const Creature, const FName Column, const float Value, FText& OutMessage)
{
	const FPangeaBalanceColumn* const Found = PangeaBalanceSheet::FindColumn(Column);
	if (Creature == nullptr || Found == nullptr)
	{
		OutMessage = LOCTEXT("NoBalance", "Pick a creature and a column of the balance table.");
		return false;
	}

	return PangeaBalanceSheet::Set(*Creature, *Found, Value, OutMessage) != nullptr;
}

// ------------------------------------------------------------
// ------------------------- PLACEMENT ------------------------
// ------------------------------------------------------------

AActor* UPangeaCreatorLibrary::Place(const UPangeaPlacement* const Request, const FVector& Ground, FText& OutMessage)
{
	using namespace PangeaCreatorLibraryHelpers;

	OutMessage = FText::GetEmpty();
	UWorld* const World = GEditor != nullptr ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (Request == nullptr || World == nullptr || GEditor->PlayWorld != nullptr)
	{
		OutMessage = LOCTEXT("PlaceStopGame", "Stop the running game first.");
		return nullptr;
	}

	const FPangeaPlaceRule& Rule = PangeaCreatorRules::Get(Request->Kind);
	UObject* const Asset = Request->Asset != nullptr ? Request->Asset.Get() : Rule.Asset.FindOnlyAsset();
	if (Rule.Asset.Class != nullptr && (Asset == nullptr || !Rule.Asset.Accepts(FAssetData(Asset))))
	{
		OutMessage = LOCTEXT("PlaceNothing", "Pick what to place first.");
		return nullptr;
	}

	// How far the middle of the actor is above the ground, and its name.
	const UPangeaCreatureDefinition* const Creature = Cast<UPangeaCreatureDefinition>(Asset);
	const UACFCharacterDataAsset* const Person = Cast<UACFCharacterDataAsset>(Asset);
	const UBlueprint* const Blueprint = Cast<UBlueprint>(Asset);
	UClass* Class = Rule.ActorClass != nullptr ? LoadClass<AActor>(nullptr, Rule.ActorClass) : nullptr;
	double Height = 0.0;
	FString Label = Asset != nullptr ? GetShortName(*Asset) : FString(TEXT("SearchArea"));
	if (Request->Kind == EPangeaPlaceKind::Creature)
	{
		Class = Creature->CreatureClass.LoadSynchronous();
		Height = Creature->CapsuleHalfHeight + 2.0;
		Label = Creature->SpeciesId.ToString() + TEXT("_Wild");
	}
	else if (Request->Kind == EPangeaPlaceKind::CreatureGroup)
	{
		Label = Creature->SpeciesId.ToString() + TEXT("Spawner");
	}
	else if (Request->Kind == EPangeaPlaceKind::Villager)
	{
		Height = Person->CapsuleHalfHeight + 2.0;
	}
	else if (Request->Kind == EPangeaPlaceKind::ResourceArea)
	{
		Label = TEXT("Gathering_") + Label;
	}
	else if (Request->Kind == EPangeaPlaceKind::ItemPickup)
	{
		Label += TEXT("Pickup");
	}

	if (Rule.ActorClass == nullptr && Blueprint != nullptr)
	{
		Class = Blueprint->GeneratedClass;
	}

	AActor* const Village = Request->Kind == EPangeaPlaceKind::Facility ? FindActor(*World, TEXT("/Script/PangeaBaseUpgradeSystem.VillageBase")) : nullptr;
	if (Request->Kind == EPangeaPlaceKind::Facility && Village == nullptr)
	{
		OutMessage = LOCTEXT("PlaceNoVillage", "This level has no loaded village. Place BP_Village first: it switches its facilities on.");
		return nullptr;
	}

	if (Class == nullptr)
	{
		OutMessage = LOCTEXT("PlaceNoClass", "It has no Blueprint that can be placed.");
		return nullptr;
	}

	FScopedTransaction Transaction(LOCTEXT("PlaceTransaction", "Place Pangea Actor"));
	AActor* const Actor = GEditor->AddActor(World->GetCurrentLevel(), Class, FTransform(Ground + FVector(0.0, 0.0, Height)));
	if (Actor == nullptr)
	{
		Transaction.Cancel();
		OutMessage = LOCTEXT("PlaceFailed", "The Editor refused to place it here.");
		return nullptr;
	}

	Actor->Modify();
	FString NextStep = Rule.NextStep;
	bool bSetUp = true;
	if (Request->Kind == EPangeaPlaceKind::Creature)
	{
		// Several definitions can share one Blueprint, for example the calm and the raiding Doro.
		bSetUp = PangeaCreatorHelpers::SetValue<TObjectPtr<UPangeaCreatureDefinition>>(
			Actor, TEXT("CreatureDefinition"), const_cast<UPangeaCreatureDefinition*>(Creature));
	}
	else if (Request->Kind == EPangeaPlaceKind::CreatureGroup)
	{
		bSetUp = SetUpGroup(*Actor, *Creature, *Request);
	}
	else if (Request->Kind == EPangeaPlaceKind::ResourceArea)
	{
		bSetUp = PangeaCreatorHelpers::SetValue<TArray<TSubclassOf<AActor>>>(Actor, TEXT("NodeClasses"), { TSubclassOf<AActor>(Blueprint->GeneratedClass) })
			&& PangeaCreatorHelpers::SetValue<int32>(Actor, TEXT("NodeCount"), Request->Count);
	}
	else if (Request->Kind == EPangeaPlaceKind::Villager)
	{
		bSetUp = SetUpPerson(*Actor, *Person, Label, NextStep);
	}
	else if (Request->Kind == EPangeaPlaceKind::ItemPickup)
	{
		bSetUp = SetUpPickup(*Actor, Blueprint->GeneratedClass.Get(), Request->Count, NextStep);
	}
	else if (Request->Kind == EPangeaPlaceKind::MiningSite)
	{
		AActor* const Stockpile = FindActor(*World, TEXT("/Script/GF_PangeaMiningSystemRuntime.MiningSettlementStockpileActor"));
		bSetUp = PangeaCreatorHelpers::SetValue<TObjectPtr<AActor>>(Actor, TEXT("SettlementResourceActor"), Stockpile);
		NextStep = Stockpile != nullptr ? TEXT("It delivers to ") + Stockpile->GetActorLabel() + TEXT(".")
										: TEXT("The level has no stockpile. Place one and pick it in Settlement Resource Actor.");
	}
	else if (Village != nullptr)
	{
		bSetUp = Actor->AttachToActor(Village, FAttachmentTransformRules::KeepWorldTransform);
	}

	if (!bSetUp)
	{
		World->EditorDestroyActor(Actor, true);
		Transaction.Cancel();
		OutMessage = LOCTEXT("PlaceSetUpFailed", "It could not be set up. Run the test Pangea.Editor.Creator: something was renamed.");
		return nullptr;
	}

	FActorLabelUtilities::SetActorLabelUnique(Actor, Label);
	Actor->SetFolderPath(Rule.Folder);
	Actor->PostEditChange();
	Actor->MarkPackageDirty();
	OutMessage = FText::Format(LOCTEXT("Placed", "Placed {0} in the folder {1}. {2}Save the level to keep it."),
		FText::FromString(Actor->GetActorLabel()),
		FText::FromString(Rule.Folder),
		FText::FromString(NextStep.IsEmpty() ? NextStep : NextStep + TEXT(" ")));
	return Actor;
}

bool UPangeaCreatorLibrary::FindGroundInView(FVector& OutGround)
{
	const FLevelEditorViewportClient* const View = GCurrentLevelEditingViewportClient;
	const UWorld* const World = View != nullptr ? View->GetWorld() : nullptr;
	if (World == nullptr)
	{
		return false;
	}

	const FVector Eye = View->GetViewLocation();
	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByObjectType(
		Hit, Eye, Eye + View->GetViewRotation().Vector() * PangeaCreatorLibraryHelpers::ViewRange, FCollisionObjectQueryParams(ECC_WorldStatic));
	OutGround = Hit.ImpactPoint;
	return bHit;
}

#undef LOCTEXT_NAMESPACE
