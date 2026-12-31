#include "Creator/PangeaCreatureBuilder.h"

#include "Animation/AnimBlueprint.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "Animation/Skeleton.h"
#include "AnimNotifyState_MotionWarping.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "BlendSpaceController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EditorAnimUtils.h"
#include "Engine/Blueprint.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "FileHelpers.h"
#include "GameplayTagsManager.h"
#include "IAssetTools.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "ObjectTools.h"
#include "RootMotionModifier.h"

#include "ACFAbilitySet.h"
#include "ACFGameplayAbility.h"
#include "ACMCollisionManagerComponent.h"
#include "ACMTypes.h"
#include "Actors/ACFCharacter.h"
#include "Animation/ACFActivateDamageNotifyState.h"
#include "Components/ACFAbilitySystemComponent.h"
#include "Components/ACFRagdollComponent.h"
#include "Creator/PangeaCreatorHelpers.h"
#include "Creator/PangeaCreatorRequests.h"
#include "Data/ACFCharacterFragment.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Definitions/PangeaMovementFragment.h"

using namespace PangeaCreatorHelpers;

namespace PangeaCreatureBuilderHelpers
{
/** The mesh hangs this much lower than the capsule on every creature, because a walking capsule floats a little. */
static constexpr float FloorGap = 2.1f;

/** The bite hurts from shortly before the picked moment until shortly after it. */
static constexpr float HitLead = 0.1f;
static constexpr float HitLength = 0.35f;

/** Fastest a walk clip may play when it has to stand in for a run. */
static constexpr float MaxWalkRate = 4.0f;

/** Moves a notify of a copied montage. Links it again too, because the copy still points at the old clip. */
static void MoveNotify(FAnimNotifyEvent& Notify, UAnimMontage& Montage, const float Start, const float Duration)
{
	Notify.Link(&Montage, Start);
	Notify.RefreshTriggerOffset(Montage.CalculateOffsetForNotify(Start));
	if (Notify.NotifyStateClass != nullptr)
	{
		Notify.SetDuration(Duration);
		Notify.EndLink.Link(&Montage, Start + Duration);
		Notify.RefreshEndTriggerOffset(Montage.CalculateOffsetForNotify(Start + Duration));
	}
}

} // namespace PangeaCreatureBuilderHelpers

const TCHAR* const FPangeaCreatureBuilder::LogBlueprintPath = TEXT("/Game/_Game/HuntingSystem/BPC_Pangea_CreatureLog.BPC_Pangea_CreatureLog");

FPangeaCreatureBuilder::FPangeaCreatureBuilder(const UPangeaNewCreature& InRequest, TArray<FText>& InMessages)
	: Request(InRequest)
	, Template(*InRequest.Template)
	, Messages(InMessages)
	, Folder(InRequest.Folder.Path / InRequest.Name)
{
}

FString FPangeaCreatureBuilder::GetLogTag(const FString& SpeciesName)
{
	return TEXT("Pangea.WorldState.Identified.") + SpeciesName;
}

UPangeaCreatureDefinition* FPangeaCreatureBuilder::Build()
{
	// The shared assets come last: until then a failure only has to delete the new ones.
	const bool bAnimated = !Request.bNewRig || (MakeAnimationBlueprint() && MakeAbilities());
	if (bAnimated && MakeBlueprint() && MakeDefinition() && AddSharedData())
	{
		return Definition;
	}

	ObjectTools::ForceDeleteObjects(Created, false);
	Created.Reset();
	return nullptr;
}

// ------------------------------------------------------------
// ------------------------ ANIMATION -------------------------
// ------------------------------------------------------------

