#include "Components/PangeaTrackEmitterComponent.h"

#include "Engine/Engine.h"
#include "Net/UnrealNetwork.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

#include "Actors/ACFCharacter.h"
#include "Actors/PangeaHuntClueActor.h"
#include "ARSFunctionLibrary.h"
#include "Components/ACFCharacterMovementComponent.h"
#include "Data/ACFCharacterInitializerComponent.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Definitions/PangeaHuntingFragment.h"
#include "Interfaces/PDDefinitionProviderInterface.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "Settings/PangeaHuntingSettings.h"
#include "Skill/PangeaTrackingLibrary.h"

namespace PangeaHuntingDefaults
{
static constexpr float TrackZOffset = 5.f;
} // namespace PangeaHuntingDefaults

namespace PangeaHuntingDebug
{
static int32 TrackDebugMessageKey = 460100;
} // namespace PangeaHuntingDebug

UPangeaTrackEmitterComponent::UPangeaTrackEmitterComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UPangeaTrackEmitterComponent::BeginPlay()
{
	Super::BeginPlay();

	ResolveHuntingRules(nullptr);

	// ACF gives a client its definition later, and an ACF spawner can replace it after the creature was spawned.
	UACFCharacterInitializerComponent* const Initializer = GetOwner() != nullptr ? GetOwner()->FindComponentByClass<UACFCharacterInitializerComponent>() : nullptr;
	if (Initializer != nullptr)
	{
		Initializer->OnInitializationCompleted.AddUniqueDynamic(this, &UPangeaTrackEmitterComponent::ResolveHuntingRules);
	}

	LastTrackLocation = GetOwner() != nullptr ? GetOwner()->GetActorLocation() : FVector::ZeroVector;

	if (GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		SetComponentTickEnabled(false);
	}

	PrintDebugMessage(FString::Printf(TEXT("Track emitter ready on %s. Config=%s"),
						  *GetNameSafe(GetOwner()),
						  HuntingRules != nullptr ? *GetNameSafe(HuntingRules) : TEXT("FallbackDefaults")),
		FColor::Yellow,
		true);

	if (AActor* Owner = GetOwner())
	{
		PrintDebugMessage(FString::Printf(TEXT("Injection confirmed on %s. Authority=%s Replicates=%s"),
							  *GetNameSafe(Owner),
							  Owner->HasAuthority() ? TEXT("true") : TEXT("false"),
							  GetIsReplicated() ? TEXT("true") : TEXT("false")),
			FColor::Cyan,
			true);
	}
}

void UPangeaTrackEmitterComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AActor* const Owner = GetOwner();
	UWorld* const World = GetWorld();
	if (Owner == nullptr || World == nullptr || !Owner->HasAuthority())
	{
		return;
	}

	if (HuntingRules != nullptr && !HuntingRules->bLeavesTracks)
	{
		return;
	}

	if (!bRuntimeTrackEmissionEnabled)
	{
		return;
	}

	const float CurrentTimeSeconds = World->GetTimeSeconds();
	RemoveExpiredTracks(CurrentTimeSeconds);

	const FVector CurrentLocation = Owner->GetActorLocation();
	const float CurrentSpeed = Owner->GetVelocity().Size2D();
	if (!ShouldEmitTrack(CurrentLocation, CurrentSpeed))
	{
		DebugWhyTrackWasSkipped(CurrentLocation, CurrentSpeed, CurrentTimeSeconds);
		return;
	}

	TrackPoints.Add(BuildTrackPoint(CurrentTimeSeconds));
	LastTrackLocation = CurrentLocation;
	bNextTrackIsLeft = !bNextTrackIsLeft;
	PrintDebugMessage(FString::Printf(TEXT("%s emitted track #%d at speed %.1f"), *GetNameSafe(Owner), TrackPoints.Num(), CurrentSpeed), FColor::Orange);

	if (TrackPoints.Last().ClueType != EHuntClueType::Footprint)
	{
		SpawnSpecialClueActor(TrackPoints.Last());
		LastSpecialClueTime = CurrentTimeSeconds;
	}

	const int32 MaxTrackPoints = HuntingRules != nullptr ? HuntingRules->MaxTrackPoints : GetDefaultMaxTrackPoints();
	if (TrackPoints.Num() > MaxTrackPoints)
	{
		const int32 ExcessTrackCount = TrackPoints.Num() - MaxTrackPoints;
		TrackPoints.RemoveAt(0, ExcessTrackCount, EAllowShrinking::No);
	}

	Owner->ForceNetUpdate();
}

void UPangeaTrackEmitterComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Feature deactivation must remove this emitter's transient clues too, not
	// leave interactable clue actors alive until their independent lifespan expires.
	for (const TWeakObjectPtr<APangeaHuntClueActor>& Clue : SpawnedClues)
	{
		if (Clue.IsValid())
		{
			Clue->Destroy();
		}
	}

	SpawnedClues.Empty();
	Super::EndPlay(EndPlayReason);
}

void UPangeaTrackEmitterComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UPangeaTrackEmitterComponent, TrackPoints);
	DOREPLIFETIME(UPangeaTrackEmitterComponent, bTrackSetIdentified);
	DOREPLIFETIME(UPangeaTrackEmitterComponent, bFootprintsIdentified);
	DOREPLIFETIME(UPangeaTrackEmitterComponent, bBloodIdentified);
	DOREPLIFETIME(UPangeaTrackEmitterComponent, bBrokenFoliageIdentified);
	DOREPLIFETIME(UPangeaTrackEmitterComponent, bEatenFoodIdentified);
	DOREPLIFETIME(UPangeaTrackEmitterComponent, bDroppingsIdentified);
	DOREPLIFETIME(UPangeaTrackEmitterComponent, bRuntimeTrackEmissionEnabled);
}

float UPangeaTrackEmitterComponent::GetRevealRadius() const
{
	return HuntingRules != nullptr ? HuntingRules->RevealRadius : GetDefaultRevealRadius();
}

bool UPangeaTrackEmitterComponent::IsClueTypeIdentified(const EHuntClueType ClueType) const
{
	switch (ClueType)
	{
		case EHuntClueType::Footprint:
			return bFootprintsIdentified;
		case EHuntClueType::Blood:
			return bBloodIdentified;
		case EHuntClueType::BrokenFoliage:
			return bBrokenFoliageIdentified;
		case EHuntClueType::EatenFood:
			return bEatenFoodIdentified;
		case EHuntClueType::Droppings:
			return bDroppingsIdentified;
		default:
			return false;
	}
}

