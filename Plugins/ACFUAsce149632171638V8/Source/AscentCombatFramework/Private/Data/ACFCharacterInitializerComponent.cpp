// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "Data/ACFCharacterInitializerComponent.h"
#include "ACFDeveloperSettings.h"
#include "Data/ACFCharacterDataAsset.h"
#include "Data/ACFCharacterFragment.h"
#include "Actors/ACFCharacter.h"
#include "Components/ACFTeamComponent.h"
#include "Components/ACFAbilitySystemComponent.h"
#include "Components/ACFEquipmentComponent.h"
#include "Components/ACFCharacterMovementComponent.h"
#include "Components/ACFEffectsManagerComponent.h"
#include "Config/ACFEffectsConfigDataAsset.h"
#include "ACFGASStatisticsComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "Animation/AnimInstance.h"
#include "AbilitySystemComponent.h"
#include <ALSFunctionLibrary.h>

#if !UE_BUILD_SHIPPING
#include "Logging.h"
#endif
#include "TimerManager.h"

UACFCharacterInitializerComponent::UACFCharacterInitializerComponent()
{
	// Tick is only enabled when there are retarget source/target pairs to keep in sync (see ApplyAppearence).
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	bWantsInitializeComponent = true;
	SetIsReplicatedByDefault(true);
}

void UACFCharacterInitializerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	for (const auto& Pair : RetargetRenderSyncPairs)
	{
		USkeletalMeshComponent* Source = Pair.Key.Get();
		const USkeletalMeshComponent* Target = Pair.Value.Get();
		if (!Source || !Target)
		{
			continue;
		}
		const float TargetRenderTime = Target->GetLastRenderTime();
		if (TargetRenderTime > Source->GetLastRenderTime())
		{
			Source->SetLastRenderTime(TargetRenderTime);
		}
	}
}

void UACFCharacterInitializerComponent::Init()
{
	InitFromDataAsset(CharacterInitDataAsset, CharacterInitLevel);
}

void UACFCharacterInitializerComponent::InitializeComponent()
{
	Super::InitializeComponent();

	AActor* Owner = GetOwner();
	OwningPawn = Cast<AACFCharacter>(Owner);
	if (!IsTemplate() && Owner && CharacterInitDataAsset)
	{
		CharacterDataAsset = CharacterInitDataAsset;
		ApplyAllMeshData();
		bAppliedAutoAppearanceBeforeBeginPlay = true;
	}
}

void UACFCharacterInitializerComponent::BeginPlay()
{
	Super::BeginPlay();
	OwningPawn = Cast<AACFCharacter>(GetOwner());

	if (CharacterInitDataAsset)
	{
		if (GetOwner()->HasAuthority())
		{
			// Run Init() synchronously so ASC / attributes are fully set up in the same
			// BeginPlay wave — GASStatisticsComponent::BeginPlay needs the ASC cache to be
			// populated (abilityComp) before it can bind the health attribute delegate.
			CharacterDataAsset = CharacterInitDataAsset;
			InternalHandleServerInit(CharacterInitLevel, !bAppliedAutoAppearanceBeforeBeginPlay);
		}
		else
		{
			// Client already has the asset from the archetype — run client init directly
			// instead of waiting for OnRep which may not fire for placed-in-level actors.
			CharacterDataAsset = CharacterInitDataAsset;
			InternalHandleClientInit(!bAppliedAutoAppearanceBeforeBeginPlay);
		}
	}
}

void UACFCharacterInitializerComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UACFCharacterInitializerComponent, CharacterDataAsset);
}

void UACFCharacterInitializerComponent::InitFromDataAsset(UACFCharacterDataAsset* charData, int32 Level)
{
	if (!charData) {
		return;
	}
	if (!GetOwner()->HasAuthority()) {
		return;
	}

	CharacterDataAsset = charData;
	InternalHandleServerInit(Level);
}

void UACFCharacterInitializerComponent::OnRep_CharacterDataAsset()
{
	if (!OwningPawn) OwningPawn = Cast<AACFCharacter>(GetOwner());
	if (!CharacterDataAsset) return;
	InternalHandleClientInit();
}

void UACFCharacterInitializerComponent::ApplyFragmentsData()
{
	if (!OwningPawn) OwningPawn = Cast<AACFCharacter>(GetOwner());
	if (OwningPawn && CharacterDataAsset)
	{
		for (UACFCharacterFragment* Fragment : CharacterDataAsset->Fragments)
		{
			if (Fragment) Fragment->ApplyFragment(OwningPawn);
		}
	}
}