bool FPangeaCreatureBuilder::MakeAnimationBlueprint()
{
	UAnimBlueprint* const Original = Cast<UAnimBlueprint>(UBlueprint::GetBlueprintFromClass(Template.MeshComponents[0].AnimInstance));
	if (Original == nullptr)
	{
		return Fail(TEXT("The template has no animation Blueprint in its definition."));
	}

	TArray<UAnimationAsset*> Used;
	EditorAnimUtils::GetAllAnimationSequencesReferredInBlueprint(Original, Used);

	int32 BlendSpaces = 0;
	for (UAnimationAsset* const Asset : Used)
	{
		if (Asset == nullptr || Replacements.Contains(Asset))
		{
			continue;
		}

		if (UBlendSpace* const BlendSpace = Cast<UBlendSpace>(Asset))
		{
			++BlendSpaces;
			if (!MakeBlendSpace(*BlendSpace, BlendSpaces == 1 ? FString() : FString::Printf(TEXT("_%d"), BlendSpaces)))
			{
				return false;
			}
		}
		else if (Asset->IsA<UAnimSequence>())
		{
			Replacements.Add(Asset, FindClipFor(*Asset));
		}
		else
		{
			return Fail(FString::Printf(
				TEXT("The animation Blueprint of the template uses %s, which the wizard cannot copy to another skeleton. Pick another template."),
				*Asset->GetName()));
		}
	}

	UAnimBlueprint* const AnimBlueprint = Copy(*Original, TEXT("ABP_Pangea_") + Request.Name);
	if (AnimBlueprint == nullptr)
	{
		return false;
	}

	AnimBlueprint->TargetSkeleton = Request.Mesh->GetSkeleton();
	AnimBlueprint->SetPreviewMesh(Request.Mesh);
	EditorAnimUtils::ReplaceReferredAnimationsInBlueprint(AnimBlueprint, Replacements);
	FBlueprintEditorUtils::RefreshAllNodes(AnimBlueprint);
	if (!Compile(*AnimBlueprint))
	{
		return Fail(TEXT("The new animation Blueprint does not compile with this skeleton. Pick another template."));
	}

	AnimationClass = AnimBlueprint->GeneratedClass.Get();
	return true;
}

bool FPangeaCreatureBuilder::MakeBlendSpace(UBlendSpace& Original, const FString& Suffix)
{
	UBlendSpace* const BlendSpace = Copy(Original, FString::Printf(TEXT("BS_Pangea_%s_WalkRun%s"), *Request.Name, *Suffix), TEXT("Animations"));
	if (BlendSpace == nullptr)
	{
		return false;
	}

	BlendSpace->SetSkeleton(Request.Mesh->GetSkeleton());
	BlendSpace->SetPreviewMesh(Request.Mesh);

	UBlendSpaceController* const Controller = UBlendSpaceController::Get(BlendSpace);
	const TArray<FBlendSample> Samples = BlendSpace->GetBlendSamples();

	// The walk at its fastest, to work out how fast it must play in place of a missing run.
	const FBlendSample* FastestWalk = nullptr;
	for (const FBlendSample& Sample : Samples)
	{
		if (Sample.Animation != nullptr && FindClipFor(*Sample.Animation) == Request.Walk && !Sample.Animation->GetName().Contains(TEXT("Run"))
			&& (FastestWalk == nullptr || Sample.SampleValue.Y > FastestWalk->SampleValue.Y))
		{
			FastestWalk = &Sample;
		}
	}

	for (int32 Index = 0; Index < Samples.Num(); ++Index)
	{
		FBlendSample Sample = Samples[Index];
		if (Sample.Animation != nullptr)
		{
			const bool bWalkForRun = Request.Run == nullptr && Sample.Animation->GetName().Contains(TEXT("Run"));
			if (bWalkForRun && FastestWalk != nullptr && FastestWalk->SampleValue.Y > 0.0)
			{
				Sample.RateScale = FMath::Min(
					PangeaCreatureBuilderHelpers::MaxWalkRate, FastestWalk->RateScale * static_cast<float>(Sample.SampleValue.Y / FastestWalk->SampleValue.Y));
			}

			Sample.Animation = FindClipFor(*Sample.Animation);
			if (Controller == nullptr || !Controller->UpdateSample(Index, Sample, false))
			{
				return Fail(FString::Printf(TEXT("The blend space does not accept %s."), *GetNameSafe(Sample.Animation)));
			}
		}
	}

	BlendSpace->PostEditChange();
	BlendSpace->MarkPackageDirty();
	Replacements.Add(&Original, BlendSpace);
	return true;
}

