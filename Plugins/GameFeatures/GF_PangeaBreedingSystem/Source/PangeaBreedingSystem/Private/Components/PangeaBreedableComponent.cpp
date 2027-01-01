// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#include "Components/PangeaBreedableComponent.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#include "ACFGASStatisticsComponent.h"
#include "Actors/ACFCharacter.h"
#include "ARSFunctionLibrary.h"
#include "ARSTypes.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/PangeaBreedingStableComponent.h"
#include "Data/ACFCharacterInitializerComponent.h"
#include "Definitions/PangeaBreedingFragment.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Definitions/PangeaGrowthFragment.h"
#include "Interfaces/PDCreatureIdentityInterface.h"
#include "Interfaces/PDDefinitionProviderInterface.h"
#include "Interfaces/PDTameableInterface.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "Progression/PangeaStatLibrary.h"

UPangeaBreedableComponent::UPangeaBreedableComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UPangeaBreedableComponent::Serialize(FArchive& Ar)
{
	if (Ar.IsLoading() && Ar.IsSaveGame())
	{
		BreedingStateVersion = 0;
	}

	Super::Serialize(Ar);
}

bool UPangeaBreedableComponent::IsFertile_Implementation() const
{
	return !bIsOnFertilityCooldown && bIsFertile;
}

bool UPangeaBreedableComponent::SetFertile_Implementation(const bool bNewFertile)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return IsFertile_Implementation();
	}

	bIsFertile = bNewFertile;
	OnRep_Fertility();
	GetOwner()->ForceNetUpdate();

	return bIsFertile;
}

void UPangeaBreedableComponent::SetGender(const ECreatureGender NewGender)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	Gender = NewGender;
	GetOwner()->ForceNetUpdate();
}

void UPangeaBreedableComponent::BeginPlay()
{
	Super::BeginPlay();

	EnsureFallbackIdentity();
	AssignGenderFromDefinition(false);

	// Injected components can begin before ACF finishes initializing GAS attributes.
	// Reapply the saved inherited modifier after the character-data initialization.
	if (AACFCharacter* Character = Cast<AACFCharacter>(GetOwner()))
	{
		Character->OnCharacterFullyInitialized.AddUniqueDynamic(this, &UPangeaBreedableComponent::ApplyInheritedStatProfile);
		if (UACFCharacterInitializerComponent* Initializer = Character->GetInitializerComponent())
		{
			Initializer->OnAppearanceChanged.AddUniqueDynamic(this, &UPangeaBreedableComponent::HandleAppearanceChanged);
		}
	}

	if (ACFAttributes == nullptr && GetOwner() != nullptr)
	{
		ACFAttributes = GetOwner()->FindComponentByClass<UACFGASStatisticsComponent>();
	}

	if (!InheritedStatProfile.IsEmpty())
	{
		ApplyInheritedStatProfile();
	}

	if (AActor* Owner = GetOwner())
	{
		if (USkeletalMeshComponent* Mesh = Owner->FindComponentByClass<USkeletalMeshComponent>())
		{
			for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
			{
				UMaterialInterface* const Mat = Mesh->GetMaterial(Index);
				if (Mat != nullptr && Cast<UMaterialInstanceDynamic>(Mat) == nullptr)
				{
					Mesh->CreateAndSetMaterialInstanceDynamic(Index);
					UE_LOG(LogTemp, Warning, TEXT("%s: Converted material slot %d to dynamic."), *Owner->GetName(), Index);
				}
			}
		}
	}

	ApplyInheritedAppearance();
	StartGrowing();
}

ECreatureGender UPangeaBreedableComponent::AssignGenderFromDefinition(const bool bForceReassign)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return Gender;
	}

	if (!bForceReassign && Gender != ECreatureGender::Unspecified)
	{
		return Gender;
	}

	const UPangeaCreatureDefinition* const Definition = GetCreatureDefinition();
	if (Definition == nullptr)
	{
		Gender = Gender == ECreatureGender::Unspecified ? GetRandomGender() : Gender;
		GetOwner()->ForceNetUpdate();

		return Gender;
	}

	switch (Definition->GenderAssignmentMode)
	{
		case ECreatureGenderAssignmentMode::UseDefault:
			Gender = Definition->DefaultGender == ECreatureGender::Unspecified ? ECreatureGender::Female : Definition->DefaultGender;
			break;

		case ECreatureGenderAssignmentMode::Randomize:
		default:
			Gender = GetRandomGender();
			break;
	}

	GetOwner()->ForceNetUpdate();
	return Gender;
}

void UPangeaBreedableComponent::StartFertilityCooldown(float CooldownDuration)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority() || GetWorld() == nullptr || !FMath::IsFinite(CooldownDuration) || CooldownDuration <= 0.f
		|| bIsOnFertilityCooldown)
	{
		return;
	}

	bIsOnFertilityCooldown = true;
	FertilityCooldownRemaining = CooldownDuration;
	ResumeFertilityCooldown();
	GetOwner()->ForceNetUpdate();

	UE_LOG(LogTemp, Warning, TEXT("%s: fertility cooldown started (%.1f s)"), *GetOwner()->GetName(), CooldownDuration);
}