void UACFCharacterInitializerComponent::InternalHandleServerInit(int32 Level, bool bApplyAppearance)
{
	if (!OwningPawn || !CharacterDataAsset) return;

	// Init ASC (owner/avatar) first so attribute replication works when we set stats
	UACFAbilitySystemComponent* AbilityComp = OwningPawn->FindComponentByClass<UACFAbilitySystemComponent>();
	if (AbilityComp)
	{
		AbilityComp->InitAbilityActorInfo(OwningPawn, OwningPawn);
		AbilityComp->ClearAllAbilities();
		AbilityComp->GrantAbilitySet(CharacterDataAsset->DefaultAbilitySet, FGameplayTag());
		for (const auto& AbilitySet : CharacterDataAsset->MovesetAbilities)
		{
			AbilityComp->GrantAbilitySet(AbilitySet.Value, AbilitySet.Key);
		}
	}

	UACFGASStatisticsComponent* AttributesComp = OwningPawn->FindComponentByClass<UACFGASStatisticsComponent>();
	if (AttributesComp)
	{
		AttributesComp->SetLevelingType(CharacterDataAsset->LevelingType);
		AttributesComp->SetCharacterRow(CharacterDataAsset->CharacterRow);
		AttributesComp->SetAttributesByLevelCurve(CharacterDataAsset->AttributesByLevelCurve);
		AttributesComp->SetAffectedByDifficultyLevel(CharacterDataAsset->bAffectedByDifficultyLevel);
		AttributesComp->ForceSetLevel(Level);
		AttributesComp->InitializeAttributeSet();
	}

	UACFTeamComponent* TeamComp = OwningPawn->FindComponentByClass<UACFTeamComponent>();
	if (TeamComp) TeamComp->SetTeam(CharacterDataAsset->Team);

	if (UACFCharacterMovementComponent* MovementComp = OwningPawn->FindComponentByClass<UACFCharacterMovementComponent>())
	{
		MovementComp->SetRotationMode(CharacterDataAsset->RotationMode);
	}

	if (CharacterDataAsset->CharacterPortrait) {
		OwningPawn->SetCharacterPortrait(CharacterDataAsset->CharacterPortrait);
	}
	OwningPawn->SetCharacterName(CharacterDataAsset->ChatacterName);

	ApplyCapsuleSize();
	if (bApplyAppearance)
	{
		ApplyAllMeshData();
	}
	ApplyFragmentsData();
	ApplyEquipData();

	if (CharacterDataAsset->CharacterEffectsConfig)
	{
		if (UACFEffectsManagerComponent* EffectsComp = OwningPawn->FindComponentByClass<UACFEffectsManagerComponent>())
		{
			EffectsComp->SetCharacterEffectsConfig(CharacterDataAsset->CharacterEffectsConfig);
		}
	}

	RefreshAnimationLayers();

	HandleServerInit();
	OnInitializationCompleted.Broadcast(CharacterDataAsset);
}

void UACFCharacterInitializerComponent::InternalHandleClientInit(bool bApplyAppearance)
{
	ApplyCapsuleSize();
	if (bApplyAppearance)
	{
		ApplyAllMeshData();
	}
	ApplyFragmentsData();

	if (OwningPawn && CharacterDataAsset)
	{
		OwningPawn->SetCharacterName(CharacterDataAsset->ChatacterName);
		if (CharacterDataAsset->CharacterPortrait)
		{
			OwningPawn->SetCharacterPortrait(CharacterDataAsset->CharacterPortrait);
		}
		if (UACFCharacterMovementComponent* MovementComp = OwningPawn->FindComponentByClass<UACFCharacterMovementComponent>())
		{
			MovementComp->SetRotationMode(CharacterDataAsset->RotationMode);
		}
	}

	if (CharacterDataAsset && CharacterDataAsset->CharacterEffectsConfig)
	{
		if (UACFEffectsManagerComponent* EffectsComp = OwningPawn->FindComponentByClass<UACFEffectsManagerComponent>())
		{
			EffectsComp->SetCharacterEffectsConfig(CharacterDataAsset->CharacterEffectsConfig);
		}
	}

	RefreshAnimationLayers();

	HandleClientInit();
	OnInitializationCompleted.Broadcast(CharacterDataAsset);
}