UAnimSequence* FPangeaCreatureBuilder::FindClipFor(const UAnimationAsset& Old) const
{
	const FString OldName = Old.GetName();
	if (OldName.Contains(TEXT("Run")))
	{
		return Request.Run != nullptr ? Request.Run : Request.Walk;
	}

	return OldName.Contains(TEXT("Walk")) ? Request.Walk : Request.Idle;
}

UAnimMontage* FPangeaCreatureBuilder::MakeMontage(UAnimMontage& Original, UAnimSequence& Clip, const FString& Role, const float HitTime)
{
	using namespace PangeaCreatureBuilderHelpers;

	UAnimMontage* const Montage = Copy(Original, FString::Printf(TEXT("AM_Pangea_%s_%s"), *Request.Name, *Role), TEXT("Animations"));
	if (Montage == nullptr)
	{
		return nullptr;
	}

	if (Montage->SlotAnimTracks.IsEmpty() || Montage->CompositeSections.IsEmpty())
	{
		Fail(FString::Printf(TEXT("%s is empty and cannot be copied."), *Original.GetName()));
		return nullptr;
	}

	const float OldLength = FMath::Max(Montage->GetPlayLength(), UE_KINDA_SMALL_NUMBER);
	const float Length = Clip.GetPlayLength();

	Montage->SetSkeleton(Request.Mesh->GetSkeleton());
	Montage->SetPreviewMesh(Request.Mesh);

	FAnimSegment Segment;
	Segment.SetAnimReference(&Clip, true);
	Montage->SlotAnimTracks.SetNum(1);
	Montage->SlotAnimTracks[0].AnimTrack.AnimSegments = { Segment };
	Montage->CompositeSections.SetNum(1);
	Montage->CompositeSections[0].NextSectionName = NAME_None;
	Montage->CompositeSections[0].Link(Montage, 0.0f);

	// Sounds and effects keep their distance to the bite, so find the bite of the template first.
	float TimeScale = Length / OldLength;
	if (HitTime >= 0.0f)
	{
		for (const FAnimNotifyEvent& Notify : Montage->Notifies)
		{
			if (Cast<UACFActivateDamageNotifyState>(Notify.NotifyStateClass) != nullptr && Notify.GetTriggerTime() > 0.0f)
			{
				TimeScale = HitTime / Notify.GetTriggerTime();
				break;
			}
		}
	}

	// A shorter montage may drop or move notifies, so put the old ones back before they get their new times.
	const TArray<FAnimNotifyEvent> OldNotifies = Montage->Notifies;
	Montage->SetCompositeLength(Length);
	Montage->Notifies = OldNotifies;

	bool bHasWarp = false;
	for (FAnimNotifyEvent& Notify : Montage->Notifies)
	{
		float Start = FMath::Clamp(Notify.GetTriggerTime() * TimeScale, 0.0f, Length);
		float End = FMath::Clamp(Start + Notify.GetDuration() * TimeScale, Start, Length);
		if (HitTime >= 0.0f)
		{
			if (Cast<UACFActivateDamageNotifyState>(Notify.NotifyStateClass) != nullptr)
			{
				Start = FMath::Max(0.0f, HitTime - HitLead);
				End = FMath::Min(Length, Start + HitLength);
			}
			else if (const UAnimNotifyState_MotionWarping* const Warping = Cast<UAnimNotifyState_MotionWarping>(Notify.NotifyStateClass))
			{
				Start = 0.0f;
				End = HitTime;
				if (URootMotionModifier_Warp* const Warp = Cast<URootMotionModifier_Warp>(Warping->RootMotionModifier))
				{
					// The rigs roll their root bone. The target point needs the same roll, otherwise the creature shakes while it bites.
					const FQuat Root = Request.Mesh->GetRefSkeleton().GetRefBonePose()[0].GetRotation();
					Warp->WarpPointAnimProvider = EWarpPointAnimProvider::Static;
					Warp->WarpPointAnimTransform = FTransform(Root, Root.RotateVector(FVector(0.0, Request.AttackReach, 0.0)));
					bHasWarp = true;
				}
			}
		}

		MoveNotify(Notify, *Montage, Start, End - Start);
	}

	if (HitTime >= 0.0f && !bHasWarp)
	{
		Messages.Add(FText::FromString(TEXT(
			"The attack of the template has no motion warping, so the new creature may bite beside its target. See Set up a new creature in the documentation.")));
	}

	Montage->UpdateLinkableElements();
	Montage->RefreshCacheData();
	Montage->PostEditChange();
	Montage->MarkPackageDirty();
	return Montage;
}