void UPangeaBreedableComponent::UpdateFertilityCooldown()
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority() || GetWorld() == nullptr)
	{
		return;
	}

	if (!bIsOnFertilityCooldown)
	{
		GetWorld()->GetTimerManager().ClearTimer(FertilityTickTimerHandle);
		return;
	}

	FertilityCooldownRemaining = GetFertilityCooldownRemaining();
	OnFertilityCooldownTick.Broadcast(FertilityCooldownRemaining);

	if (FertilityCooldownRemaining <= 0.f)
	{
		EndFertilityCooldown();
	}
}

void UPangeaBreedableComponent::EndFertilityCooldown()
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	bIsOnFertilityCooldown = false;
	FertilityCooldownRemaining = 0.0f;

	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(FertilityCooldownTimerHandle);
		GetWorld()->GetTimerManager().ClearTimer(FertilityTickTimerHandle);
	}

	OnRep_Fertility();
	GetOwner()->ForceNetUpdate();

	UE_LOG(LogTemp, Warning, TEXT("%s: fertility cooldown ended"), *GetOwner()->GetName());
}

FText UPangeaBreedableComponent::GetInheritableStatsText() const
{
	const UPangeaBreedingFragment* const BreedingFragment = GetBreedingFragment();
	if (BreedingFragment == nullptr)
	{
		return FText::GetEmpty();
	}

	TArray<FText> Stats;

	for (const FPangeaInheritedStatRule& Rule : BreedingFragment->InheritedStatRules)
	{
		if (Rule.StatTag.IsValid())
		{
			// The last tag segment is the stat's name, for example "Health".
			const FString TagName = Rule.StatTag.ToString();
			int32 LastDot = INDEX_NONE;
			TagName.FindLastChar(TEXT('.'), LastDot);
			Stats.Add(FText::Format(NSLOCTEXT("PangeaBreeding", "StatValue", "{0} {1}"),
				FText::FromString(TagName.RightChop(LastDot + 1)),
				FText::AsNumber(FMath::RoundToInt(GetInheritedSourceValue(Rule.StatType, Rule.StatTag)))));
		}
	}

	return FText::Join(FText::FromString(TEXT("   ")), Stats);
}

FParentSnapshot UPangeaBreedableComponent::BuildParentSnapshot() const
{
	FParentSnapshot Snapshot;

	if (const UPangeaCreatureDefinition* Definition = GetCreatureDefinition())
	{
		Snapshot.SpeciesID = Definition->SpeciesId;
	}

	Snapshot.CreatureId = GetCreatureId();
	Snapshot.Traits = GeneticTraits;
	Snapshot.ParentActor = GetOwner();
	Snapshot.VisualData = CollectMaterialGenetics();
	Snapshot.MaterialParams = Snapshot.VisualData;

	const UPangeaBreedingFragment* const BreedingFragment = GetBreedingFragment();
	AActor* const Owner = GetOwner();
	if (BreedingFragment == nullptr || Owner == nullptr)
	{
		return Snapshot;
	}

	// GAS inheritance does not depend on a skeletal mesh or a material slot.
	for (const FPangeaInheritedStatRule& Rule : BreedingFragment->InheritedStatRules)
	{
		const float Value = GetInheritedSourceValue(Rule.StatType, Rule.StatTag);

		switch (Rule.StatType)
		{
			case EPangeaInheritedStatType::Statistic:
				Snapshot.InheritedStatistics.Add(Rule.StatTag, Value);
				break;
			case EPangeaInheritedStatType::PrimaryAttribute:
				Snapshot.InheritedPrimaryAttributes.Add(Rule.StatTag, Value);
				break;
			case EPangeaInheritedStatType::Attribute:
				Snapshot.InheritedAttributes.Add(Rule.StatTag, Value);
				break;
		}
	}

	USkeletalMeshComponent* const Mesh = Owner->FindComponentByClass<USkeletalMeshComponent>();
	if (Mesh == nullptr)
	{
		return Snapshot;
	}

	const int32 SlotIndex = BreedingFragment->InheritanceMaterialSlot;
	if (SlotIndex < 0 || SlotIndex >= Mesh->GetNumMaterials())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: Invalid slot index %d for species %s"), *Owner->GetName(), SlotIndex, *GetNameSafe(BreedingFragment));
		return Snapshot;
	}

	UMaterialInterface* const Mat = Mesh->GetMaterial(SlotIndex);
	if (Mat == nullptr)
	{
		return Snapshot;
	}

	const TArray<FMaterialColorGeneticGroup>& ColorGroups =
		BreedingFragment->MaterialColorGroups.Num() > 0 ? BreedingFragment->MaterialColorGroups : BreedingFragment->MaterialGeneticGroups;

	for (const FMaterialColorGeneticGroup& Group : ColorGroups)
	{
		for (const FName& Param : Group.ParameterNames)
		{
			FMaterialParameterInfo Info(Param);
			FLinearColor Value = FLinearColor::White;
			Mat->GetVectorParameterValue(Info, Value);
			Snapshot.MaterialParams.Add(Param, Value);
		}
	}

	for (const FMaterialScalarGeneticGroup& Group : BreedingFragment->MaterialScalarGroups)
	{
		for (const FName& Param : Group.ParameterNames)
		{
			float Value = 0.f;
			if (Mat->GetScalarParameterValue(Param, Value))
			{
				Snapshot.ScalarParams.Add(Param, Value);
			}
		}
	}

	return Snapshot;
}