void UACFCharacterInitializerComponent::RefreshAnimationLayers()
{
	// Re-broadcast OnEquipmentChanged so AACFCharacter::HandleEquipmentChanged runs and
	// (re)links the AnimBP layers via SetMoveset / SetAnimationOverlay. Without this,
	// characters with no starting weapon never trigger HandleEquipmentChanged and the
	// AnimBP layers stay unlinked → T-pose. Equipping a weapon later normally fires
	// the broadcast and "fixes" the pose; we just make it always happen at init.
	if (!OwningPawn) return;
	if (UACFEquipmentComponent* EquipComp = OwningPawn->FindComponentByClass<UACFEquipmentComponent>())
	{
		EquipComp->OnEquipmentChanged.Broadcast(EquipComp->GetCurrentEquipment());
	}
}

void UACFCharacterInitializerComponent::ApplyEquipData()
{
	UACFEquipmentComponent* InventoryComp = OwningPawn ? OwningPawn->FindComponentByClass<UACFEquipmentComponent>() : nullptr;
	if (InventoryComp && CharacterDataAsset)
	{
		InventoryComp->SetCurrency(CharacterDataAsset->Currency);
		// The starting items are skipped only when the save system really has a record to restore
		// this character from. Asking IsNewGame instead would skip them for the whole session after
		// any load, so a character re-created later by level streaming - World Partition destroys
		// and rebuilds it when the cell unloads and comes back - would return with an empty
		// inventory and no weapon, because no record was ever stored for it.
		if (!UALSFunctionLibrary::ShouldSaveActor(OwningPawn) || !UALSFunctionLibrary::HasSavedDataForActor(OwningPawn))
		{
			InventoryComp->SetStartingItems(CharacterDataAsset->StartingItems);
			InventoryComp->RefreshEquipment();
		}
	}
}

void UACFCharacterInitializerComponent::ApplyCapsuleSize()
{
	if (!CharacterDataAsset || !OwningPawn) return;

	if (UCapsuleComponent* Capsule = OwningPawn->GetCapsuleComponent())
	{
		// SetCapsuleSize updates the shape and notifies the physics engine.
		// On the server the new values are replicated to all clients automatically
		// via UCapsuleComponent's built-in property replication.
		// We also call this on the client path so placed-in-level actors get the
		// correct size immediately, before any replication round-trip arrives.
		Capsule->SetCapsuleSize(CharacterDataAsset->CapsuleRadius, CharacterDataAsset->CapsuleHalfHeight);
	}
}

void UACFCharacterInitializerComponent::ApplyAllMeshData(bool bOverrideAnimInstance)
{
	if (!CharacterDataAsset)
	{
		return;
	}
	ApplyAppearence(CharacterDataAsset->MeshComponents, bOverrideAnimInstance);
}

void UACFCharacterInitializerComponent::ApplyAppearanceFromDataAsset(UACFCharacterDataAsset* charData, bool bOverrideAnimInstance)
{
	CharacterDataAsset = charData;

#if WITH_EDITOR
	// SetActorLabel only updates the editor-visible label (FString).
	// It does NOT call Rename() nor change GetFName(), so the save system
	// (which identifies actors by FName) is unaffected.
	if (charData)
	{
		if (AActor* Owner = GetOwner())
		{
			Owner->SetActorLabel(charData->ChatacterName.ToString());
		}
	}
#endif

	ApplyAllMeshData(bOverrideAnimInstance);
}