// ------------------------------------------------------------
// ------------------------ ABILITIES -------------------------
// ------------------------------------------------------------

bool FPangeaCreatureBuilder::MakeAbilities()
{
	Abilities = Copy(*Template.DefaultAbilitySet, FString::Printf(TEXT("DA_Pangea_%s_AS"), *Request.Name));
	if (Abilities == nullptr)
	{
		return false;
	}

	UAnimSequence* Attack = Request.Attack;
	if (Attack != nullptr && !Attack->bEnableRootMotion)
	{
		// Motion warping moves the creature with its root motion only. The clip itself may be in use elsewhere.
		Attack = Copy(*Attack, FString::Printf(TEXT("AS_Pangea_%s_Attack"), *Request.Name), TEXT("Animations"));
		if (Attack == nullptr)
		{
			return false;
		}

		Attack->bEnableRootMotion = true;
		Attack->PostEditChange();
		Attack->MarkPackageDirty();
	}

	if (!SetAbility(TEXT("Actions.Attack"), Attack, TEXT("Attack"), Request.AttackHitTime) || !SetAbility(TEXT("Actions.Hit"), Request.Hit, TEXT("Hit"), -1.0f)
		|| !SetAbility(TEXT("Actions.Death"), Request.Death, TEXT("Death"), -1.0f))
	{
		return false;
	}

	// What is left plays animations of the template.
	const USkeleton* const Skeleton = Request.Mesh->GetSkeleton();
	for (int32 Index = Abilities->ActionAbilities.Num() - 1; Index >= 0; --Index)
	{
		const FActionAbilityConfig& Ability = Abilities->ActionAbilities[Index];
		const UAnimMontage* const Montage = Ability.Action != nullptr ? Ability.Action->GetAnimMontage() : nullptr;
		if (Montage != nullptr && Montage->GetSkeleton() != Skeleton)
		{
			Messages.Add(FText::FromString(
				FString::Printf(TEXT("%s was left out, because it plays an animation of the template. Add it to the ability set with a new montage."),
					*Ability.TriggeringTag.ToString())));
			Abilities->ActionAbilities.RemoveAt(Index);
		}
	}

	Abilities->MarkPackageDirty();
	return true;
}