APangeaEggActor* UPangeaBreedableComponent::BreedWith(UPangeaBreedableComponent* OtherParent, UPangeaBreedingStableComponent* Stable)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority() || !IsValid(OtherParent) || !IsValid(Stable) || OtherParent == this
		|| !IPDBreedableInterface::Execute_IsFertile(this) || !IPDBreedableInterface::Execute_IsFertile(OtherParent))
	{
		return nullptr;
	}

	const FParentSnapshot MySnapshot = BuildParentSnapshot();
	const FParentSnapshot OtherSnapshot = OtherParent->BuildParentSnapshot();
	if (MySnapshot.SpeciesID != OtherSnapshot.SpeciesID)
	{
		return nullptr;
	}

	APangeaEggActor* const Egg = Gender == ECreatureGender::Male ? Stable->TryBreed(this, OtherParent) : Stable->TryBreed(OtherParent, this);
	if (Egg != nullptr)
	{
		OnBred.Broadcast(Egg, OtherParent->GetOwner());
	}

	return Egg;
}

void UPangeaBreedableComponent::PullAttributesIntoTraits_Implementation(FGeneticTraitSet& InOutTraits) const
{
}

void UPangeaBreedableComponent::SetInheritedStatProfile(
	const FPangeaInheritedStatProfile& NewProfile, const bool bApplyImmediately, TSubclassOf<UGameplayEffect> ApplicationEffect)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	InheritedStatProfile = NewProfile;
	InheritedStatsApplicationEffect = ApplicationEffect;
	GetOwner()->ForceNetUpdate();

	if (bApplyImmediately)
	{
		ApplyInheritedStatProfile();
	}
}

void UPangeaBreedableComponent::ApplyInheritedStatProfile()
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	UAbilitySystemComponent* const ASC = GetOwnerAbilitySystemComponent();
	if (InheritedStatsEffectHandle.IsValid() && ASC != nullptr && InheritedStatProfile.IsEmpty())
	{
		ASC->RemoveActiveGameplayEffect(InheritedStatsEffectHandle);
		InheritedStatsEffectHandle.Invalidate();
	}

	if (InheritedStatProfile.IsEmpty())
	{
		return;
	}

	if (ACFAttributes == nullptr && GetOwner() != nullptr)
	{
		ACFAttributes = GetOwner()->FindComponentByClass<UACFGASStatisticsComponent>();
	}

	const UPangeaBreedingFragment* const BreedingFragment = GetBreedingFragment();
	TSubclassOf<UGameplayEffect> Effect = InheritedStatsApplicationEffect;
	if (!Effect && BreedingFragment != nullptr)
	{
		Effect = BreedingFragment->InheritedStatsGameplayEffect;
	}

	if (ASC == nullptr || !Effect)
	{
		return;
	}

	if (Effect.GetDefaultObject()->DurationPolicy != EGameplayEffectDurationType::Infinite)
	{
		UE_LOG(LogTemp,
			Error,
			TEXT("Inherited stats on %s require an Infinite GameplayEffect; instant effects cannot be safely reapplied after load."),
			*GetNameSafe(GetOwner()));
		return;
	}

	if (InheritedStatsEffectHandle.IsValid())
	{
		ASC->RemoveActiveGameplayEffect(InheritedStatsEffectHandle);
		InheritedStatsEffectHandle.Invalidate();
	}

	FAttributesSetModifier Modifier;
	Modifier.GEModifierType = EGEType::ESetByCallerFromConfig;
	Modifier.GameplayEffectModifier = Effect;

	AppliedStatShare = GetStatShare(GetGrowthFragment(), GetGrowth());

	for (const FPangeaInheritedStatValue& Value : InheritedStatProfile.Values)
	{
		const float Amount = Value.Value * AppliedStatShare;

		switch (Value.StatType)
		{
			case EPangeaInheritedStatType::Statistic:
				Modifier.StatisticsMod.Add(FStatisticsModifier(Value.StatTag, EModifierType::EAdditive, Amount, 0.f));
				break;

			case EPangeaInheritedStatType::PrimaryAttribute:
				Modifier.PrimaryAttributesMod.Add(FAttributeModifier(Value.StatTag, EModifierType::EAdditive, Amount));
				break;

			case EPangeaInheritedStatType::Attribute:
				Modifier.AttributesMod.Add(FAttributeModifier(Value.StatTag, EModifierType::EAdditive, Amount));
				break;
		}
	}

	if (Modifier.PrimaryAttributesMod.Num() == 0 && Modifier.AttributesMod.Num() == 0 && Modifier.StatisticsMod.Num() == 0)
	{
		return;
	}

	InheritedStatsEffectHandle = UARSFunctionLibrary::CreateAndApplyGameplayEffectFromAttributeModifier(Modifier, ASC);
	UE_LOG(LogTemp,
		Warning,
		TEXT("[BreedingStats] Applied inherited profile to %s Primary=%d Secondary=%d Statistics=%d Effect=%s"),
		*GetNameSafe(GetOwner()),
		Modifier.PrimaryAttributesMod.Num(),
		Modifier.AttributesMod.Num(),
		Modifier.StatisticsMod.Num(),
		*GetNameSafe(Effect.Get()));
}