void UACFCharacterInitializerComponent::ApplyAppearence(const TArray<FSkeletalMeshComponentData>& appearence, const bool bOverrideAnimInstance)
{
	TArray<USkeletalMeshComponent*> SkeletalComponents;
	GetOwner()->GetComponents<USkeletalMeshComponent>(SkeletalComponents);

	bool bHasRetargetSource = false;
	for (const FSkeletalMeshComponentData& MeshData : appearence)
	{
		bHasRetargetSource |= MeshData.bRetargetSource;
	}

	TArray<USkeletalMeshComponent*> RetargetSources;
	TArray<USkeletalMeshComponent*> RetargetTargets;

	for (const FSkeletalMeshComponentData& MeshData : appearence)
	{
		if (MeshData.ComponentTag == NAME_None)
		{
			USkeletalMeshComponent* MeshComp = nullptr;
			const UACFEquipmentComponent* EquipComp = GetOwner()->FindComponentByClass<UACFEquipmentComponent>();
			if (EquipComp)
			{
				MeshComp = EquipComp->GetMainMesh();
			}
			if (!MeshComp)
			{
				if (const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner()))
				{
					MeshComp = OwnerCharacter->GetMesh();
				}
			}
			ApplyMeshDataToComponent(MeshComp, MeshData, bOverrideAnimInstance, bHasRetargetSource);
			if (MeshComp && MeshData.SkeletalMesh)
			{
				(MeshData.bRetargetSource ? RetargetSources : RetargetTargets).Add(MeshComp);
			}
			continue;
		}

		USkeletalMeshComponent* MatchingComponent = nullptr;
		for (USkeletalMeshComponent* Component : SkeletalComponents)
		{
			if (Component->ComponentHasTag(MeshData.ComponentTag))
			{
				MatchingComponent = Component;
				break;
			}
		}

		// Never create components on templates (CDO / archetypes): AActor::InstanceComponents is an
		// Instanced UPROPERTY, so a component added to the CDO gets saved into the Blueprint package and
		// every child Blueprint CDO then references a private subobject of the parent package, which
		// makes SavePackage fail at cook time ("Illegal reference to private object").
		// On templates only already existing tagged components get the mesh data applied.
		if (!MatchingComponent && !GetOwner()->IsTemplate())
		{
			if (ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner()))
			{
				if (USkeletalMeshComponent* MainMesh = OwnerCharacter->GetMesh())
				{
					MatchingComponent = NewObject<USkeletalMeshComponent>(OwnerCharacter);
					MatchingComponent->ComponentTags.Add(MeshData.ComponentTag);
					MatchingComponent->SetupAttachment(MainMesh);
					OwnerCharacter->AddInstanceComponent(MatchingComponent);
					MatchingComponent->RegisterComponent();
					SkeletalComponents.Add(MatchingComponent);
				}
			}
		}

		ApplyMeshDataToComponent(MatchingComponent, MeshData, bOverrideAnimInstance, bHasRetargetSource);
		if (MatchingComponent && MeshData.SkeletalMesh)
		{
			(MeshData.bRetargetSource ? RetargetSources : RetargetTargets).Add(MatchingComponent);
		}
	}

	// Keep hidden retarget sources animating only while their visible target is on screen (see TickComponent).
	RetargetRenderSyncPairs.Reset();
	const UWorld* World = GetWorld();
	const UACFDeveloperSettings* Settings = GetDefault<UACFDeveloperSettings>();
	if (World && World->IsGameWorld() && World->GetNetMode() != NM_DedicatedServer && Settings && Settings->bOverrideMeshAnimTickSettings)
	{
		for (USkeletalMeshComponent* Source : RetargetSources)
		{
			TArray<USkeletalMeshComponent*> SourceTargets = RetargetTargets;
			if (SourceTargets.IsEmpty())
			{
				// Target not described in the data asset (e.g. set up directly in the Blueprint):
				// fall back to the skeletal meshes attached to the source.
				for (USkeletalMeshComponent* Component : SkeletalComponents)
				{
					if (Component && Component != Source && Component->GetAttachParent() == Source)
					{
						SourceTargets.Add(Component);
					}
				}
			}

			if (SourceTargets.IsEmpty())
			{
				// A hidden source with nothing to take the render state from would never animate
				// with a visibility-based option: keep it fully ticking.
				Source->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
				Source->bEnableUpdateRateOptimizations = false;
				continue;
			}

			for (USkeletalMeshComponent* Target : SourceTargets)
			{
				RetargetRenderSyncPairs.Emplace(Source, Target);
			}
		}
	}
	SetComponentTickEnabled(RetargetRenderSyncPairs.Num() > 0);

	if (AActor* Owner = GetOwner())
	{
		if (!Owner->IsTemplate())
		{
			OnAppearanceChanged.Broadcast(CharacterDataAsset);
		}
	}
}