bool FPangeaCreatureBuilder::SetAbility(const TCHAR* const TagName, UAnimSequence* const Clip, const FString& Role, const float HitTime)
{
	const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TagName, false);
	if (Clip == nullptr)
	{
		Abilities->ActionAbilities.RemoveAll([&Tag](const FActionAbilityConfig& Ability) { return Ability.TriggeringTag == Tag; });
		return true;
	}

	const FActionAbilityConfig* const Source = FindAbility(Tag);
	if (Source == nullptr)
	{
		return Fail(FString::Printf(TEXT("No creature has a montage for %s to copy."), TagName));
	}

	UAnimMontage* const Montage = MakeMontage(*Source->Action->GetAnimMontage(), *Clip, Role, HitTime);
	if (Montage == nullptr)
	{
		return false;
	}

	FActionAbilityConfig* Ability =
		Abilities->ActionAbilities.FindByPredicate([&Tag](const FActionAbilityConfig& Entry) { return Entry.TriggeringTag == Tag; });
	if (Ability == nullptr || Ability->Action == nullptr)
	{
		Abilities->ActionAbilities.RemoveAll([&Tag](const FActionAbilityConfig& Entry) { return Entry.TriggeringTag == Tag; });
		Ability = &Abilities->ActionAbilities.Add_GetRef(*Source);
		Ability->Action = DuplicateObject<UACFGameplayAbility>(Source->Action, Abilities);
	}

	Ability->Action->SetAnimMontage(Montage);
	return true;
}

const FActionAbilityConfig* FPangeaCreatureBuilder::FindAbility(const FGameplayTag& Tag) const
{
	const auto FindIn = [&Tag](const UPangeaCreatureDefinition* const Creature) -> const FActionAbilityConfig*
	{
		if (Creature == nullptr || Creature->DefaultAbilitySet == nullptr)
		{
			return nullptr;
		}

		return Creature->DefaultAbilitySet->ActionAbilities.FindByPredicate([&Tag](const FActionAbilityConfig& Ability)
		{ return Ability.TriggeringTag == Tag && Ability.Action != nullptr && Ability.Action->GetAnimMontage() != nullptr; });
	};

	if (const FActionAbilityConfig* const Own = FindIn(&Template))
	{
		return Own;
	}

	TArray<FAssetData> Creatures;
	IAssetRegistry::GetChecked().GetAssetsByClass(UPangeaCreatureDefinition::StaticClass()->GetClassPathName(), Creatures);
	for (const FAssetData& Creature : Creatures)
	{
		if (const FActionAbilityConfig* const Other = FindIn(Cast<UPangeaCreatureDefinition>(Creature.GetAsset())))
		{
			return Other;
		}
	}

	return nullptr;
}

// ------------------------------------------------------------
// ----------------- BLUEPRINT AND DEFINITION -----------------
// ------------------------------------------------------------

