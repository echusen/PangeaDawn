#include "Creator/PangeaCreatorRequests.h"

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"

#include "ACMCollisionManagerComponent.h"
#include "ACMTypes.h"
#include "Actors/ACFCharacter.h"
#include "Components/ACFRagdollComponent.h"
#include "Creator/PangeaContentRemover.h"
#include "Creator/PangeaCreatorHelpers.h"
#include "Creator/PangeaCreatorRules.h"
#include "Data/ACFCharacterFragment.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Definitions/PangeaMovementFragment.h"

namespace PangeaCreatorRequestsHelpers
{
/** First bone with one of the words in its name, in the order of the words. */
static FName FindBone(const TArray<FName>& Bones, const TConstArrayView<const TCHAR*> Words)
{
	for (const TCHAR* const Word : Words)
	{
		const FName* const Bone = Bones.FindByPredicate([Word](const FName Name) { return Name.ToString().Contains(Word); });
		if (Bone != nullptr)
		{
			return *Bone;
		}
	}

	return NAME_None;
}

/** Highest bone with a physics body: everything of the ragdoll hangs on it. */
static FName FindRagdollRoot(const USkeletalMesh& Mesh)
{
	const UPhysicsAsset* const Physics = Mesh.GetPhysicsAsset();
	if (Physics == nullptr)
	{
		return NAME_None;
	}

	FName Root = NAME_None;
	int32 RootIndex = MAX_int32;
	for (const USkeletalBodySetup* const Body : Physics->SkeletalBodySetups)
	{
		const int32 BoneIndex = Body != nullptr ? Mesh.GetRefSkeleton().FindBoneIndex(Body->BoneName) : INDEX_NONE;
		if (BoneIndex != INDEX_NONE && BoneIndex < RootIndex)
		{
			Root = Body->BoneName;
			RootIndex = BoneIndex;
		}
	}

	return Root;
}

/** Shortest clip with a part of its name that starts with one of the words, in the order of the words: Walk_01 before Walk_Back_01. */
static UAnimSequence* FindClip(const TArray<FAssetData>& Clips, const TConstArrayView<const TCHAR*> Words)
{
	for (const TCHAR* const Word : Words)
	{
		const FAssetData* Best = nullptr;
		for (const FAssetData& Clip : Clips)
		{
			const FString ClipName = Clip.AssetName.ToString();
			TArray<FString> Parts;
			ClipName.ParseIntoArray(Parts, TEXT("_"));
			const bool bMatches = Parts.ContainsByPredicate([Word](const FString& Part) { return Part.StartsWith(Word); });
			if (bMatches && (Best == nullptr || ClipName.Len() < Best->AssetName.ToString().Len()))
			{
				Best = &Clip;
			}
		}

		if (Best != nullptr)
		{
			return Cast<UAnimSequence>(Best->GetAsset());
		}
	}

	return nullptr;
}
} // namespace PangeaCreatorRequestsHelpers

UPangeaNewCreature::UPangeaNewCreature()
{
	Folder.Path = TEXT("/Game/Yarin");
}

void UPangeaNewCreature::FillFromTemplate()
{
	if (Template == nullptr)
	{
		return;
	}

	using namespace PangeaCreatorHelpers;

	const FString Team = Template->Team.ToString();
	Temper = Team == CalmTeam || Team == TEXT("Teams.Neutral") ? EPangeaCreatureTemper::Calm : EPangeaCreatureTemper::Hostile;

	UObject* const Taming = FindFragment(Template, TamingFragment);
	const bool* const bMount = FindValue<bool>(Taming, TEXT("bCanBeMount"));
	bCanBeTamed = Taming != nullptr;
	bCanBeRidden = bMount != nullptr && *bMount;

	Attributes.Reset();
	const UDataTable* const Table = Template->CharacterRow.DataTable;
	const FACFAttributeInits* const Row =
		Table != nullptr ? Table->FindRow<FACFAttributeInits>(Template->CharacterRow.RowName, TEXT("New Creature"), false) : nullptr;
	if (Row != nullptr)
	{
		Attributes = Row->PawnAttributesInit;
	}

	if (const UPangeaMovementFragment* const Movement = Template->GetFragment<UPangeaMovementFragment>())
	{
		WalkSpeed = Movement->WalkSpeed;
		JogSpeed = Movement->JogSpeed;
		SprintSpeed = Movement->SprintSpeed;
	}

	const AACFCharacter* const Defaults = GetCreatureDefaults(Template);
	const UACMCollisionManagerComponent* const Traces = Defaults != nullptr ? Defaults->FindComponentByClass<UACMCollisionManagerComponent>() : nullptr;
	if (Traces != nullptr)
	{
		for (const TPair<FName, FTraceInfo>& Trace : Traces->GetDamageTraces())
		{
			BiteDamage = Trace.Value.BaseDamage;
			break;
		}
	}

	FillFromMesh();
}