void UPangeaBreedableComponent::OnComponentLoaded()
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(FertilityCooldownTimerHandle);
		GetWorld()->GetTimerManager().ClearTimer(FertilityTickTimerHandle);
	}

	if (BreedingStateVersion > 1)
	{
		UE_LOG(
			LogTemp, Error, TEXT("Unsupported breeding save version %d on %s; state was not reinitialized."), BreedingStateVersion, *GetNameSafe(GetOwner()));
		return;
	}

	if (BreedingStateVersion == 0)
	{
		UE_LOG(LogTemp,
			Warning,
			TEXT("Legacy breeding record on %s: unsaved historical gender/cooldown/identity cannot be recovered; retaining available defaults."),
			*GetNameSafe(GetOwner()));
	}

	BreedingStateVersion = 1;
	EnsureFallbackIdentity();
	AssignGenderFromDefinition(false);
	ResumeFertilityCooldown();

	// ACF normalizes current resources when maxima change. On load those currents
	// are saved absolute values, not ratios against the fresh actor's baseline.
	UAbilitySystemComponent* const ASC = GetOwnerAbilitySystemComponent();
	TArray<TPair<FGameplayAttribute, float>> SavedResources;

	if (ASC != nullptr && GetOwner() != nullptr && GetOwner()->HasAuthority())
	{
		for (const FPangeaInheritedStatValue& Value : InheritedStatProfile.Values)
		{
			FStatisticsConfig Config;

			if (Value.StatType == EPangeaInheritedStatType::Statistic && UARSFunctionLibrary::TryGetStatisticFromSetByCallerTag(Value.StatTag, Config)
				&& ASC->HasAttributeSetForAttribute(Config.CurrentStatAttribute))
			{
				SavedResources.Emplace(Config.CurrentStatAttribute, ASC->GetNumericAttribute(Config.CurrentStatAttribute));
			}
		}
	}

	ApplyInheritedStatProfile();

	for (const TPair<FGameplayAttribute, float>& Resource : SavedResources)
	{
		ASC->SetNumericAttributeBase(Resource.Key, Resource.Value); // AttributeSet performs its normal clamping.
	}

	ApplyInheritedAppearance();
	StartGrowing();
	GetOwner()->ForceNetUpdate();
}

void UPangeaBreedableComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AACFCharacter* Character = Cast<AACFCharacter>(GetOwner()))
	{
		Character->OnCharacterFullyInitialized.RemoveDynamic(this, &UPangeaBreedableComponent::ApplyInheritedStatProfile);
		if (UACFCharacterInitializerComponent* Initializer = Character->GetInitializerComponent())
		{
			Initializer->OnAppearanceChanged.RemoveDynamic(this, &UPangeaBreedableComponent::HandleAppearanceChanged);
		}
	}

	if (GetWorld() != nullptr)
	{
		GetWorld()->GetTimerManager().ClearTimer(FertilityCooldownTimerHandle);
		GetWorld()->GetTimerManager().ClearTimer(FertilityTickTimerHandle);
		GetWorld()->GetTimerManager().ClearTimer(GrowthTimer);
	}

	if (InheritedStatsEffectHandle.IsValid())
	{
		if (UAbilitySystemComponent* ASC = GetOwnerAbilitySystemComponent())
		{
			ASC->RemoveActiveGameplayEffect(InheritedStatsEffectHandle);
		}
	}

	InheritedStatsEffectHandle.Invalidate();
	Super::EndPlay(EndPlayReason);
}

void UPangeaBreedableComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UPangeaBreedableComponent, Gender);
	DOREPLIFETIME(UPangeaBreedableComponent, bIsFertile);
	DOREPLIFETIME(UPangeaBreedableComponent, bIsOnFertilityCooldown);
	DOREPLIFETIME(UPangeaBreedableComponent, FertilityCooldownRemaining);
	DOREPLIFETIME(UPangeaBreedableComponent, GeneticTraits);
	DOREPLIFETIME(UPangeaBreedableComponent, InheritedStatProfile);
	DOREPLIFETIME(UPangeaBreedableComponent, InheritedAppearance);
	DOREPLIFETIME(UPangeaBreedableComponent, ParentAId);
	DOREPLIFETIME(UPangeaBreedableComponent, ParentBId);
	DOREPLIFETIME(UPangeaBreedableComponent, FallbackCreatureId);
}

