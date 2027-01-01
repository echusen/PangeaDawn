// Fill out your copyright notice in the Description page of Project Settings.


#include "Characters/PDDinosaurBase.h"
#include "ACFMountComponent.h"
#include "ACFGASStatisticsComponent.h"
#include "ACFAIController.h"
#include "Actors/ACFCharacter.h"
#include "Components/ACFInteractionComponent.h"
#include "Components/ACFQuadrupedMovementComponent.h"
#include "Components/ACFRagdollComponent.h"
#include "Components/ACFThreatManagerComponent.h"
#include "ACMCollisionManagerComponent.h"
#include "ACFVaultComponent.h"
#include "AIController.h"
#include "ALSLoadAndSaveComponent.h"
#include "Components/CapsuleComponent.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Game/ACFFunctionLibrary.h"
#include "Interfaces/ACFEntityInterface.h"
#include "TimerManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Interfaces/PDBreedableInterface.h"
#include "Interfaces/PDTameableInterface.h"
#include "Components/GameFrameworkComponentManager.h"
#include "Components/PangeaCharacterInitializerComponent.h"
#include "Components/PangeaGASStatisticsComponent.h"
#include "Components/PangeaCompanionCommandComponent.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "Settings/PangeaCompanionSettings.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Navigation/CrowdFollowingComponent.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "UObject/UnrealType.h"
#include "Net/UnrealNetwork.h"


namespace PangeaDinosaurBase
{
/** Puts the creature on open ground near Place, where its body fits. Falls back to Place itself. */
static void PlaceNear(APDDinosaurBase& Creature, const FVector& Place, const float Radius)
{
	const int32 MaxAttempts = 40;
	const FVector ToCenter = FVector::UpVector * Creature.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

	// The navmesh has closed pockets, for example inside stakes and tents. From a pocket no far point can be reached.
	const float WayOutRadius = 3000.0f;
	const float WayOutDistance = 1000.0f;

	UNavigationSystemV1* const Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(Creature.GetWorld());
	ANavigationData* const NavData = Navigation != nullptr ? Navigation->GetNavDataForProps(Creature.GetNavAgentPropertiesRef(), Place) : nullptr;
	for (int32 Attempt = 0; NavData != nullptr && Attempt < MaxAttempts; ++Attempt)
	{
		FNavLocation Spot;
		FNavLocation WayOut;
		if (Navigation->GetRandomPointInNavigableRadius(Place, Radius, Spot, NavData)
			&& Navigation->GetRandomReachablePointInRadius(Spot.Location, WayOutRadius, WayOut, NavData)
			&& FVector::DistSquared2D(Spot.Location, WayOut.Location) > FMath::Square(WayOutDistance)
			&& Creature.TeleportTo(Spot.Location + ToCenter, (Place - Spot.Location).GetSafeNormal2D().Rotation()))
		{
			return;
		}
	}

	Creature.SetActorLocation(Place + ToCenter, false, nullptr, ETeleportType::TeleportPhysics);
}

// ACF starts an attack only with the target in front, and a creature turns only while it walks. One that stops beside its
// target would wait forever, so it steps toward the target until it faces it.
static void StepTowardTarget(AACFCharacter& Creature)
{
	const AACFAIController* const AIController = Cast<AACFAIController>(Creature.GetController());
	const AActor* const Target = AIController != nullptr ? AIController->GetTarget() : nullptr;
	if (Target == nullptr || !Creature.IsAlive() || AIController->GetMoveStatus() != EPathFollowingStatus::Idle
		|| Creature.GetActionsComponent()->IsPerformingAction())
	{
		return;
	}

	// ACF counts 60 degrees to each side as the front.
	const float Facing = 0.7f;
	if (Creature.GetDotProductTo(Target) < Facing)
	{
		const float SmallSteps = 0.4f;
		Creature.AddMovementInput((Target->GetActorLocation() - Creature.GetActorLocation()).GetSafeNormal2D(), SmallSteps);
	}
}
} // namespace PangeaDinosaurBase

APDDinosaurBase::APDDinosaurBase(const FObjectInitializer& ObjectInitializer)
	: Super(
		ObjectInitializer
			.SetDefaultSubobjectClass<UACFQuadrupedMovementComponent>(ACharacter::CharacterMovementComponentName)
			.SetDefaultSubobjectClass<UPangeaCharacterInitializerComponent>(TEXT("Character Initializer"))
			.SetDefaultSubobjectClass<UPangeaGASStatisticsComponent>(TEXT("Statistic Component")))
			