void UPangeaNewCreature::FillFromMesh()
{
	using namespace PangeaCreatorHelpers;
	using namespace PangeaCreatorRequestsHelpers;

	const USkeletalMesh* const Body = GetBody();
	const USkeletalMesh* const TemplateBody = GetMesh(Template);
	if (Body == nullptr || TemplateBody == nullptr)
	{
		return;
	}

	bNewRig = Body->GetSkeleton() != TemplateBody->GetSkeleton();

	Materials.Reset();
	for (const FSkeletalMaterial& Slot : Body->GetMaterials())
	{
		FMaterialOverrideData& Entry = Materials.AddDefaulted_GetRef();
		Entry.SlotName = Slot.MaterialSlotName;
		Entry.Material = Slot.MaterialInterface;
	}

	if (Body == TemplateBody)
	{
		CapsuleRadius = Template->CapsuleRadius;
		CapsuleHalfHeight = Template->CapsuleHalfHeight;
		for (const FMaterialOverrideData& Override : Template->MeshComponents[0].MaterialOverrides)
		{
			FMaterialOverrideData* const Entry =
				Materials.FindByPredicate([&Override](const FMaterialOverrideData& Candidate) { return Candidate.SlotName == Override.SlotName; });
			if (Entry != nullptr && Override.Material != nullptr)
			{
				Entry->Material = Override.Material;
			}
		}
	}
	else
	{
		// The factors reproduce the capsules set by hand for the first six creatures. Wings and tails must not make it wide.
		const FBoxSphereBounds Bounds = Body->GetBounds();
		CapsuleHalfHeight = FMath::Max(1.0f, FMath::RoundToFloat((Bounds.Origin.Z + Bounds.BoxExtent.Z) * 0.5f * 1.05f));
		CapsuleRadius =
			FMath::RoundToFloat(FMath::Clamp(FMath::Min(Bounds.BoxExtent.X, Bounds.BoxExtent.Y) * 1.35f, CapsuleHalfHeight * 0.6f, CapsuleHalfHeight * 0.9f));
	}

	if (!bNewRig)
	{
		AACFCharacter* const Defaults = GetCreatureDefaults(Template);
		UObject* const Ragdoll = Defaults != nullptr ? Defaults->FindComponentByClass<UACFRagdollComponent>() : nullptr;
		const FName* const Pelvis = FindValue<FName>(Ragdoll, TEXT("PelvisBone"));
		BodyBone = Pelvis != nullptr ? *Pelvis : NAME_None;

		const UACMCollisionManagerComponent* const Traces = Defaults != nullptr ? Defaults->FindComponentByClass<UACMCollisionManagerComponent>() : nullptr;
		if (Traces != nullptr)
		{
			for (const TPair<FName, FTraceInfo>& Trace : Traces->GetDamageTraces())
			{
				HeadBone = Trace.Value.StartSocket;
				MouthBone = Trace.Value.EndSocket;
				break;
			}
		}

		Idle = Walk = Run = Attack = Hit = Death = nullptr;
		return;
	}

	const TArray<FName> Bones = GetBoneNames();
	BodyBone = FindRagdollRoot(*Body);
	HeadBone = FindBone(Bones, { TEXT("Head"), TEXT("Neck") });
	MouthBone = FindBone(Bones, { TEXT("Jaw"), TEXT("Mouth"), TEXT("Beak"), TEXT("Head") });

	FARFilter Filter;
	Filter.ClassPaths.Add(UAnimSequence::StaticClass()->GetClassPathName());
	Filter.TagsAndValues.Add(TEXT("Skeleton"), FAssetData(Body->GetSkeleton()).GetExportTextName());
	TArray<FAssetData> Clips;
	IAssetRegistry::GetChecked().GetAssets(Filter, Clips);

	Idle = FindClip(Clips, { TEXT("Idle") });
	Walk = FindClip(Clips, { TEXT("Walk") });
	Run = FindClip(Clips, { TEXT("Run"), TEXT("Gallop"), TEXT("Sprint") });
	Attack = FindClip(Clips, { TEXT("Bite"), TEXT("Attack"), TEXT("Headbutt"), TEXT("Strike") });
	Hit = FindClip(Clips, { TEXT("Hit"), TEXT("Hurt") });
	Death = FindClip(Clips, { TEXT("Death"), TEXT("Die") });
	AttackHitTime = Attack != nullptr ? Attack->GetPlayLength() * 0.4f : 0.4f;
	AttackReach = FMath::RoundToFloat(Body->GetBounds().BoxExtent.Y * 0.5f);
}