void UPangeaTrackEmitterComponent::MarkTrackSetIdentified(AActor* Identifier)
{
	const bool bFootprintChanged = HasTrackType(EHuntClueType::Footprint) && SetClueTypeIdentified(EHuntClueType::Footprint);
	const bool bBloodChanged = HasTrackType(EHuntClueType::Blood) && SetClueTypeIdentified(EHuntClueType::Blood);
	const bool bBrokenFoliageChanged = HasTrackType(EHuntClueType::BrokenFoliage) && SetClueTypeIdentified(EHuntClueType::BrokenFoliage);
	const bool bEatenFoodChanged = HasTrackType(EHuntClueType::EatenFood) && SetClueTypeIdentified(EHuntClueType::EatenFood);
	const bool bDroppingsChanged = HasTrackType(EHuntClueType::Droppings) && SetClueTypeIdentified(EHuntClueType::Droppings);
	const bool bChanged = bFootprintChanged || bBloodChanged || bBrokenFoliageChanged || bEatenFoodChanged || bDroppingsChanged;

	if (!bChanged && bTrackSetIdentified)
	{
		return;
	}

	bTrackSetIdentified = true;

	if (bFootprintChanged)
	{
		OnTrackTypeIdentified.Broadcast(this, EHuntClueType::Footprint, Identifier);
	}

	if (bBloodChanged)
	{
		OnTrackTypeIdentified.Broadcast(this, EHuntClueType::Blood, Identifier);
	}

	if (bBrokenFoliageChanged)
	{
		OnTrackTypeIdentified.Broadcast(this, EHuntClueType::BrokenFoliage, Identifier);
	}

	if (bEatenFoodChanged)
	{
		OnTrackTypeIdentified.Broadcast(this, EHuntClueType::EatenFood, Identifier);
	}

	if (bDroppingsChanged)
	{
		OnTrackTypeIdentified.Broadcast(this, EHuntClueType::Droppings, Identifier);
	}

	OnTrackSetIdentified.Broadcast(this, Identifier);

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void UPangeaTrackEmitterComponent::MarkClueTypeIdentified(const EHuntClueType ClueType, AActor* Identifier)
{
	const bool bPrimaryChanged = SetClueTypeIdentified(ClueType);
	const bool bFootprintChanged = (ClueType == EHuntClueType::Blood || ClueType == EHuntClueType::BrokenFoliage) && HasTrackType(EHuntClueType::Footprint)
		&& SetClueTypeIdentified(EHuntClueType::Footprint);
	const bool bChanged = bPrimaryChanged || bFootprintChanged;

	if (!bChanged)
	{
		return;
	}

	bTrackSetIdentified = bFootprintsIdentified || bBloodIdentified || bBrokenFoliageIdentified || bEatenFoodIdentified || bDroppingsIdentified;

	UPangeaProgressionLibrary::AwardExperience(
		Identifier, GetDefault<UPangeaHuntingSettings>()->IdentifyExperience, NSLOCTEXT("PangeaHunting", "Tracking", "Tracking"));
	UPangeaTrackingLibrary::PracticeTracking(Identifier);

	if (bPrimaryChanged)
	{
		OnTrackTypeIdentified.Broadcast(this, ClueType, Identifier);
	}

	if (bFootprintChanged)
	{
		OnTrackTypeIdentified.Broadcast(this, EHuntClueType::Footprint, Identifier);
	}

	if (bTrackSetIdentified)
	{
		OnTrackSetIdentified.Broadcast(this, Identifier);
	}

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void UPangeaTrackEmitterComponent::SetTrackEmissionEnabled(const bool bEnabled)
{
	if (bRuntimeTrackEmissionEnabled == bEnabled)
	{
		return;
	}

	bRuntimeTrackEmissionEnabled = bEnabled;

	if (AActor* Owner = GetOwner())
	{
		Owner->ForceNetUpdate();
	}
}

void UPangeaTrackEmitterComponent::SetAuthoredTracks(TArray<FHuntTrackPoint> InTrackPoints)
{
	TrackPoints = MoveTemp(InTrackPoints);
	SetTrackEmissionEnabled(false);
}

void UPangeaTrackEmitterComponent::SetHiddenUntilRevealed(const bool bHidden)
{
	bHiddenUntilRevealed = bHidden;
}

bool UPangeaTrackEmitterComponent::IsHiddenUntilRevealed() const
{
	return bHiddenUntilRevealed;
}

float UPangeaTrackEmitterComponent::GetDefaultMinDistanceBetweenTracks()
{
	return GetDefault<UPangeaHuntingSettings>()->TrackDistance;
}

float UPangeaTrackEmitterComponent::GetDefaultMinSpeedToLeaveTracks()
{
	return GetDefault<UPangeaHuntingSettings>()->TrackSpeed;
}

float UPangeaTrackEmitterComponent::GetDefaultTrackLifetime()
{
	return GetDefault<UPangeaHuntingSettings>()->TrackSeconds;
}

int32 UPangeaTrackEmitterComponent::GetDefaultMaxTrackPoints()
{
	return GetDefault<UPangeaHuntingSettings>()->MaxTracks;
}

float UPangeaTrackEmitterComponent::GetDefaultRevealRadius()
{
	return GetDefault<UPangeaHuntingSettings>()->TrackRevealRange;
}

float UPangeaTrackEmitterComponent::GetDefaultTrackZOffset()
{
	return PangeaHuntingDefaults::TrackZOffset;
}

void UPangeaTrackEmitterComponent::OnRep_TrackPoints()
{
}

void UPangeaTrackEmitterComponent::OnRep_TrackSetIdentified()
{
	if (bTrackSetIdentified)
	{
		OnTrackSetIdentified.Broadcast(this, nullptr);
	}
}

void UPangeaTrackEmitterComponent::OnRep_TrackIdentificationState()
{
	if (bFootprintsIdentified)
	{
		OnTrackTypeIdentified.Broadcast(this, EHuntClueType::Footprint, nullptr);
	}

	if (bBloodIdentified)
	{
		OnTrackTypeIdentified.Broadcast(this, EHuntClueType::Blood, nullptr);
	}

	if (bBrokenFoliageIdentified)
	{
		OnTrackTypeIdentified.Broadcast(this, EHuntClueType::BrokenFoliage, nullptr);
	}

	if (bEatenFoodIdentified)
	{
		OnTrackTypeIdentified.Broadcast(this, EHuntClueType::EatenFood, nullptr);
	}

	if (bDroppingsIdentified)
	{
		OnTrackTypeIdentified.Broadcast(this, EHuntClueType::Droppings, nullptr);
	}
}

void UPangeaTrackEmitterComponent::ResolveHuntingRules(UACFCharacterDataAsset* CharacterData)
{
	const AActor* const Owner = GetOwner();
	if (Owner == nullptr || !Owner->GetClass()->ImplementsInterface(UPDDefinitionProviderInterface::StaticClass()))
	{
		return;
	}

	const UPangeaCreatureDefinition* const Definition = IPDDefinitionProviderInterface::Execute_GetCreatureDefinition(Owner);
	HuntingRules = Definition != nullptr ? Definition->GetFragment<UPangeaHuntingFragment>() : nullptr;
	if (HuntingRules != nullptr)
	{
		bEnableDebugMessages = HuntingRules->bEnableDebugMessages;
	}
}

void UPangeaTrackEmitterComponent::RemoveExpiredTracks(const float CurrentTimeSeconds)
{
	const int32 RemovedCount = TrackPoints.RemoveAll([CurrentTimeSeconds](const FHuntTrackPoint& TrackPoint)
	{ return TrackPoint.Lifetime > 0.f && CurrentTimeSeconds >= (TrackPoint.CreatedServerTime + TrackPoint.Lifetime); });

	if (RemovedCount > 0 && GetOwner() != nullptr)
	{
		GetOwner()->ForceNetUpdate();
	}
}

bool UPangeaTrackEmitterComponent::ShouldEmitTrack(const FVector& CurrentLocation, const float CurrentSpeed) const
{
	const float MinSpeedToLeaveTracks = HuntingRules != nullptr ? HuntingRules->MinSpeedToLeaveTracks : GetDefaultMinSpeedToLeaveTracks();
	const float MinDistanceBetweenTracks = HuntingRules != nullptr ? HuntingRules->MinDistanceBetweenTracks : GetDefaultMinDistanceBetweenTracks();

	if (CurrentSpeed < MinSpeedToLeaveTracks)
	{
		return false;
	}

	return FVector::DistSquared2D(CurrentLocation, LastTrackLocation) >= FMath::Square(MinDistanceBetweenTracks);
}

FHuntTrackPoint UPangeaTrackEmitterComponent::BuildTrackPoint(const float CurrentTimeSeconds) const
{
	FHuntTrackPoint TrackPoint;
	AActor* const Owner = GetOwner();

	if (Owner == nullptr)
	{
		return TrackPoint;
	}

	const float TrackZOffset = HuntingRules != nullptr ? HuntingRules->TrackZOffset : GetDefaultTrackZOffset();
	const FVector OwnerLocation = Owner->GetActorLocation();
	const FVector OwnerForward = Owner->GetActorForwardVector();

	TrackPoint.Location = OwnerLocation;
	TrackPoint.Location.Z += TrackZOffset;
	TrackPoint.Rotation = Owner->GetActorRotation();
	TrackPoint.CreatedServerTime = CurrentTimeSeconds;
	TrackPoint.ClueType = DetermineClueType(CurrentTimeSeconds);
	TrackPoint.Lifetime = GetTrackLifetimeForClueType(TrackPoint.ClueType);
	TrackPoint.Strength = 1.f;

	bool bResolvedGround = false;

	if (AACFCharacter* ACFCharacter = Cast<AACFCharacter>(Owner))
	{
		if (UACFCharacterMovementComponent* MovementComponent = ACFCharacter->GetACFCharacterMovementComponent())
		{
			if (MovementComponent->IsSprinting())
			{
				TrackPoint.Strength = 1.25f;
			}

			const FCharacterGroundInfo& GroundInfo = MovementComponent->GetGroundInfo();
			if (const UPhysicalMaterial* PhysicalMaterial = GroundInfo.GroundHitResult.PhysMaterial.Get())
			{
				TrackPoint.SurfaceTag = FGameplayTag::RequestGameplayTag(PhysicalMaterial->GetFName(), false);
			}

			if (GroundInfo.GroundHitResult.bBlockingHit)
			{
				const FVector GroundNormal = GroundInfo.GroundHitResult.ImpactNormal.GetSafeNormal();
				FVector ProjectedForward = FVector::VectorPlaneProject(OwnerForward, GroundNormal).GetSafeNormal();
				if (ProjectedForward.IsNearlyZero())
				{
					ProjectedForward = FVector::CrossProduct(GroundNormal, Owner->GetActorRightVector()).GetSafeNormal();
				}

				const FVector ProjectedRight = FVector::VectorPlaneProject(Owner->GetActorRightVector(), GroundNormal).GetSafeNormal();
				const float FootOffset = HuntingRules != nullptr ? HuntingRules->FootLateralOffset : 28.f;
				const FVector FootLateralOffset = ProjectedRight * (bNextTrackIsLeft ? -FootOffset : FootOffset);
				TrackPoint.Location = GroundInfo.GroundHitResult.ImpactPoint + FootLateralOffset + (GroundNormal * TrackZOffset);
				TrackPoint.Rotation = FRotationMatrix::MakeFromXZ(ProjectedForward, GroundNormal).Rotator();
				bResolvedGround = true;
			}
		}
	}

	if (!bResolvedGround)
	{
		UWorld* const World = GetWorld();
		if (World != nullptr)
		{
			FHitResult GroundHit;
			FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PangeaHuntingTrackSnap), false, Owner);
			const FVector TraceStart = OwnerLocation + FVector(0.f, 0.f, 150.f);
			const FVector TraceEnd = OwnerLocation - FVector(0.f, 0.f, 1000.f);

			if (World->LineTraceSingleByChannel(GroundHit, TraceStart, TraceEnd, ECC_Visibility, QueryParams) && GroundHit.bBlockingHit)
			{
				const FVector GroundNormal = GroundHit.ImpactNormal.GetSafeNormal();
				FVector ProjectedForward = FVector::VectorPlaneProject(OwnerForward, GroundNormal).GetSafeNormal();
				if (ProjectedForward.IsNearlyZero())
				{
					ProjectedForward = FVector::ForwardVector;
				}

				const FVector ProjectedRight = FVector::VectorPlaneProject(Owner->GetActorRightVector(), GroundNormal).GetSafeNormal();
				const float FootOffset = HuntingRules != nullptr ? HuntingRules->FootLateralOffset : 28.f;
				const FVector FootLateralOffset = ProjectedRight * (bNextTrackIsLeft ? -FootOffset : FootOffset);
				TrackPoint.Location = GroundHit.ImpactPoint + FootLateralOffset + (GroundNormal * TrackZOffset);
				TrackPoint.Rotation = FRotationMatrix::MakeFromXZ(ProjectedForward, GroundNormal).Rotator();
			}
		}
	}

	return TrackPoint;
}