{
	MountComponent = CreateDefaultSubobject<UACFMountComponent>(TEXT("ACF Mount Component"));
	VaultComponent = CreateDefaultSubobject<UACFVaultComponent>(TEXT("ACF Vault Component"));
	ALSLoadAndSaveComponent = CreateDefaultSubobject<UALSLoadAndSaveComponent>(TEXT("ALS Load And Save Component"));

	ProvokedTeam = FGameplayTag::RequestGameplayTag(TEXT("Teams.Enemies"), false);

	// A loaded save spawns hatched creatures again. One that stood close to another would otherwise be lost.
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	ConfigureCombatCollision();
	SetCanBeDamaged(true);

	if (UACMCollisionManagerComponent* CollisionManager = GetCollisionsComponent())
	{
		CollisionManager->AddCollisionChannel(ECC_GameTraceChannel1);
	}
}

void APDDinosaurBase::PreInitializeComponents()
{
	if (HasAuthority() && !IsTemplate() && !CreatureId.IsValid()) CreatureId = FGuid::NewGuid();
	EnsureDefaultCombatStatRow(false);
	Super::PreInitializeComponents();
	UGameFrameworkComponentManager::AddGameFrameworkComponentReceiver(this);
}

void APDDinosaurBase::BeginPlay()
{
	Super::BeginPlay();
	EnsureDefaultCombatStatRow(true);
	// ACF profile fragments may deliberately override collision. Only legacy creatures
	// need the old post-BeginPlay correction; constructor defaults still apply to all.
	if (!GetInitializerComponent() || !GetInitializerComponent()->GetCharacterDataAsset())
		ConfigureCombatCollision();
	SetCanBeDamaged(true);

	if (HasAuthority())
	{
		OnDamageReceived.AddUniqueDynamic(this, &APDDinosaurBase::HandleWildHurt);
		OnDeath.AddUniqueDynamic(this, &APDDinosaurBase::HandleDowned);
	}
	
	UGameFrameworkComponentManager::SendGameFrameworkComponentExtensionEvent(
		this, 
		UGameFrameworkComponentManager::NAME_GameActorReady);
}

void APDDinosaurBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ProvokedTimer);
	GetWorldTimerManager().ClearTimer(PackTimer);
	OnDamageReceived.RemoveDynamic(this, &APDDinosaurBase::HandleWildHurt);
	OnDeath.RemoveDynamic(this, &APDDinosaurBase::HandleDowned);
	UGameFrameworkComponentManager::RemoveGameFrameworkComponentReceiver(this);
	Super::EndPlay(EndPlayReason);
}

#pragma region Temper

bool APDDinosaurBase::IsTamed() const
{
	const IPDTameableInterface* const Tameable = GetTameable();
	return Tameable != nullptr && Tameable->GetTameState() == ETameState::Tamed;
}

IPDTameableInterface* APDDinosaurBase::GetTameable() const
{
	return Cast<IPDTameableInterface>(FindComponentByInterface(UPDTameableInterface::StaticClass()));
}

void APDDinosaurBase::HandleWildHurt(const FACFDamageEvent& DamageEvent)
{
	AActor* const Dealer = DamageEvent.DamageDealer;
	if (!IsValid(Dealer) || !Dealer->Implements<UACFEntityInterface>())
	{
		return;
	}

	// Stray hits between creatures that are not at war with each other start no fight.
	// A tamed creature is at peace with calm wild ones, but its hits come from the player's orders or riding.
	const APDDinosaurBase* const DealerCreature = Cast<APDDinosaurBase>(Dealer);
	const bool bPlayersCreature = DealerCreature != nullptr && DealerCreature->IsTamed();
	if (bPlayersCreature || UACFFunctionLibrary::AreEnemyTeams(this, IACFEntityInterface::Execute_GetEntityCombatTeam(Dealer), IACFEntityInterface::Execute_GetEntityCombatTeam(this)))
	{
		Provoke(Dealer);
	}
}