FGuid UPangeaBreedableComponent::GetCreatureId() const
{
	if (const IPDCreatureIdentityInterface* Identity = Cast<IPDCreatureIdentityInterface>(GetOwner()))
	{
		return Identity->GetCreatureId_Implementation();
	}

	return FallbackCreatureId;
}

void UPangeaBreedableComponent::EnsureFallbackIdentity()
{
	if (GetOwner() != nullptr && GetOwner()->HasAuthority() && Cast<IPDCreatureIdentityInterface>(GetOwner()) == nullptr && !FallbackCreatureId.IsValid())
	{
		FallbackCreatureId = FGuid::NewGuid();
	}
}

float UPangeaBreedableComponent::GetFertilityCooldownRemaining() const
{
	if (GetOwner() != nullptr && GetOwner()->HasAuthority() && GetWorld() != nullptr && GetWorld()->GetTimerManager().TimerExists(FertilityCooldownTimerHandle))
	{
		return FMath::Max(0.f, GetWorld()->GetTimerManager().GetTimerRemaining(FertilityCooldownTimerHandle));
	}

	return bIsOnFertilityCooldown && FMath::IsFinite(FertilityCooldownRemaining) ? FMath::Max(0.f, FertilityCooldownRemaining) : 0.f;
}

void UPangeaBreedableComponent::ResumeFertilityCooldown()
{
	if (GetWorld() == nullptr || GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(FertilityCooldownTimerHandle);
	Timers.ClearTimer(FertilityTickTimerHandle);

	if (bIsOnFertilityCooldown && FMath::IsFinite(FertilityCooldownRemaining) && FertilityCooldownRemaining > 0.f)
	{
		Timers.SetTimer(FertilityCooldownTimerHandle, this, &UPangeaBreedableComponent::EndFertilityCooldown, FertilityCooldownRemaining, false);
		Timers.SetTimer(FertilityTickTimerHandle, this, &UPangeaBreedableComponent::UpdateFertilityCooldown, 1.f, true);
	}
	else
	{
		bIsOnFertilityCooldown = false;
		FertilityCooldownRemaining = 0.f;
	}

	OnRep_Fertility();
}

void UPangeaBreedableComponent::OnComponentSaved()
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority() || BreedingStateVersion > 1)
	{
		return;
	}

	EnsureFallbackIdentity();
	// ALS saves the world on a worker thread and the timer manager asserts off the game thread; there, keep the value
	// UpdateFertilityCooldown refreshes every second.
	if (IsInGameThread())
	{
		FertilityCooldownRemaining = GetFertilityCooldownRemaining();
	}
	BreedingStateVersion = 1;
}

void UPangeaBreedableComponent::OnRep_Fertility()
{
	OnFertilityStateChanged.Broadcast(IsFertile_Implementation());
	OnFertilityCooldownTick.Broadcast(FertilityCooldownRemaining);
}

void UPangeaBreedableComponent::SetBirthState(
	const FGeneticTraitSet& Traits, ECreatureGender InGender, const FPangeaInheritedAppearance& Appearance, FGuid InParentAId, FGuid InParentBId)
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	GeneticTraits = Traits;
	Gender = InGender;
	InheritedAppearance = Appearance;
	ParentAId = InParentAId;
	ParentBId = InParentBId;
	ApplyInheritedAppearance();
	GetOwner()->ForceNetUpdate();
}

void UPangeaBreedableComponent::OnRep_InheritedAppearance()
{
	ApplyInheritedAppearance();
}

void UPangeaBreedableComponent::HandleAppearanceChanged(UACFCharacterDataAsset* Profile)
{
	ApplyInheritedAppearance();
}

void UPangeaBreedableComponent::ApplyInheritedAppearance()
{
	if (InheritedAppearance.IsEmpty() || GetOwner() == nullptr)
	{
		return;
	}

	USkeletalMeshComponent* const Mesh = GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
	if (Mesh == nullptr || InheritedAppearance.MaterialSlot < 0 || InheritedAppearance.MaterialSlot >= Mesh->GetNumMaterials())
	{
		return;
	}

	UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(InheritedAppearance.MaterialSlot));
	if (MID == nullptr)
	{
		MID = Mesh->CreateAndSetMaterialInstanceDynamic(InheritedAppearance.MaterialSlot);
	}

	if (MID == nullptr)
	{
		return;
	}

	for (const FPangeaInheritedColor& Color : InheritedAppearance.Colors)
	{
		MID->SetVectorParameterValue(Color.Parameter, Color.Value);
	}

	for (const FPangeaInheritedScalar& Scalar : InheritedAppearance.Scalars)
	{
		MID->SetScalarParameterValue(Scalar.Parameter, Scalar.Value);
	}
}