USkeletalMesh* UPangeaNewCreature::GetBody() const
{
	return Mesh != nullptr ? Mesh.Get() : PangeaCreatorHelpers::GetMesh(Template);
}

TArray<FName> UPangeaNewCreature::GetBoneNames() const
{
	TArray<FName> Names;
	if (const USkeletalMesh* const Body = GetBody())
	{
		for (const FMeshBoneInfo& Bone : Body->GetRefSkeleton().GetRefBoneInfo())
		{
			Names.Add(Bone.Name);
		}
	}

	return Names;
}

bool UPangeaNewCreature::IsForeignClip(const FAssetData& Asset) const
{
	const USkeletalMesh* const Body = GetBody();
	return Body == nullptr || Asset.GetTagValueRef<FString>(TEXT("Skeleton")) != FAssetData(Body->GetSkeleton()).GetExportTextName();
}

void UPangeaNewCreature::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);

	const FName Property = Event.GetMemberPropertyName();
	if (Property == GET_MEMBER_NAME_CHECKED(UPangeaNewCreature, Template))
	{
		FillFromTemplate();
	}
	else if (Property == GET_MEMBER_NAME_CHECKED(UPangeaNewCreature, Mesh))
	{
		FillFromMesh();
	}
	else if (Property == GET_MEMBER_NAME_CHECKED(UPangeaNewCreature, Attack) && Attack != nullptr)
	{
		AttackHitTime = Attack->GetPlayLength() * 0.4f;
	}
}

UPangeaNewFromTemplate::UPangeaNewFromTemplate()
{
	Folder.Path = TEXT("/Game/Yarin");
}

bool UPangeaNewFromTemplate::IsUnfit(const FAssetData& Asset) const
{
	return !PangeaCreatorRules::Get(Kind).Asset.Accepts(Asset);
}

void UPangeaNewFromTemplate::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	if (Event.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(UPangeaNewFromTemplate, Kind))
	{
		Template = PangeaCreatorRules::Get(Kind).Asset.FindOnlyAsset();
	}
}

bool UPangeaPlacement::IsUnfit(const FAssetData& Candidate) const
{
	return !PangeaCreatorRules::Get(Kind).Asset.Accepts(Candidate);
}

void UPangeaPlacement::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	if (Event.GetMemberPropertyName() == GET_MEMBER_NAME_CHECKED(UPangeaPlacement, Kind))
	{
		Asset = PangeaCreatorRules::Get(Kind).Asset.FindOnlyAsset();
		Count = Kind == EPangeaPlaceKind::ItemPickup ? 1 : GetDefault<UPangeaPlacement>()->Count;
	}
}

bool UPangeaRemoval::IsUnfit(const FAssetData& Candidate) const
{
	return !FPangeaContentRemover::Accepts(Candidate);
}