void APDDinosaurBase::Provoke(AActor* Offender)
{
	AACFAIController* const AIController = Cast<AACFAIController>(GetController());
	if (!HasAuthority() || AIController == nullptr || !IsValid(Offender) || !Offender->Implements<UACFEntityInterface>() || !IsAlive() || IsTamed())
	{
		return;
	}

	const FGameplayTag CurrentTeam = IACFEntityInterface::Execute_GetEntityCombatTeam(this);
	const FGameplayTag OffenderTeam = IACFEntityInterface::Execute_GetEntityCombatTeam(Offender);
	if (!UACFFunctionLibrary::AreEnemyTeams(this, CurrentTeam, OffenderTeam))
	{
		// ACF drops a target the creature's team is not hostile to, so changing team comes before adding threat.
		CalmTeam = CurrentTeam;
		bProvoked = true;
		IACFEntityInterface::Execute_AssignTeamToEntity(this, ProvokedTeam);
		GetWorldTimerManager().SetTimer(ProvokedTimer, this, &APDDinosaurBase::UpdateProvoked, 1.0f, true);
	}

	SecondsWithoutEnemy = 0.0f;
	AIController->GetThreatManager()->AddThreat(Offender, GetDefault<UPangeaCompanionSettings>()->ProvokedThreat);
	if (!AIController->HasValidEnemyTarget())
	{
		AIController->SetTarget(Offender);
	}
}

void APDDinosaurBase::UpdateProvoked()
{
	AACFAIController* const AIController = Cast<AACFAIController>(GetController());
	if (AIController != nullptr && IsAlive() && !IsTamed() && AIController->HasValidEnemyTarget())
	{
		SecondsWithoutEnemy = 0.0f;
		return;
	}

	SecondsWithoutEnemy += GetWorldTimerManager().GetTimerRate(ProvokedTimer);
	if (SecondsWithoutEnemy >= CalmDownSeconds || !IsAlive() || IsTamed())
	{
		CalmDown();
	}
}

void APDDinosaurBase::CalmDown()
{
	GetWorldTimerManager().ClearTimer(ProvokedTimer);
	bProvoked = false;

	// Taming, for example, may have moved the creature to another team meanwhile; that choice wins.
	if (IACFEntityInterface::Execute_GetEntityCombatTeam(this) == ProvokedTeam)
	{
		IACFEntityInterface::Execute_AssignTeamToEntity(this, CalmTeam);
	}
}

#pragma endregion

#pragma region Companion

void APDDinosaurBase::SetCompanionOrder(const EPangeaCompanionOrder NewOrder, const FVector& Destination)
{
	if (NewOrder == EPangeaCompanionOrder::Attack)
	{
		return;
	}

	CompanionOrder = NewOrder;
	OrderedPlace = Destination;
	++OrderRevision;
}

FVector APDDinosaurBase::GetOrderDestination() const
{
	if (IsAtWork())
	{
		return WorkplaceSpot;
	}

	return bAtStable ? StableSpot : OrderedPlace;
}

void APDDinosaurBase::SetAtStable(const bool bNewAtStable, const FVector& Spot)
{
	if (!HasAuthority() || !IsTamed())
	{
		return;
	}

	bAtStable = bNewAtStable;
	StableSpot = Spot;
	if (!bAtStable)
	{
		CompanionOrder = EPangeaCompanionOrder::Follow;
	}

	++OrderRevision;
}

void APDDinosaurBase::SetSheltered(const bool bNewSheltered)
{
	if (bSheltered == bNewSheltered)
	{
		return;
	}

	bSheltered = bNewSheltered;
	++OrderRevision; // The companion component gives the controller another range to fight in.

	AACFAIController* const AIController = Cast<AACFAIController>(GetController());
	if (bSheltered && AIController != nullptr && AIController->HasTarget())
	{
		AIController->SetTarget(nullptr);
	}
}

void APDDinosaurBase::DefendAgainst(AActor& Intruder)
{
	AACFAIController* const AIController = Cast<AACFAIController>(GetController());
	if (AIController != nullptr && IsAlive() && !AIController->HasValidEnemyTarget())
	{
		AIController->SetTarget(&Intruder);
	}
}

void APDDinosaurBase::PlaceAt(const FVector& Place, const float Radius)
{
	PangeaDinosaurBase::PlaceNear(*this, Place, Radius);
}