TMap<FName, FLinearColor> UPangeaBreedableComponent::CollectMaterialGenetics() const
{
	TMap<FName, FLinearColor> Out;

	const UPangeaBreedingFragment* const BreedingFragment = GetBreedingFragment();
	if (BreedingFragment == nullptr || !BreedingFragment->bInheritParentMaterials)
	{
		return Out;
	}

	USkeletalMeshComponent* const Mesh = GetOwner() != nullptr ? GetOwner()->FindComponentByClass<USkeletalMeshComponent>() : nullptr;
	if (Mesh == nullptr)
	{
		return Out;
	}

	const int32 SlotIndex = BreedingFragment->InheritanceMaterialSlot;
	if (SlotIndex < 0 || SlotIndex >= Mesh->GetNumMaterials())
	{
		return Out;
	}

	UMaterialInterface* const Mat = Mesh->GetMaterial(SlotIndex);
	if (Mat == nullptr)
	{
		return Out;
	}

	const TArray<FMaterialColorGeneticGroup>& ColorGroups =
		BreedingFragment->MaterialColorGroups.Num() > 0 ? BreedingFragment->MaterialColorGroups : BreedingFragment->MaterialGeneticGroups;

	for (const FMaterialColorGeneticGroup& Group : ColorGroups)
	{
		for (const FName& Param : Group.ParameterNames)
		{
			FLinearColor Value;

			if (Mat->GetVectorParameterValue(Param, Value))
			{
				Out.Add(Param, Value);
			}
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("CollectMaterialGenetics: %d params from %s (slot %d)"), Out.Num(), *GetOwner()->GetName(), SlotIndex);

	return Out;
}

UPangeaCreatureDefinition* UPangeaBreedableComponent::GetCreatureDefinition() const
{
	const AActor* const Owner = GetOwner();
	if (Owner == nullptr || !Owner->GetClass()->ImplementsInterface(UPDDefinitionProviderInterface::StaticClass()))
	{
		return nullptr;
	}

	return IPDDefinitionProviderInterface::Execute_GetCreatureDefinition(Owner);
}

const UPangeaBreedingFragment* UPangeaBreedableComponent::GetBreedingFragment() const
{
	UPangeaCreatureDefinition* const Definition = GetCreatureDefinition();
	return Definition != nullptr ? Definition->GetFragment<UPangeaBreedingFragment>() : nullptr;
}

float UPangeaBreedableComponent::GetInheritedSourceValue(const EPangeaInheritedStatType StatType, const FGameplayTag& StatTag) const
{
	UAbilitySystemComponent* const ASC = GetOwnerAbilitySystemComponent();
	if (ASC == nullptr || !StatTag.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("[BreedingStats] Missing ASC or invalid tag on %s for tag=%s"), *GetNameSafe(GetOwner()), *StatTag.ToString());
		return 0.f;
	}

	switch (StatType)
	{
		case EPangeaInheritedStatType::Statistic:
		{
			FStatisticsConfig StatConfig;

			if (!UARSFunctionLibrary::TryGetStatisticFromSetByCallerTag(StatTag, StatConfig))
			{
				UE_LOG(LogTemp, Warning, TEXT("[BreedingStats] Failed to resolve statistic tag %s"), *StatTag.ToString());
				return 0.f;
			}

			bool bFound = false;
			const float Value = ASC->GetGameplayAttributeValue(StatConfig.MaxStatAttribute, bFound);
			UE_LOG(LogTemp, Warning, TEXT("[BreedingStats] Parent=%s Type=Statistic Tag=%s Value=%.2f"), *GetNameSafe(GetOwner()), *StatTag.ToString(), Value);

			return Value;
		}

		case EPangeaInheritedStatType::PrimaryAttribute:
		case EPangeaInheritedStatType::Attribute:
		{
			FGameplayAttribute Attribute;

			if (!UARSFunctionLibrary::TryGetAttributeFromSetByCallerTag(StatTag, Attribute))
			{
				UE_LOG(LogTemp, Warning, TEXT("[BreedingStats] Failed to resolve attribute tag %s"), *StatTag.ToString());
				return 0.f;
			}

			bool bFound = false;
			const float Value = ASC->GetGameplayAttributeValue(Attribute, bFound);
			UE_LOG(LogTemp,
				Warning,
				TEXT("[BreedingStats] Parent=%s Type=%s Tag=%s Value=%.2f"),
				*GetNameSafe(GetOwner()),
				StatType == EPangeaInheritedStatType::PrimaryAttribute ? TEXT("PrimaryAttribute") : TEXT("Attribute"),
				*StatTag.ToString(),
				Value);
			return Value;
		}

		default:
			return 0.f;
	}
}

UAbilitySystemComponent* UPangeaBreedableComponent::GetOwnerAbilitySystemComponent() const
{
	return UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
}

ECreatureGender UPangeaBreedableComponent::GetRandomGender()
{
	return FMath::RandBool() ? ECreatureGender::Male : ECreatureGender::Female;
}

// ------------------------------------------------------------
// ------------------------- GROWTH ---------------------------
// ------------------------------------------------------------