EHuntClueType UPangeaTrackEmitterComponent::DetermineClueType(const float CurrentTimeSeconds) const
{
	const float MinSpecialClueInterval = HuntingRules != nullptr ? HuntingRules->MinSpecialClueInterval : 4.0f;
	const float MaxSpecialClueInterval = HuntingRules != nullptr && HuntingRules->bUseRandomSpecialClueInterval
		? FMath::Max(MinSpecialClueInterval, HuntingRules->MaxSpecialClueInterval)
		: MinSpecialClueInterval;
	const float RequiredSpecialClueInterval =
		MaxSpecialClueInterval > MinSpecialClueInterval ? FMath::FRandRange(MinSpecialClueInterval, MaxSpecialClueInterval) : MinSpecialClueInterval;
	if ((CurrentTimeSeconds - LastSpecialClueTime) < RequiredSpecialClueInterval)
	{
		return EHuntClueType::Footprint;
	}

	const AACFCharacter* const ACFCharacter = Cast<AACFCharacter>(GetOwner());
	const UACFCharacterMovementComponent* const MovementComponent = ACFCharacter != nullptr ? ACFCharacter->GetACFCharacterMovementComponent() : nullptr;
	const UACFGASStatisticsComponent* const StatisticsComponent =
		GetOwner() != nullptr ? GetOwner()->FindComponentByClass<UACFGASStatisticsComponent>() : nullptr;

	if (StatisticsComponent != nullptr && HuntingRules != nullptr && HuntingRules->bSpawnBloodClues)
	{
		const float NormalizedHealth = StatisticsComponent->GetNormalizedValueForStatitstic(UARSFunctionLibrary::GetHealthTag());
		if (NormalizedHealth > 0.f && NormalizedHealth <= HuntingRules->BloodHealthThreshold)
		{
			return EHuntClueType::Blood;
		}
	}

	if (MovementComponent != nullptr && HuntingRules != nullptr && HuntingRules->bSpawnBrokenFoliageClues && MovementComponent->IsSprinting())
	{
		return EHuntClueType::BrokenFoliage;
	}

	if (const EHuntClueType AdditionalClueType = DetermineAdditionalClueType(CurrentTimeSeconds); AdditionalClueType != EHuntClueType::Footprint)
	{
		return AdditionalClueType;
	}

	return EHuntClueType::Footprint;
}