void APDDinosaurBase::SetWorkplace(AActor* NewWorkplace, const FVector WorkSpot)
{
	if (!HasAuthority() || !IsTamed() || (NewWorkplace != nullptr ? Workplace == NewWorkplace : !IsAtWork()))
	{
		return;
	}

	Workplace = NewWorkplace;
	WorkplaceSpot = WorkSpot;
	if (NewWorkplace == nullptr)
	{
		CompanionOrder = EPangeaCompanionOrder::Follow;
	}

	++OrderRevision;
}

void APDDinosaurBase::HandleDowned(AACFCharacter* Creature)
{
	if (!IsPacked())
	{
		return;
	}

	SetLifeSpan(0.0f); // ACF removes the dead after a few seconds.
	SetCompanionOrder(EPangeaCompanionOrder::Follow);

	const UPangeaCompanionSettings* const Settings = GetDefault<UPangeaCompanionSettings>();
	ChangeAffection(-Settings->DownedAffection);
	if (UPangeaGASStatisticsComponent* const Statistics = FindComponentByClass<UPangeaGASStatisticsComponent>())
	{
		Statistics->LoseExperience(Settings->ExperienceLoss);
	}

	GetWorldTimerManager().SetTimer(PackTimer, this, &APDDinosaurBase::Pack, Settings->CollapseSeconds);
}

float APDDinosaurBase::GetAffection() const
{
	const IPDTameableInterface* const Tameable = GetTameable();
	return Tameable != nullptr ? Tameable->GetAffection() : 0.0f;
}

void APDDinosaurBase::ChangeAffection(const float Amount)
{
	IPDTameableInterface* const Tameable = GetTameable();
	if (Tameable != nullptr && HasAuthority())
	{
		Tameable->ChangeAffection(Amount);
	}
}

void APDDinosaurBase::Pack()
{
	GetWorldTimerManager().ClearTimer(PackTimer);
	if (!IsPacked())
	{
		return;
	}

	SetLifeSpan(0.0f);
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);

	// The end of the ragdoll sets the creature walking a moment later. Without collision it would fall out of the world.
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetComponentTickEnabled(false);
	GetRagdollComponent()->RecoverFromRagdoll();

	// ACF ends the ragdoll 0.2 seconds later and leaves the mesh where the body fell, so a revived creature stands in the ground.
	const float AfterRagdollSeconds = 0.21f;
	GetWorldTimerManager().SetTimer(PackTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		GetMesh()->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepRelativeTransform);
		GetMesh()->SetRelativeLocationAndRotation(GetBaseTranslationOffset(), GetBaseRotationOffset());
	}), AfterRagdollSeconds, false);

	// ACF's AI does not leave its death state, so the creature gets a new controller when it returns.
	if (AAIController* const AIController = Cast<AAIController>(GetController()))
	{
		AIController->UnPossess();
		AIController->Destroy();
	}
}

void APDDinosaurBase::Unpack(const FVector Place, const float HealthShare)
{
	if (!HasAuthority() || !IsPacked())
	{
		return;
	}

	Pack(); // It may still lie where it fell.
	const float SmallestShare = 0.01f; // Without any health it would stay packed.
	ReviveCharacter(FMath::Clamp(HealthShare, SmallestShare, 1.0f));

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block); // ACF lets others walk through the dead.
	GetCharacterMovement()->SetComponentTickEnabled(true);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics); // The ragdoll gives it back only a moment later.
	SetActorEnableCollision(true);
	PangeaDinosaurBase::PlaceNear(*this, Place, GetDefault<UPangeaCompanionSettings>()->ReturnDistance); // Needs the collision, to see whether the body fits.
	SetActorHiddenInGame(false);

	if (GetController() == nullptr)
	{
		SpawnDefaultController();
	}
}

#pragma endregion

void APDDinosaurBase::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	// DetourCrowd only runs on the default navmesh. Creatures path on their own agent's navmesh, where a crowd
	// move ends the moment it starts, so they use plain path following.
	const AAIController* const AIController = Cast<AAIController>(GetController());
	if (AIController == nullptr)
	{
		return;
	}

	if (UCrowdFollowingComponent* const Following = Cast<UCrowdFollowingComponent>(AIController->GetPathFollowingComponent()))
	{
		Following->SetCrowdSimulationState(ECrowdSimulationState::Disabled);
	}
}

void APDDinosaurBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	ChangeVelocityState();
	RefreshPromptOnTemperChange();

	if (IsFighting())
	{
		PangeaDinosaurBase::StepTowardTarget(*this);
	}
}