bool FPangeaCreatureBuilder::MakeBlueprint()
{
	UBlueprint* const Original = UBlueprint::GetBlueprintFromClass(Template.CreatureClass.LoadSynchronous());
	Blueprint = Original != nullptr ? Copy(*Original, TEXT("BP_Pangea_") + Request.Name) : nullptr;
	Definition = Blueprint != nullptr ? Copy(Template, TEXT("CD_Pangea_") + Request.Name) : nullptr;
	if (Definition == nullptr)
	{
		return Fail(TEXT("The Blueprint of the template could not be copied."));
	}

	AACFCharacter* const Defaults = Cast<AACFCharacter>(Blueprint->GeneratedClass->GetDefaultObject());
	if (Defaults == nullptr)
	{
		return Fail(TEXT("The Blueprint of the template is not an ACF character."));
	}

	Defaults->Modify();
	bool bSet = SetValue<TObjectPtr<UPangeaCreatureDefinition>>(Defaults, TEXT("CreatureDefinition"), Definition);
	bSet &= SetValue<FText>(Defaults, TEXT("CharacterName"), Request.DisplayName.IsEmpty() ? FText::FromString(Request.Name) : Request.DisplayName);
	SetValue<TObjectPtr<UTexture2D>>(Defaults, TEXT("CharacterPortrait"), nullptr);

	USkeletalMesh& Body = *Request.GetBody();
	USkeletalMeshComponent* const Mesh = Defaults->GetMesh();
	Mesh->SetRelativeLocation(FVector(0.0, 0.0, -Request.CapsuleHalfHeight - PangeaCreatureBuilderHelpers::FloorGap));
	Mesh->EmptyOverrideMaterials();
	if (&Body != GetMesh(&Template))
	{
		Mesh->SetSkeletalMeshAsset(&Body);
		Mesh->SetRelativeScale3D(FVector::OneVector);
		Mesh->PhysicsAssetOverride = nullptr;
	}

	for (int32 Slot = 0; Slot < Request.Materials.Num(); ++Slot)
	{
		if (Request.Materials[Slot].Material != Body.GetMaterials()[Slot].MaterialInterface)
		{
			Mesh->SetMaterial(Slot, Request.Materials[Slot].Material);
		}
	}

	Defaults->GetCapsuleComponent()->InitCapsuleSize(Request.CapsuleRadius, Request.CapsuleHalfHeight);

	TMap<FName, FTraceInfo>* const Traces =
		FindValue<TMap<FName, FTraceInfo>>(Defaults->FindComponentByClass<UACMCollisionManagerComponent>(), TEXT("DamageTraces"));
	bSet &= Traces != nullptr;
	if (Traces != nullptr)
	{
		const float Growth = Template.CapsuleHalfHeight > 0.0f ? Request.CapsuleHalfHeight / Template.CapsuleHalfHeight : 1.0f;
		for (TPair<FName, FTraceInfo>& Trace : *Traces)
		{
			Trace.Value.StartSocket = Request.HeadBone;
			Trace.Value.EndSocket = Request.MouthBone;
			Trace.Value.Radius *= Growth;
			Trace.Value.BaseDamage = Request.BiteDamage;
		}
	}

	bSet &= SetValue<FName>(Defaults->FindComponentByClass<UACFRagdollComponent>(), TEXT("PelvisBone"), Request.BodyBone);
	if (Request.bNewRig)
	{
		Mesh->SetAnimInstanceClass(AnimationClass);

		// The definition wins in the game, but the Blueprint must not name the abilities of another skeleton.
		bSet &= SetValue<TObjectPtr<UACFAbilitySet>>(Defaults->FindComponentByClass<UACFAbilitySystemComponent>(), TEXT("DefaultAbilitySet"), Abilities);
		bSet &= SetValue<EDeathType>(Defaults, TEXT("DeathType"), Request.Death != nullptr ? EDeathType::EDeathAction : EDeathType::EGoRagdoll);

		TMap<FName, EDamageZone>* const Zones = FindValue<TMap<FName, EDamageZone>>(Defaults, TEXT("BoneNameToDamageZoneMap"));
		bSet &= Zones != nullptr;
		if (Zones != nullptr)
		{
			Zones->Reset();
			Zones->Add(Request.HeadBone, EDamageZone::EHighDamage);
			Zones->Add(Request.MouthBone, EDamageZone::EHighDamage);
		}
	}

	if (!bSet)
	{
		return Fail(TEXT("A setting of the creature Blueprint was not found. Run the test Pangea.Editor.Creator: something was renamed."));
	}

	if (!Compile(*Blueprint))
	{
		return Fail(TEXT("The new Blueprint does not compile."));
	}

	// Compiling makes new defaults, so read back one value that every creature needs.
	const TObjectPtr<UPangeaCreatureDefinition>* const Kept =
		FindValue<TObjectPtr<UPangeaCreatureDefinition>>(Blueprint->GeneratedClass->GetDefaultObject(), TEXT("CreatureDefinition"));
	return Kept != nullptr && *Kept == Definition ? true : Fail(TEXT("The new Blueprint lost its settings while compiling."));
}