FString UPangeaTrackEmitterComponent::ResolveSourceCreatureName() const
{
	AActor* const Owner = GetOwner();
	if (Owner == nullptr)
	{
		return TEXT("Unknown Creature");
	}

	if (Owner->GetClass()->ImplementsInterface(UPDDefinitionProviderInterface::StaticClass()))
	{
		if (UPangeaCreatureDefinition* Definition = IPDDefinitionProviderInterface::Execute_GetCreatureDefinition(Owner))
		{
			if (!Definition->SpeciesId.IsNone())
			{
				return Definition->SpeciesId.ToString();
			}
		}
	}

	return Owner->GetName();
}

void UPangeaTrackEmitterComponent::SpawnSpecialClueActor(const FHuntTrackPoint& TrackPoint)
{
	if (TrackPoint.ClueType == EHuntClueType::Footprint)
	{
		return;
	}

	UWorld* const World = GetWorld();
	if (World == nullptr || GetOwner() == nullptr || !GetOwner()->HasAuthority())
	{
		return;
	}

	TSubclassOf<APangeaHuntClueActor> ClueActorClass = HuntingRules != nullptr && HuntingRules->SpecialClueActorClass
		? HuntingRules->SpecialClueActorClass
		: TSubclassOf<APangeaHuntClueActor>(APangeaHuntClueActor::StaticClass());

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = GetOwner();
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (APangeaHuntClueActor* ClueActor = World->SpawnActor<APangeaHuntClueActor>(ClueActorClass, TrackPoint.Location, TrackPoint.Rotation, SpawnParameters))
	{
		ClueActor->InitializeClue(TrackPoint, ResolveSourceCreatureName());
		SpawnedClues.RemoveAll([](const TWeakObjectPtr<APangeaHuntClueActor>& Clue) { return !Clue.IsValid(); });
		SpawnedClues.Add(ClueActor);

		if (TrackPoint.ClueType == EHuntClueType::Blood && HuntingRules != nullptr)
		{
			ClueActor->SetBloodDecalMaterial(HuntingRules->BloodDecalMaterial.Get());
			ClueActor->SetBloodDecalSize(HuntingRules->BloodDecalSize);
			ClueActor->SetInteractionRadius(HuntingRules->BloodInteractionRadius);
		}
		else if (TrackPoint.ClueType == EHuntClueType::BrokenFoliage && HuntingRules != nullptr)
		{
			ClueActor->SetBrokenFoliageDecalMaterial(HuntingRules->BrokenFoliageDecalMaterial.Get());
			ClueActor->SetBrokenFoliageDecalSize(HuntingRules->BrokenFoliageDecalSize);
			ClueActor->SetInteractionRadius(HuntingRules->BrokenFoliageInteractionRadius);
		}
		else if (const FHuntSpecialClueConfig* SpecialClueConfig = FindAdditionalClueConfig(TrackPoint.ClueType))
		{
			ClueActor->SetGenericDecalMaterial(SpecialClueConfig->DecalMaterial.Get());
			ClueActor->SetGenericDecalSize(SpecialClueConfig->DecalSize);
			ClueActor->SetInteractionRadius(SpecialClueConfig->InteractionRadius);
		}
	}
}