const UPangeaGrowthFragment* UPangeaBreedableComponent::GetGrowthFragment() const
{
	const UPangeaCreatureDefinition* const Definition = GetCreatureDefinition();
	return Definition != nullptr ? Definition->GetFragment<UPangeaGrowthFragment>() : nullptr;
}

float UPangeaBreedableComponent::GetGrowth() const
{
	const UPangeaGrowthFragment* const Fragment = GetGrowthFragment();
	return Fragment != nullptr ? FMath::Clamp(GrownSeconds / Fragment->SecondsToGrowUp, 0.0f, 1.0f) : 1.0f;
}

float UPangeaBreedableComponent::GetStatShare(const UPangeaGrowthFragment* const Fragment, const float Growth)
{
	return Fragment != nullptr ? FMath::Lerp(Fragment->BirthStatShare, 1.0f, FMath::Clamp(Growth, 0.0f, 1.0f)) : 1.0f;
}

void UPangeaBreedableComponent::StartGrowing()
{
	if (GetGrowthFragment() == nullptr || GetWorld() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	const float StepSeconds = 2.0f;
	GetWorld()->GetTimerManager().SetTimer(GrowthTimer, this, &UPangeaBreedableComponent::HandleGrowthTimer, StepSeconds, true);
	ApplyGrowth();
}

void UPangeaBreedableComponent::HandleGrowthTimer()
{
	const float KeeperScale = UPangeaStatLibrary::GetBreedingTimeScale(UGameplayStatics::GetPlayerPawn(this, 0));
	Grow(GetWorld()->GetTimerManager().GetTimerRate(GrowthTimer) / KeeperScale);
}

void UPangeaBreedableComponent::Grow(const float Seconds)
{
	const UPangeaGrowthFragment* const Fragment = GetGrowthFragment();
	const AACFCharacter* const Creature = Cast<AACFCharacter>(GetOwner());
	if (Fragment == nullptr || Creature == nullptr || !Creature->HasAuthority() || !Creature->IsAlive())
	{
		return;
	}

	GrownSeconds += FMath::Max(0.0f, Seconds);
	ApplyGrowth();

	if (GetGrowth() >= 1.0f)
	{
		BecomeAdult(*Fragment);
	}
}

void UPangeaBreedableComponent::ApplyGrowth()
{
	const UPangeaGrowthFragment* const Fragment = GetGrowthFragment();

	// Always computed from the growth itself: a loaded creature already has the size it was saved with.
	const UCapsuleComponent* const Capsule = GetOwner()->FindComponentByClass<UCapsuleComponent>();
	const float HeightBefore = Capsule != nullptr ? Capsule->GetScaledCapsuleHalfHeight() : 0.0f;
	GetOwner()->SetActorScale3D(FVector(FMath::Lerp(1.0f, Fragment->SizeWhenGrown, GetGrowth())));
	if (Capsule != nullptr)
	{
		// The scale works from the middle of the body; keep the feet on the ground.
		GetOwner()->AddActorWorldOffset(FVector(0.0, 0.0, Capsule->GetScaledCapsuleHalfHeight() - HeightBefore));
	}

	const float StatStep = 0.05f;
	if (!InheritedStatProfile.IsEmpty() && GetStatShare(Fragment, GetGrowth()) - AppliedStatShare >= StatStep)
	{
		ApplyInheritedStatProfile();
	}
}

UPangeaBreedableComponent* UPangeaBreedableComponent::SpawnCreature(
	UWorld& World, UPangeaCreatureDefinition& Definition, const FTransform& Transform, AActor* const Owner)
{
	UClass* const CreatureClass = Definition.CreatureClass.LoadSynchronous();
	if (CreatureClass == nullptr)
	{
		return nullptr;
	}

	FActorSpawnParameters Params;
	Params.Owner = Owner;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	Params.bDeferConstruction = true;
	AActor* const Creature = World.SpawnActor<AActor>(CreatureClass, Transform.GetLocation(), Transform.Rotator(), Params);
	if (Creature == nullptr)
	{
		return nullptr;
	}

	IPDDefinitionProviderInterface* const Provider = Cast<IPDDefinitionProviderInterface>(Creature);
	if (Provider != nullptr && !Provider->SetCreatureDefinition_Implementation(&Definition)
		&& Provider->GetCreatureDefinition_Implementation() != &Definition)
	{
		UE_LOG(LogTemp, Error, TEXT("Birth rejected: %s cannot accept definition %s before initialization."), *GetNameSafe(Creature), *Definition.GetName());
		Creature->Destroy();

		return nullptr;
	}

	Creature->FinishSpawning(FTransform(Transform.GetRotation(), Transform.GetLocation()));
	if (!IsValid(Creature) || Creature->IsActorBeingDestroyed())
	{
		return nullptr;
	}

	UPangeaBreedableComponent* const Breedable = Creature->FindComponentByClass<UPangeaBreedableComponent>();
	if (Breedable == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("Birth rejected: %s has no breedable component to retain inherited state."), *GetNameSafe(Creature));
		Creature->Destroy();
	}

	return Breedable;
}