bool FPangeaCreatureBuilder::MakeDefinition()
{
	Definition->Modify();
	Definition->SpeciesId = *Request.Name;
	Definition->CreatureClass = Blueprint->GeneratedClass.Get();
	Definition->ChatacterName = Request.DisplayName.IsEmpty() ? FText::FromString(Request.Name) : Request.DisplayName;
	Definition->CharacterPortrait = nullptr;
	Definition->CompanionEffect = nullptr;
	Definition->CompanionEffectText = FText::GetEmpty();
	Definition->CapsuleRadius = Request.CapsuleRadius;
	Definition->CapsuleHalfHeight = Request.CapsuleHalfHeight;
	Definition->CharacterRow.RowName = *Request.Name;

	const bool bTemplateIsCalm = Template.Team.ToString() == CalmTeam || Template.Team.ToString() == TEXT("Teams.Neutral");
	if (bTemplateIsCalm != (Request.Temper == EPangeaCreatureTemper::Calm))
	{
		Definition->Team = FGameplayTag::RequestGameplayTag(bTemplateIsCalm ? HostileTeam : CalmTeam);
	}

	if (Request.GetBody() != GetMesh(&Template))
	{
		// Further meshes of the template, for example a saddle, do not fit another body.
		Definition->MeshComponents.SetNum(1);
		Definition->MeshComponents[0].SkeletalMesh = Request.Mesh;
		Definition->MeshComponents[0].bOverrideScale = false;
	}

	Definition->MeshComponents[0].MaterialOverrides = Request.Materials;
	if (Request.bNewRig)
	{
		Definition->MeshComponents[0].AnimInstance = AnimationClass;
		Definition->DefaultAbilitySet = Abilities;
		Definition->MovesetAbilities.Reset();
	}

	SetFragments();
	Definition->PostEditChange();
	Definition->MarkPackageDirty();
	return true;
}

void FPangeaCreatureBuilder::SetFragments()
{
	const auto Remove = [this](const TCHAR* const ClassPath)
	{
		UACFCharacterFragment* const Fragment = FindFragment(Definition, ClassPath);
		return Fragment != nullptr && Definition->Fragments.Remove(Fragment) > 0;
	};
	const auto FindOrAdd = [this](const TCHAR* const ClassPath)
	{
		UACFCharacterFragment* Fragment = FindFragment(Definition, ClassPath);
		const UClass* const Class = FindObject<UClass>(nullptr, ClassPath);
		if (Fragment == nullptr && Class != nullptr)
		{
			Fragment = NewObject<UACFCharacterFragment>(Definition, Class, NAME_None, RF_Transactional);
			Definition->Fragments.Add(Fragment);
		}

		return Fragment;
	};

	Definition->Fragments.Remove(nullptr);

	// These name other creatures: the child of the template, or the adult it becomes.
	const bool bBred = Remove(BreedingFragment);
	if (Remove(GrowthFragment) || bBred)
	{
		Messages.Add(FText::FromString(TEXT("It cannot breed yet. Add a Breeding fragment to its definition and pick its offspring there.")));
	}

	if (Request.bCanBeTamed)
	{
		UObject* const Taming = FindOrAdd(TamingFragment);
		SetValue<bool>(Taming, TEXT("bCanBeMount"), Request.bCanBeRidden);
		SetValue<bool>(Taming, TEXT("bOnlyRaised"), false);
		SetValue<FGameplayTag>(
			Taming, TEXT("WildTeamTag"), FGameplayTag::RequestGameplayTag(Request.Temper == EPangeaCreatureTemper::Calm ? TEXT("Teams.Neutral") : HostileTeam));
		if (Request.bNewRig)
		{
			// The struggle scene plays animations of the template.
			SetValue<TSubclassOf<UObject>>(Taming, TEXT("StruggleClass"), nullptr);
		}
	}
	else
	{
		Remove(TamingFragment);
	}

	UObject* const Log = FindOrAdd(LogFragment);
	SetValue<FText>(Log, TEXT("Description"), Request.LogDescription);
	SetValue<FText>(Log, TEXT("Facts"), Request.LogFacts);

	UPangeaMovementFragment* Movement = Definition->GetFragment<UPangeaMovementFragment>();
	if (Movement == nullptr)
	{
		Movement = NewObject<UPangeaMovementFragment>(Definition, NAME_None, RF_Transactional);
		Definition->Fragments.Add(Movement);
	}

	Movement->WalkSpeed = Request.WalkSpeed;
	Movement->JogSpeed = Request.JogSpeed;
	Movement->SprintSpeed = Request.SprintSpeed;
}