const FHuntSpecialClueConfig* UPangeaTrackEmitterComponent::FindAdditionalClueConfig(const EHuntClueType ClueType) const
{
	if (HuntingRules == nullptr)
	{
		return nullptr;
	}

	return HuntingRules->AdditionalSpecialClues.FindByPredicate(
		[ClueType](const FHuntSpecialClueConfig& ClueConfig) { return ClueConfig.ClueType == ClueType; });
}

float UPangeaTrackEmitterComponent::GetTrackLifetimeForClueType(const EHuntClueType ClueType) const
{
	if (HuntingRules == nullptr)
	{
		return GetDefaultTrackLifetime();
	}

	switch (ClueType)
	{
		case EHuntClueType::Blood:
			return HuntingRules->BloodClueLifetime;
		case EHuntClueType::BrokenFoliage:
			return HuntingRules->BrokenFoliageClueLifetime;
		case EHuntClueType::Footprint:
			return HuntingRules->TrackLifetime;
		default:
			if (const FHuntSpecialClueConfig* ClueConfig = FindAdditionalClueConfig(ClueType))
			{
				return ClueConfig->Lifetime;
			}

			return HuntingRules->TrackLifetime;
	}
}

EHuntClueType UPangeaTrackEmitterComponent::DetermineAdditionalClueType(const float CurrentTimeSeconds) const
{
	if (HuntingRules == nullptr)
	{
		return EHuntClueType::Footprint;
	}

	for (const FHuntSpecialClueConfig& ClueConfig : HuntingRules->AdditionalSpecialClues)
	{
		if (!ClueConfig.bEnabled || ClueConfig.ClueType == EHuntClueType::Footprint || ClueConfig.ClueType == EHuntClueType::Blood
			|| ClueConfig.ClueType == EHuntClueType::BrokenFoliage)
		{
			continue;
		}

		const float MinInterval = FMath::Max(0.f, ClueConfig.MinInterval);
		const float MaxInterval = FMath::Max(MinInterval, ClueConfig.MaxInterval);
		const float RequiredInterval = MaxInterval > MinInterval ? FMath::FRandRange(MinInterval, MaxInterval) : MinInterval;
		if ((CurrentTimeSeconds - LastSpecialClueTime) < RequiredInterval)
		{
			continue;
		}

		if (!ClueConfig.bUseRandomChance || FMath::FRand() <= ClueConfig.ChancePerEligibleTrack)
		{
			return ClueConfig.ClueType;
		}
	}

	return EHuntClueType::Footprint;
}