void UACFCharacterInitializerComponent::ApplyMeshDataToComponent(USkeletalMeshComponent* Component,
	const FSkeletalMeshComponentData& MeshData, const bool bOverrideAnimInstance, const bool bHasRetargetSource)
{
	if (!Component || !MeshData.SkeletalMesh) {
		return;
	}
	const bool bShouldOverrideAnimInstance = MeshData.AnimInstance && bOverrideAnimInstance;

	Component->SetSkinnedAssetAndUpdate(MeshData.SkeletalMesh);

	// Optional scale override: replaces the relative scale the component has in the
	// Blueprint, it is not multiplied by it. Left untouched when the flag is off.
	if (MeshData.bOverrideScale)
	{
		Component->SetRelativeScale3D(MeshData.Scale);
	}

	// Disabled: applying RelativeTransform from the data asset can float characters
	// when the Blueprint already has a correct mesh/capsule offset.
	// if (MeshData.bOverrideRelativeTransform)
	// {
	// 	Component->SetRelativeTransform(MeshData.RelativeTransform);
	// }

	if (bShouldOverrideAnimInstance)
	{
		Component->SetAnimationMode(EAnimationMode::AnimationBlueprint, false);
		Component->SetAnimInstanceClass(MeshData.AnimInstance);
	}

	for (int32 i = 0; i < MeshData.MaterialOverrides.Num(); ++i)
	{
		if (MeshData.MaterialOverrides.IsValidIndex(i))
			Component->SetMaterial(i, MeshData.MaterialOverrides[i].Material);
	}

	// SetSkinnedAssetAndUpdate resets VisibilityBasedAnimTickOption to the CDO default.
	// Apply retarget-source and dedicated-server tick flags after that reset.
	if (MeshData.bRetargetSource)
	{
		// Each client (and listen-server / standalone) hides the source locally.
		// Bones must keep ticking so the visible target can sample a live pose.
		Component->SetVisibility(false);
		Component->SetHiddenInGame(true);
		Component->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Component->bEnableUpdateRateOptimizations = false;
	}
	else if (const UWorld* World = Component->GetWorld())
	{
		// On dedicated servers (no renderer) the default disables animation ticking for
		// invisible meshes, so montages never advance and UAnimNotify events never fire.
		if (World->GetNetMode() == NM_DedicatedServer)
		{
			Component->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		}
	}

	ApplyAnimTickDefaults(Component, MeshData.bRetargetSource, bHasRetargetSource);
}

void UACFCharacterInitializerComponent::ApplyAnimTickDefaults(USkeletalMeshComponent* Component, const bool bRetargetSource, const bool bHasRetargetSource) const
{
	// Project-wide animation tick defaults (Project Settings > Ascent Combat Settings > Animation Performance),
	// so they don't have to be set on every character Blueprint. Runtime only: never baked into components
	// edited through ApplyAppearanceInEditor, and never on dedicated servers (no renderer: nothing is ever "rendered").
	const UWorld* World = Component ? Component->GetWorld() : nullptr;
	if (!World || !World->IsGameWorld() || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const UACFDeveloperSettings* Settings = GetDefault<UACFDeveloperSettings>();
	if (!Settings || !Settings->bOverrideMeshAnimTickSettings)
	{
		return;
	}

	if (bRetargetSource)
	{
		// The hidden source owns the anim graph and the montages. Its "recently rendered" state is driven by
		// the visible target through TickComponent, so the visibility-based option works as if it were visible.
		// URO is evaluated per actor from the biggest screen size among URO-enabled components, so enabling it
		// here too lets the source follow the target's on-screen rate.
		Component->VisibilityBasedAnimTickOption = Settings->DefaultMeshAnimTickOption;
		Component->bEnableUpdateRateOptimizations = Settings->bDefaultEnableUpdateRateOptimizations;
	}
	else if (bHasRetargetSource)
	{
		// Retarget target: it only copies the source pose and plays no montage itself, so the
		// montage-based options would never refresh its bones off-screen and weapons attached to it
		// (MainMeshTag) would trace from stale sockets. Copying is cheap: keep it fully ticking.
		Component->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Component->bEnableUpdateRateOptimizations = Settings->bDefaultEnableUpdateRateOptimizations;
	}
	else
	{
		Component->VisibilityBasedAnimTickOption = Settings->DefaultMeshAnimTickOption;
		Component->bEnableUpdateRateOptimizations = Settings->bDefaultEnableUpdateRateOptimizations;
	}
}

#if WITH_EDITOR
void UACFCharacterInitializerComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (PropertyChangedEvent.GetPropertyName() == GET_MEMBER_NAME_CHECKED(UACFCharacterInitializerComponent, CharacterInitDataAsset))
	{
		if (AActor* Owner = GetOwner())
		{
			if (CharacterInitDataAsset)
			{
				ApplyAppearanceFromDataAsset(CharacterInitDataAsset, true);
			}
			else
			{
				Owner->SetActorLabel(FString());
			}
		}
	}
}

void UACFCharacterInitializerComponent::ApplyAppearanceInEditor()
{
	if (CharacterInitDataAsset)
	{
		ApplyAppearanceFromDataAsset(CharacterInitDataAsset, true);
	}
}

#endif