#pragma region Save System

TArray<UActorComponent*> APDDinosaurBase::GetComponentsToSave_Implementation() const
{
	// Preserve ACF's stats, damage state and equipment as well as feature state.
	TArray<UActorComponent*> ComponentsToSave = Super::GetComponentsToSave_Implementation();

	if (UActorComponent* BreedableComponent = FindComponentByInterface(UPDBreedableInterface::StaticClass()))
	{
		ComponentsToSave.AddUnique(BreedableComponent);
	}
	
	if (UActorComponent* TamingComponent = FindComponentByInterface(UPDTameableInterface::StaticClass()))
	{
		ComponentsToSave.AddUnique(TamingComponent);
	}

	return ComponentsToSave;
}

#pragma endregion

#pragma region ACF Interaction Interface

bool APDDinosaurBase::CanBeInteracted_Implementation(class APawn* Pawn)
{
	if (IsPacked())
	{
		return !IsHidden() && !GetDefault<UPangeaCompanionSettings>()->ReviveItem.IsNull();
	}

	const IPDTameableInterface* const Tameable = Cast<IPDTameableInterface>(FindComponentByInterface(UPDTameableInterface::StaticClass()));
	if (Tameable == nullptr || !IsAlive() || !Tameable->CanBeTamed() || MountComponent->IsMounted() || IsAtWork())
	{
		return false;
	}

	if (Tameable->GetTameState() == ETameState::Tamed)
	{
		return true;
	}

	// Nobody tames a creature that is out to hurt them, or one in the middle of a fight.
	const bool bEnemy = Pawn != nullptr && Pawn->Implements<UACFEntityInterface>()
		&& UACFFunctionLibrary::AreEnemyTeams(this, IACFEntityInterface::Execute_GetEntityCombatTeam(this), IACFEntityInterface::Execute_GetEntityCombatTeam(Pawn));

	return Tameable->GetTameState() != ETameState::Hostile && !bEnemy && !IsFighting();
}

bool APDDinosaurBase::IsFighting() const
{
	AACFAIController* const AIController = Cast<AACFAIController>(GetController());
	return bProvoked || (AIController != nullptr && AIController->HasValidEnemyTarget());
}

void APDDinosaurBase::RefreshPromptOnTemperChange()
{
	// ACF looks for the best interactable only when something enters or leaves the player's range.
	const bool bFighting = IsFighting();
	if (bFighting == bWasFighting)
	{
		return;
	}

	bWasFighting = bFighting;
	for (FConstPlayerControllerIterator Iterator = GetWorld()->GetPlayerControllerIterator(); Iterator; ++Iterator)
	{
		const APawn* const PlayerPawn = Iterator->IsValid() ? (*Iterator)->GetPawn() : nullptr;
		if (UACFInteractionComponent* const Interaction = PlayerPawn != nullptr ? PlayerPawn->FindComponentByClass<UACFInteractionComponent>() : nullptr)
		{
			Interaction->RefreshInteractions();
		}
	}
}