bool UPangeaTrackEmitterComponent::HasTrackType(const EHuntClueType ClueType) const
{
	return TrackPoints.ContainsByPredicate([ClueType](const FHuntTrackPoint& TrackPoint) { return TrackPoint.ClueType == ClueType; });
}

bool UPangeaTrackEmitterComponent::SetClueTypeIdentified(const EHuntClueType ClueType)
{
	bool* IdentificationFlag = nullptr;

	switch (ClueType)
	{
		case EHuntClueType::Footprint:
			IdentificationFlag = &bFootprintsIdentified;
			break;
		case EHuntClueType::Blood:
			IdentificationFlag = &bBloodIdentified;
			break;
		case EHuntClueType::BrokenFoliage:
			IdentificationFlag = &bBrokenFoliageIdentified;
			break;
		case EHuntClueType::EatenFood:
			IdentificationFlag = &bEatenFoodIdentified;
			break;
		case EHuntClueType::Droppings:
			IdentificationFlag = &bDroppingsIdentified;
			break;
		default:
			break;
	}

	if (IdentificationFlag == nullptr || *IdentificationFlag)
	{
		return false;
	}

	*IdentificationFlag = true;
	return true;
}

void UPangeaTrackEmitterComponent::DebugWhyTrackWasSkipped(const FVector& CurrentLocation, const float CurrentSpeed, const float CurrentTimeSeconds)
{
	if (!bEnableDebugMessages)
	{
		return;
	}

	if ((CurrentTimeSeconds - LastSkipDebugTime) < 1.0f)
	{
		return;
	}

	LastSkipDebugTime = CurrentTimeSeconds;

	const float MinSpeedToLeaveTracks = HuntingRules != nullptr ? HuntingRules->MinSpeedToLeaveTracks : GetDefaultMinSpeedToLeaveTracks();
	const float MinDistanceBetweenTracks = HuntingRules != nullptr ? HuntingRules->MinDistanceBetweenTracks : GetDefaultMinDistanceBetweenTracks();
	const float DistanceSinceLastTrack = FVector::Dist2D(CurrentLocation, LastTrackLocation);

	if (CurrentSpeed < MinSpeedToLeaveTracks)
	{
		PrintDebugMessage(
			FString::Printf(TEXT("%s skipping track: speed %.1f < %.1f"), *GetNameSafe(GetOwner()), CurrentSpeed, MinSpeedToLeaveTracks), FColor::Red);
		return;
	}

	if (DistanceSinceLastTrack < MinDistanceBetweenTracks)
	{
		PrintDebugMessage(
			FString::Printf(TEXT("%s skipping track: distance %.1f < %.1f"), *GetNameSafe(GetOwner()), DistanceSinceLastTrack, MinDistanceBetweenTracks),
			FColor::Red);
		return;
	}

	PrintDebugMessage(
		FString::Printf(TEXT("%s skipping track: unknown reason, speed %.1f distance %.1f"), *GetNameSafe(GetOwner()), CurrentSpeed, DistanceSinceLastTrack),
		FColor::Red);
}

void UPangeaTrackEmitterComponent::PrintDebugMessage(const FString& Message, const FColor& Color, const bool bLogAlso) const
{
	if (!bEnableDebugMessages)
	{
		return;
	}

	if (GEngine)
	{
		const uint64 Key = static_cast<uint64>(PangeaHuntingDebug::TrackDebugMessageKey++);
		GEngine->AddOnScreenDebugMessage(Key, DebugMessageDuration, Color, FString::Printf(TEXT("[Hunting] %s"), *Message));
	}

	if (bLogAlso)
	{
		UE_LOG(LogTemp, Log, TEXT("[Hunting] %s"), *Message);
	}
}