bool FPangeaCreatureBuilder::AddSharedData()
{
	UBlueprint* const SpeciesList = LoadObject<UBlueprint>(nullptr, LogBlueprintPath);
	TArray<TObjectPtr<UPangeaCreatureDefinition>>* const Species = SpeciesList != nullptr
		? FindValue<TArray<TObjectPtr<UPangeaCreatureDefinition>>>(SpeciesList->GeneratedClass->GetDefaultObject(), TEXT("Species"))
		: nullptr;
	if (Species == nullptr)
	{
		return Fail(TEXT("The creature log was not found."));
	}

	// Before the tag is written: it cannot be taken back.
	FGameplayTag* const IdentifiedFlag = FindValue<FGameplayTag>(FindFragment(Definition, LogFragment), TEXT("IdentifiedFlag"));
	if (IdentifiedFlag == nullptr)
	{
		return Fail(TEXT("The creature log fragment was not found. Run the test Pangea.Editor.Creator: something was renamed."));
	}

	const FString LogTag = GetLogTag(Request.Name);
	const FGameplayTag Identified = AddTag(LogTag, TEXT("Creature log: species identified"));
	if (!Identified.IsValid())
	{
		return Fail(FString::Printf(TEXT("The gameplay tag %s could not be added."), *LogTag));
	}

	*IdentifiedFlag = Identified;

	TArray<UPackage*> Packages;
	UDataTable* const Table = const_cast<UDataTable*>(Definition->CharacterRow.DataTable.Get());
	FACFAttributeInits Row;
	Row.PawnAttributesInit = Request.Attributes;
	Table->Modify();
	Table->AddRow(*Request.Name, Row);
	Table->MarkPackageDirty();
	Packages.Add(Table->GetPackage());

	// Loaded Blueprints that hold this component keep a copy of the list. One that still matches must follow, or it counts as changed there.
	UObject* const SpeciesDefaults = SpeciesList->GeneratedClass->GetDefaultObject();
	const TArray<TObjectPtr<UPangeaCreatureDefinition>> OldSpecies = *Species;
	TArray<UObject*> Copies;
	SpeciesDefaults->GetArchetypeInstances(Copies);
	for (UObject* const Holder : Copies)
	{
		TArray<TObjectPtr<UPangeaCreatureDefinition>>* const HeldSpecies = FindValue<TArray<TObjectPtr<UPangeaCreatureDefinition>>>(Holder, TEXT("Species"));
		if (HeldSpecies != nullptr && *HeldSpecies == OldSpecies)
		{
			HeldSpecies->Add(Definition);
		}
	}

	SpeciesDefaults->Modify();
	Species->Add(Definition);
	Compile(*SpeciesList);
	Packages.Add(SpeciesList->GetPackage());

	for (const UObject* const Asset : Created)
	{
		Packages.Add(Asset->GetPackage());
	}

	// From here on the creature is complete, so a failed save keeps it: the assets stay unsaved in the Editor.
	if (!UEditorLoadingAndSavingUtils::SavePackages(Packages, false))
	{
		Messages.Add(FText::FromString(TEXT("Not everything could be saved. Look for assets with a star in the Content Browser and save them.")));
	}

	return true;
}

template <typename T>
T* FPangeaCreatureBuilder::Copy(T& Original, const FString& AssetName, const TCHAR* const SubFolder)
{
	T* const Asset = Cast<T>(IAssetTools::Get().DuplicateAsset(AssetName, FCString::Strlen(SubFolder) > 0 ? Folder / SubFolder : Folder, &Original));
	if (Asset == nullptr)
	{
		Fail(FString::Printf(TEXT("%s could not be created."), *AssetName));
		return nullptr;
	}

	Created.Add(Asset);
	return Asset;
}

bool FPangeaCreatureBuilder::Fail(const FString& Reason)
{
	Messages.Add(FText::FromString(Reason));
	return false;
}