void APDDinosaurBase::OnInteractedByPawn_Implementation(APawn* Pawn, const FString& interactionType)
{
	if (IsPacked())
	{
		const AController* const Player = Pawn != nullptr ? Pawn->GetController() : nullptr;
		UPangeaCompanionCommandComponent* const Companions = Player != nullptr ? Player->FindComponentByClass<UPangeaCompanionCommandComponent>() : nullptr;
		if (Companions != nullptr)
		{
			// Reviving changes what the player can interact with, and ACF is still busy with this interaction.
			GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Commands = TWeakObjectPtr<UPangeaCompanionCommandComponent>(Companions)]()
			{
				if (Commands.IsValid())
				{
					Commands->ReviveWithItem(this);
				}
			}));
		}

		return;
	}

	UActorComponent* TamingComponent = FindComponentByInterface(UPDTameableInterface::StaticClass());
    
	if (!TamingComponent)
	{
		return;
	}
	
	IPDTameableInterface* Tameable = Cast<IPDTameableInterface>(TamingComponent);
	AACFCharacter* ACFCharacter = Cast<AACFCharacter>(Pawn);

	if (Tameable->GetTameState() != ETameState::Tamed)
	{
		// Not tamed yet → maybe start a taming attempt instead
		Tameable->StartTameAttempt(Pawn);
		return;
	}

	if (Tameable->GetTamedRole() == ETamedRole::Mount)
	{
		//request gameplay tag
		FGameplayTag MountTag = FGameplayTag::RequestGameplayTag("Actions.Mount");
		FGameplayTag DismountTag = FGameplayTag::RequestGameplayTag("Actions.Dismount");
	
		if (!ACFCharacter) return;

		if (MountComponent->IsMounted())
		{
			ACFCharacter->TriggerAction(DismountTag, EActionPriority::ELow, false);
		}
		else
		{
			// Riding a creature of the stable takes it along, so it needs a free place among the companions.
			UPangeaCompanionCommandComponent* const Companions = UPangeaCompanionCommandComponent::FindCommander(this);
			FText Reason;
			if (IsAtStable() && Companions != nullptr && !Companions->TakeAlong(this, Reason))
			{
				UPangeaProgressionLibrary::ShowNotification(Pawn, Reason);
				return;
			}

			ACFCharacter->TriggerAction(MountTag, EActionPriority::EHigh, false);
		}
	}
	else if (Tameable->GetTamedRole() == ETamedRole::Companion)
	{
		Tameable->Pet(Pawn);
	}
}

FText APDDinosaurBase::GetInteractableName_Implementation()
{
	if (IsPacked())
	{
		return NSLOCTEXT("PangeaCompanions", "Revive", "Revive");
	}

	UActorComponent* TamingComponent = FindComponentByInterface(UPDTameableInterface::StaticClass());
	if (!TamingComponent) return FText::FromString("Interact");
	
	IPDTameableInterface* Tameable = Cast<IPDTameableInterface>(TamingComponent);
	
	if (Tameable->GetTameState() == ETameState::Wild)
	{
		return Tameable->IsTooWild() ? NSLOCTEXT("PangeaTaming", "TooWildPrompt", "Too wild to tame") : FText::FromString("Tame");
	}
	
	if (Tameable->GetTameState() == ETameState::Tamed)
	{
		if (Tameable->GetTamedRole() == ETamedRole::Mount) return FText::FromString("Mount");
		if (Tameable->GetTamedRole() == ETamedRole::Companion) return FText::FromString("Pet");
	}
	
	return FText::FromString("Interact");
}

UPangeaCreatureDefinition* APDDinosaurBase::GetCreatureDefinition_Implementation() const
{
	// An ACF spawner can give the creature another definition than its class has. Doros are Korros with their own definition.
	// Only plain getters here: the initializer itself asks for the definition while it selects a profile.
	if (UACFCharacterInitializerComponent* const Initializer = GetInitializerComponent())
	{
		UACFCharacterDataAsset* const Profile = Initializer->GetCharacterDataAsset() ? Initializer->GetCharacterDataAsset() : Initializer->GetAutoInitDataAsset();
		if (UPangeaCreatureDefinition* const Definition = Cast<UPangeaCreatureDefinition>(Profile))
		{
			return Definition;
		}
	}

	return CreatureDefinition;
}

bool APDDinosaurBase::SetCreatureDefinition_Implementation(UPangeaCreatureDefinition* Definition)
{
	// This is spawn configuration, not an API to reset a living/saved creature.
	if (!HasAuthority() || IsTemplate() || IsActorInitialized() || HasActorBegunPlay() || !Definition ||
		(GetInitializerComponent() && GetInitializerComponent()->HasBeenInitialized())) return false;
	const UClass* SpawnClass = Definition->CreatureClass.LoadSynchronous();
	if (!SpawnClass || !IsA(SpawnClass)) return false;
	CreatureDefinition = Definition;
	return true;
}

void APDDinosaurBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APDDinosaurBase, CreatureDefinition);
	DOREPLIFETIME(APDDinosaurBase, CreatureId);
}

#pragma endregion

#pragma region Private Movement Functions

void APDDinosaurBase::Accelerate(float Value)
{
	//cast movement component to ACFQuadrupedMovementComponent
	UACFQuadrupedMovementComponent* QuadMovementComp = Cast<UACFQuadrupedMovementComponent>(GetMovementComponent());
	if (QuadMovementComp)
	{
		QuadMovementComp->MoveForwardLocal(Value);
	}
}