void UPangeaBreedableComponent::BecomeAdult(const UPangeaGrowthFragment& Fragment)
{
	AACFCharacter* const Hatchling = Cast<AACFCharacter>(GetOwner());
	UClass* const AdultClass = Fragment.AdultDefinition != nullptr ? Fragment.AdultDefinition->CreatureClass.LoadSynchronous() : nullptr;
	const ACharacter* const AdultDefaults = AdultClass != nullptr ? Cast<ACharacter>(AdultClass->GetDefaultObject()) : nullptr;
	if (AdultDefaults == nullptr)
	{
		UE_LOG(LogTemp, Error, TEXT("%s cannot grow up: its growth fragment has no usable adult definition."), *GetNameSafe(Hatchling));
		GetWorld()->GetTimerManager().ClearTimer(GrowthTimer);
		return;
	}

	// Same feet, taller body. The hatchling must not push the adult aside.
	const float Rise = AdultDefaults->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Hatchling->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FTransform Transform(Hatchling->GetActorRotation(), Hatchling->GetActorLocation() + FVector(0.0, 0.0, Rise));
	Hatchling->SetActorEnableCollision(false);
	UPangeaBreedableComponent* const Adult = SpawnCreature(*GetWorld(), *Fragment.AdultDefinition, Transform, Hatchling->GetOwner());
	if (Adult == nullptr)
	{
		// The timer tries again.
		Hatchling->SetActorEnableCollision(true);
		return;
	}

	Adult->SetBirthState(GeneticTraits, Gender, InheritedAppearance, ParentAId, ParentBId);
	Adult->RaiseStatsTo(InheritedStatProfile, Fragment.AdultStatsEffect);
	Adult->EaseToFullSize();

	const APlayerController* const Player = GetWorld()->GetFirstPlayerController();
	APawn* const Keeper = Player != nullptr ? Player->GetPawn() : nullptr;
	APDDinosaurBase* const AdultCreature = Cast<APDDinosaurBase>(Adult->GetOwner());
	if (Fragment.bTameWhenGrown && AdultCreature != nullptr)
	{
		if (IPDTameableInterface* const Tameable = Cast<IPDTameableInterface>(AdultCreature->FindComponentByInterface(UPDTameableInterface::StaticClass())))
		{
			Tameable->BecomeTame(Keeper);

			// It lives where it grew up until the player takes it along. It keeps the place its egg already had.
			AdultCreature->SetAtStable(true, AdultCreature->GetActorLocation());
		}
	}

	if (Keeper != nullptr)
	{
		const float MessageSeconds = 5.0f;
		UPangeaProgressionLibrary::ShowNotification(Keeper,
			FText::Format(NSLOCTEXT("PangeaBreeding", "GrownUp", "Your {0} is fully grown and lives at the stable"),
				AdultCreature != nullptr ? AdultCreature->GetCharacterName() : FText::GetEmpty()),
			MessageSeconds);
	}

	UE_LOG(LogTemp, Log, TEXT("%s grew up into %s"), *GetNameSafe(Hatchling), *GetNameSafe(Adult->GetOwner()));
	Hatchling->Destroy();
}

void UPangeaBreedableComponent::RaiseStatsTo(const FPangeaInheritedStatProfile& Totals, const TSubclassOf<UGameplayEffect> ApplicationEffect)
{
	// Without its own effect the profile would fall back to the one that replaces the stats, with the bonus as the total.
	if (!ApplicationEffect)
	{
		return;
	}

	FPangeaInheritedStatProfile Bonus = Totals;
	for (FPangeaInheritedStatValue& Value : Bonus.Values)
	{
		Value.Value = FMath::Max(0.0f, Value.Value - GetInheritedSourceValue(Value.StatType, Value.StatTag));
	}
	SetInheritedStatProfile(Bonus, true, ApplicationEffect);
}

void UPangeaBreedableComponent::EaseToFullSize()
{
	USkeletalMeshComponent* const Mesh = GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
	if (Mesh == nullptr)
	{
		return;
	}

	const float StepSeconds = 1.0f / 60.0f;
	if (!GrowthTimer.IsValid())
	{
		FullMeshScale = Mesh->GetRelativeScale3D();
		GetWorld()->GetTimerManager().SetTimer(GrowthTimer, this, &UPangeaBreedableComponent::EaseToFullSize, StepSeconds, true);
	}

	// Close to the hatchling's last size. A small overshoot makes the last growth spurt visible.
	const float StartSize = 0.78f;
	const float EaseSeconds = 1.5f;
	SizeEase = FMath::Min(1.0f, SizeEase + StepSeconds / EaseSeconds);
	const float Overshoot = 0.08f * FMath::Sin(SizeEase * UE_PI);
	Mesh->SetRelativeScale3D(FullMeshScale * (FMath::InterpEaseOut(StartSize, 1.0f, SizeEase, 2.0f) + Overshoot));

	if (SizeEase >= 1.0f)
	{
		GetWorld()->GetTimerManager().ClearTimer(GrowthTimer);
	}
}