void APDDinosaurBase::Brake(float Value)
{
	UACFQuadrupedMovementComponent* QuadMovementComp = Cast<UACFQuadrupedMovementComponent>(GetMovementComponent());
	if (QuadMovementComp)
	{
		QuadMovementComp->MoveForwardLocal(Value);
	}
}

void APDDinosaurBase::OnLoaded_Implementation()
{
	// ACF destroys every character that was saved dead. A packed companion comes back at the camp instead.
	const bool bPacked = IsPacked();
	if (!bPacked)
	{
		Super::OnLoaded_Implementation();
	}

	if (IsActorBeingDestroyed())
	{
		return;
	}

	if (HasAuthority())
	{
		if (!CreatureId.IsValid()) CreatureId = FGuid::NewGuid(); // Legacy records have no historical identity to restore.
		++OrderRevision; // The saved order replaced the current one.
		ForceNetUpdate();
	}
	if (UActorComponent* TamingComponent = FindComponentByInterface(UPDTameableInterface::StaticClass()))
	{
		IPDTameableInterface* Tameable = Cast<IPDTameableInterface>(TamingComponent);
		
		Tameable->HandleLoadedActor();
	}

	// Last, because restoring the tame state may give the creature a controller.
	if (bPacked)
	{
		Pack();
	}
}

void APDDinosaurBase::ChangeVelocityState()
{
	if (bIsAccelerating)
	{
		Accelerate(DefaultAcceleration);
	}
	else if (bIsBraking)
	{
		Brake(DefaultDeceleration);
	}
}

void APDDinosaurBase::EnsureDefaultCombatStatRow(bool bReinitializeIfAssigned)
{
	// A configured profile owns baseline attributes. Do not inject sample data or
	// run an additional stat initialization before/after ACF's profile lifecycle.
	if (UACFCharacterInitializerComponent* Initializer = GetInitializerComponent())
	{
		if (Initializer->GetAutoInitDataAsset() || Initializer->GetCharacterDataAsset()) return;
		if (const UPangeaCharacterInitializerComponent* PangeaInitializer = Cast<UPangeaCharacterInitializerComponent>(Initializer))
			if (PangeaInitializer->GetEffectiveCharacterProfile()) return;
	}

	UACFGASStatisticsComponent* StatisticsComponent = FindComponentByClass<UACFGASStatisticsComponent>();
	if (!StatisticsComponent)
	{
		return;
	}

	FStructProperty* CharacterRowProperty = FindFProperty<FStructProperty>(StatisticsComponent->GetClass(), TEXT("CharacterRow"));
	if (!CharacterRowProperty)
	{
		return;
	}

	FDataTableRowHandle* CharacterRow = CharacterRowProperty->ContainerPtrToValuePtr<FDataTableRowHandle>(StatisticsComponent);
	if (!CharacterRow || CharacterRow->DataTable || !CharacterRow->RowName.IsNone())
	{
		return;
	}

	UDataTable* DefaultAttributesTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/FullSample/Blueprints/GAS/ACF_SampleAttributesInit_DT.ACF_SampleAttributesInit_DT"));
	if (!DefaultAttributesTable)
	{
		return;
	}

	CharacterRow->DataTable = DefaultAttributesTable;
	CharacterRow->RowName = TEXT("MMEnemy");
	UE_LOG(LogTemp, Warning, TEXT("%s is using the legacy FullSample/MMEnemy stat fallback. Fill in the ACF part of its creature definition."), *GetNameSafe(this));

	if (bReinitializeIfAssigned)
	{
		StatisticsComponent->InitializeAttributeSet();
	}
}

void APDDinosaurBase::ConfigureCombatCollision()
{
	if (UCapsuleComponent* CharacterCapsule = GetCapsuleComponent())
	{
		CharacterCapsule->SetCollisionProfileName(TEXT("Pawn"));
		CharacterCapsule->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		CharacterCapsule->SetCollisionObjectType(ECC_Pawn);
		CharacterCapsule->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
		// A blocking creature body pulls the player's spring arm into their head in melee and taming range.
		CharacterCapsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}

	if (USkeletalMeshComponent* MeshComponent = GetMesh())
	{
		MeshComponent->SetCollisionProfileName(TEXT("CharacterMesh"));
		MeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		MeshComponent->SetGenerateOverlapEvents(false);
		MeshComponent->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
}

#pragma endregion
