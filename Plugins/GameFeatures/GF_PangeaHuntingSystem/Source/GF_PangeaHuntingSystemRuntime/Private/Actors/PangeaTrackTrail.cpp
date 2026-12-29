#include "Actors/PangeaTrackTrail.h"

#include "AIController.h"
#include "BrainComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

#include "ANSUIPlayerSubsystem.h"
#include "AQSQuestFunctionLibrary.h"
#include "AQSQuestManagerComponent.h"
#include "AQSQuestObjective.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/ACFInteractionComponent.h"
#include "Components/ACFInventoryComponent.h"
#include "Components/PangeaCreatureLogComponent.h"
#include "Components/PangeaHunterSenseComponent.h"
#include "Components/PangeaTrackEmitterComponent.h"
#include "Creatures/PangeaCreatureFleeComponent.h"
#include "Dialogue/PangeaWorldDialogueLibrary.h"
#include "Graph/ADSWorldDialogue.h"
#include "Graph/AQSQuest.h"
#include "Interfaces/PDTameableInterface.h"
#include "Items/ACFItem.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "Progression/PangeaStatLibrary.h"
#include "Settings/PangeaHuntingSettings.h"
#include "Skill/PangeaTrackingLibrary.h"
#include "WorldState/PangeaWorldStateSubsystem.h"

namespace PangeaTrackTrail
{
static constexpr float FootLateralOffset = 28.0f;
static constexpr float GroundOffset = 5.0f;
static constexpr float GroundTraceHalfHeight = 1000.0f;
static constexpr float StoryInterval = 0.25f;

// Completes by node ID: the manager's CompleteObjective(tag) keeps iterating its quest list after the quest that ended was removed from it.
static void CompleteObjective(UAQSQuestManagerComponent& QuestManager, const FGameplayTag& ObjectiveTag)
{
	for (const UAQSQuest* const Quest : QuestManager.GetInProgressQuests())
	{
		if (IsValid(Quest) && Quest->HasActiveObjectiveByTag(ObjectiveTag))
		{
			QuestManager.CompleteObjectiveByNodeID(Quest->GetObjectiveByTag(ObjectiveTag)->GetObjectiveId());
			return;
		}
	}
}
} // namespace PangeaTrackTrail

APangeaTrackTrail::APangeaTrackTrail()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	ProficiencyKey = UPangeaTrackingLibrary::GetSkillKey();

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	DungMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DungMesh"));
	DungMesh->SetupAttachment(RootComponent);
	DungMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Trail = CreateDefaultSubobject<USplineComponent>(TEXT("Trail"));
	Trail->SetupAttachment(RootComponent);

	// The trail is authored, so the emitter never records movement.
	TrackEmitter = CreateDefaultSubobject<UPangeaTrackEmitterComponent>(TEXT("TrackEmitter"));
	TrackEmitter->PrimaryComponentTick.bStartWithTickEnabled = false;

	HalfwayVolume = CreateDefaultSubobject<USphereComponent>(TEXT("HalfwayVolume"));
	HalfwayVolume->SetupAttachment(RootComponent);
	HalfwayVolume->InitSphereRadius(600.0f);
	HalfwayVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HalfwayVolume->SetCollisionObjectType(ECC_WorldDynamic);
	HalfwayVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	HalfwayVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	BaitVolume = CreateDefaultSubobject<USphereComponent>(TEXT("BaitVolume"));
	BaitVolume->SetupAttachment(RootComponent);
	BaitVolume->InitSphereRadius(200.0f);
	BaitVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	// GameTraceChannel16 is the project's "Interactable" object channel, which the player's interaction sphere overlaps.
	BaitVolume->SetCollisionObjectType(ECC_GameTraceChannel16);
	BaitVolume->SetCollisionResponseToAllChannels(ECR_Overlap);

	BaitMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaitMesh"));
	BaitMesh->SetupAttachment(RootComponent);
	BaitMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BaitMesh->SetVisibility(false);

	BaitPrompt = NSLOCTEXT("PangeaHunting", "DropBerry", "Drop berry");
	OpenPrompt = NSLOCTEXT("PangeaHunting", "OpenContainer", "Something moves from within... open");
}

bool APangeaTrackTrail::NeedsHeapScan() const
{
	return GetProficiency() < SelfSufficientProficiency;
}

FVector APangeaTrackTrail::GetScanLocation() const
{
	return DungMesh->Bounds.Origin;
}

void APangeaTrackTrail::RevealTracksTo(UPangeaHunterSenseComponent& HunterSense)
{
	// shortcut: fills the replicated track points on the local machine, build them on the server before shipping multiplayer.
	BuildTracks();
	HunterSense.RevealTracksOf(this, GetRevealSeconds(GetProficiency()));
}

void APangeaTrackTrail::CompleteInspection(AActor* const Hunter)
{
	if (!bInspected)
	{
		bInspected = true;
		UPangeaTrackingLibrary::PracticeTracking(Hunter);
	}

	UAQSQuestManagerComponent* const QuestManager = UAQSQuestFunctionLibrary::GetQuestManager(this);
	if (HasAuthority() && QuestManager != nullptr && InspectObjective.IsValid())
	{
		PangeaTrackTrail::CompleteObjective(*QuestManager, InspectObjective);
	}
}

float APangeaTrackTrail::GetRevealSeconds(const int32 Proficiency) const
{
	return BaseRevealSeconds + RevealSecondsPerProficiency * FMath::Max(0, Proficiency);
}

void APangeaTrackTrail::BuildTracks()
{
	const UWorld* const World = GetWorld();
	if (World == nullptr)
	{
		return;
	}

	TArray<FHuntTrackPoint> TrackPoints;
	const float TrailLength = Trail->GetSplineLength();
	const float Spacing = FMath::Max(50.0f, TrackSpacing);
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PangeaTrackTrailSnap), false, this);
	const FVector TraceOffset(0.0, 0.0, PangeaTrackTrail::GroundTraceHalfHeight);

	for (float Distance = 0.0f; Distance <= TrailLength; Distance += Spacing)
	{
		const FVector Forward = Trail->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
		const float Side = TrackPoints.Num() % 2 == 0 ? -PangeaTrackTrail::FootLateralOffset : PangeaTrackTrail::FootLateralOffset;
		const FVector Location = Trail->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World)
			+ FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal() * Side;

		// Ground that is not streamed in yet gives no hit; the footprint then stays on the spline.
		FHitResult Ground;
		const bool bHit = World->LineTraceSingleByObjectType(
			Ground, Location + TraceOffset, Location - TraceOffset, FCollisionObjectQueryParams(ECC_WorldStatic), QueryParams);
		const FVector Normal = bHit ? Ground.ImpactNormal : FVector::UpVector;

		FHuntTrackPoint& TrackPoint = TrackPoints.AddDefaulted_GetRef();
		TrackPoint.Location = (bHit ? Ground.ImpactPoint : Location) + Normal * PangeaTrackTrail::GroundOffset;
		TrackPoint.Rotation = FRotationMatrix::MakeFromZX(Normal, Forward).Rotator();
		TrackPoint.Lifetime = 0.0f;
	}

	TrackEmitter->SetAuthoredTracks(MoveTemp(TrackPoints));
}

const UPangeaTrackEmitterComponent* APangeaTrackTrail::GetTrackEmitter() const
{
	return TrackEmitter;
}

void APangeaTrackTrail::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	HalfwayVolume->SetWorldLocation(Trail->GetLocationAtDistanceAlongSpline(Trail->GetSplineLength() * 0.5f, ESplineCoordinateSpace::World));
	BaitVolume->SetWorldLocation(
		Trail->GetLocationAtDistanceAlongSpline(FMath::Max(0.0f, Trail->GetSplineLength() - BaitDistance), ESplineCoordinateSpace::World));
}

void APangeaTrackTrail::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this); // The engine keeps the timers of an actor whose map cell unloads.
	HalfwayVolume->OnComponentBeginOverlap.RemoveDynamic(this, &APangeaTrackTrail::HandleHalfwayReached);
	if (UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this))
	{
		WorldState->OnValueChanged.RemoveDynamic(this, &APangeaTrackTrail::HandleWorldStateChanged);
	}

	Super::EndPlay(EndPlayReason);
}

void APangeaTrackTrail::BeginPlay()
{
	Super::BeginPlay();

	HalfwayVolume->OnComponentBeginOverlap.AddUniqueDynamic(this, &APangeaTrackTrail::HandleHalfwayReached);

	if (UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this))
	{
		WorldState->OnValueChanged.AddUniqueDynamic(this, &APangeaTrackTrail::HandleWorldStateChanged);
	}

	RefreshHeapRequirement();

	if (HasAuthority() && Creature != nullptr)
	{
		GetWorldTimerManager().SetTimer(StoryTimer, this, &APangeaTrackTrail::UpdateStory, PangeaTrackTrail::StoryInterval, true);
	}
}

void APangeaTrackTrail::HandleHalfwayReached(UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	const APawn* const Pawn = Cast<APawn>(OtherActor);
	if (Scene == EScene::Waiting && !bSighted && Pawn != nullptr && Pawn->IsPlayerControlled())
	{
		bSighted = true;
		PlayBark(SightedBark);
	}
}

void APangeaTrackTrail::HandleWorldStateChanged(const FGameplayTag Key, const int32 NewValue)
{
	if (Key == ProficiencyKey)
	{
		RefreshHeapRequirement();
	}
}

int32 APangeaTrackTrail::GetProficiency() const
{
	const UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this);
	const int32 Practice = WorldState != nullptr && ProficiencyKey.IsValid() ? WorldState->GetValue(ProficiencyKey) : 0;
	// shortcut: a skill learned next to the trail counts from the next deed or load on; listen to the attribute if that matters.
	return Practice + UPangeaStatLibrary::GetTrackingLevels(GetPlayer());
}

void APangeaTrackTrail::RefreshHeapRequirement()
{
	// The tracks of a perimeter the creature has left stay hidden, whatever the skill.
	const bool bNeedsHeap = NeedsHeapScan() || IsHidden();
	TrackEmitter->SetHiddenUntilRevealed(bNeedsHeap);

	if (!bNeedsHeap)
	{
		BuildTracks();
	}
}

bool APangeaTrackTrail::IsActivePerimeter(const int32 Escapes, const int32 Index, const int32 Count)
{
	return FMath::Max(0, Escapes) % FMath::Max(1, Count) == Index;
}

void APangeaTrackTrail::UpdateStory()
{
	const UAQSQuestManagerComponent* const QuestManager = UAQSQuestFunctionLibrary::GetQuestManager(this);
	const UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this);
	if (QuestManager == nullptr || WorldState == nullptr || !IsValid(Creature))
	{
		return;
	}

	const bool bActive = IsActivePerimeter(EscapesKey.IsValid() ? WorldState->GetValue(EscapesKey) : 0, PerimeterIndex, PerimeterCount);
	SetPerimeterActive(bActive);

	// The flee component reports when the flight is over.
	if (Scene == EScene::Escaping)
	{
		return;
	}

	const IPDTameableInterface* const Tameable = GetTameable();
	if (bActive)
	{
		// The quest cannot be finished without this one wild creature. A tamed one can be revived at the camp.
		const bool bTamed = Tameable != nullptr && Tameable->GetTameState() == ETameState::Tamed;
		Creature->SetIsImmortal(!bTamed && !QuestManager->IsQuestCompletedByTag(TrailObjective.RequestDirectParent()));
	}

	const bool bFollowing = QuestManager->IsObjectiveInProgressByTag(TrailObjective);
	const bool bRunning = bFollowing || QuestManager->IsObjectiveInProgressByTag(InspectObjective);
	if (!bActive || !bRunning || Tameable == nullptr)
	{
		EndScene();
		return;
	}

	ACharacter* const Player = GetPlayer();
	if (Tameable->GetTameState() == ETameState::Tamed)
	{
		FinishStory(bFollowing, Player);
		return;
	}

	if (Scene == EScene::None)
	{
		BeginScene();
	}

	if (Player == nullptr)
	{
		return;
	}

	if (Scene == EScene::Baited)
	{
		UpdateBait(*Player);
		return;
	}

	RefreshPrompt(*Player);
	if (!bCreatureHides && !Player->bIsCrouched && Player->GetDistanceTo(Creature) < SpookDistance)
	{
		Spook(*Player);
	}
}

void APangeaTrackTrail::SetPerimeterActive(const bool bActive)
{
	if (bActive && PerimeterMarker != nullptr && !PerimeterMarker->GetActorLocation().Equals(GetActorLocation(), 1.0))
	{
		PerimeterMarker->SetActorLocation(GetActorLocation());
	}

	if (IsHidden() == bActive)
	{
		SetActorHiddenInGame(!bActive);
		RefreshHeapRequirement();
	}
}

void APangeaTrackTrail::BeginScene()
{
	Scene = EScene::Waiting;
	bSighted = false;
	GetTameable()->OnTameAttemptEnded().AddUObject(this, &APangeaTrackTrail::HandleTameAttemptEnded);

	SetCreatureHeld(true);
	if (bCreatureHides)
	{
		SetCreatureHidden(true);
		return;
	}

	const float TrailLength = Trail->GetSplineLength();
	const FVector Location = Trail->GetLocationAtDistanceAlongSpline(TrailLength, ESplineCoordinateSpace::World)
		+ FVector(0.0, 0.0, Creature->GetDefaultHalfHeight() + PangeaTrackTrail::GroundOffset);
	const FRotator Rotation(0.0, Trail->GetDirectionAtDistanceAlongSpline(TrailLength, ESplineCoordinateSpace::World).Rotation().Yaw, 0.0);
	Creature->TeleportTo(Location, Rotation);
}

void APangeaTrackTrail::EndScene()
{
	if (Scene == EScene::None)
	{
		return;
	}

	Scene = EScene::None;
	bApproaching = false;
	BaitMesh->SetVisibility(false);
	if (IPDTameableInterface* const Tameable = GetTameable())
	{
		Tameable->OnTameAttemptEnded().RemoveAll(this);
	}

	SetCreatureHidden(false);
	SetCreatureHeld(false);
}

void APangeaTrackTrail::OnInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType)
{
	ACharacter* const Player = Cast<ACharacter>(Pawn);
	if (!HasAuthority() || Scene != EScene::Waiting || Player == nullptr)
	{
		return;
	}

	if (!Player->bIsCrouched)
	{
		Spook(*Player);
		return;
	}

	const UACFInventoryComponent* const Inventory = Player->FindComponentByClass<UACFInventoryComponent>();
	if (BaitItem != nullptr && (Inventory == nullptr || !Inventory->HasAnyItemOfType(BaitItem)))
	{
		UPangeaProgressionLibrary::ShowNotification(Player,
			FText::Format(NSLOCTEXT("PangeaHunting", "NeedsBait", "You need {0} to lure it out"), BaitItem->GetDefaultObject<UACFItem>()->GetItemName()));
		return;
	}

	if (UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this); WorldState != nullptr && StealthFlag.IsValid())
	{
		WorldState->SetValue(StealthFlag, 1);
	}

	// Within reach of the player, because the creature is held or fed by hand.
	const float DropDistance = 120.0f;
	const FVector Drop = Player->GetActorLocation() + Player->GetActorForwardVector() * DropDistance;
	const FVector TraceOffset(0.0, 0.0, PangeaTrackTrail::GroundTraceHalfHeight * 0.2);
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PangeaTrackTrailBait), false, this);
	QueryParams.AddIgnoredActor(Player);
	FHitResult Ground;
	const bool bHit = GetWorld()->LineTraceSingleByObjectType(
		Ground, Drop + TraceOffset, Drop - TraceOffset, FCollisionObjectQueryParams(ECC_WorldStatic), QueryParams);
	BaitMesh->SetWorldLocation(bHit ? Ground.ImpactPoint : Drop - FVector(0.0, 0.0, Player->GetDefaultHalfHeight()));
	BaitMesh->SetVisibility(true);

	Scene = EScene::Baited;
	bApproaching = true;
	ApproachDeadline = GetWorld()->GetTimeSeconds() + GetDefault<UPangeaHuntingSettings>()->BaitSeconds;
	if (bCreatureHides)
	{
		Creature->TeleportTo(BaitVolume->GetComponentLocation() + FVector(0.0, 0.0, Creature->GetDefaultHalfHeight()), Creature->GetActorRotation());
		SetCreatureHidden(false);
	}

	if (AAIController* const AIController = Cast<AAIController>(Creature->GetController()))
	{
		const float AcceptanceRadius = 50.0f;
		AIController->MoveToLocation(BaitMesh->GetComponentLocation(), AcceptanceRadius);
	}

	if (UACFInteractionComponent* const Interaction = Player->FindComponentByClass<UACFInteractionComponent>())
	{
		Interaction->RefreshInteractions();
	}
}

FText APangeaTrackTrail::GetInteractableName_Implementation()
{
	const ACharacter* const Player = GetPlayer();

	return Player != nullptr && !Player->bIsCrouched ? OpenPrompt : BaitPrompt;
}

bool APangeaTrackTrail::CanBeInteracted_Implementation(APawn* Pawn)
{
	const ACharacter* const Player = Cast<ACharacter>(Pawn);

	return Scene == EScene::Waiting && Player != nullptr && (Player->bIsCrouched || bCreatureHides);
}

void APangeaTrackTrail::UpdateBait(ACharacter& Player)
{
	const FVector Bait = BaitMesh->GetComponentLocation();
	const double Distance = FVector::Dist2D(Creature->GetActorLocation(), Bait);
	if (!bApproaching)
	{
		// It ate and left before it was tame.
		if (Distance > GetDefault<UPangeaHuntingSettings>()->LostDistance)
		{
			HandleTameAttemptEnded(false);
		}

		return;
	}

	const bool bArrived = Distance <= GetDefault<UPangeaHuntingSettings>()->BaitReach + Creature->GetSimpleCollisionRadius();
	if (!bArrived && GetWorld()->GetTimeSeconds() < ApproachDeadline)
	{
		return;
	}

	bApproaching = false;
	if (!bArrived)
	{
		// Something blocks its way. The story goes on anyway.
		Creature->TeleportTo(Bait + FVector(0.0, 0.0, Creature->GetDefaultHalfHeight()), Creature->GetActorRotation());
	}

	BaitMesh->SetVisibility(false);
	SetCreatureHeld(false);

	// A refused attempt tells the player why. The creature then stays and offers its own prompt.
	GetTameable()->StartTameAttempt(&Player);
}

void APangeaTrackTrail::FinishStory(const bool bTrailObjective, ACharacter* const Player)
{
	EndScene();

	UAQSQuestManagerComponent* const QuestManager = UAQSQuestFunctionLibrary::GetQuestManager(this);
	PangeaTrackTrail::CompleteObjective(*QuestManager, bTrailObjective ? TrailObjective : InspectObjective);
	if (!bTrailObjective || Player == nullptr)
	{
		return;
	}

	if (UPangeaCreatureLogComponent* const CreatureLog = Player->FindComponentByClass<UPangeaCreatureLogComponent>())
	{
		CreatureLog->IdentifyCreature(Creature);
	}

	UANSUIPlayerSubsystem* const UI = GetGameInstance() != nullptr ? GetGameInstance()->GetSubsystem<UANSUIPlayerSubsystem>() : nullptr;
	if (UI != nullptr && LogPageTag.IsValid() && Player->IsLocallyControlled())
	{
		UI->SpawnWidgetByTag(LogPageTag);
	}
}

void APangeaTrackTrail::HandleTameAttemptEnded(const bool bTamed)
{
	// UpdateStory notices a tame creature by itself.
	if (bTamed || Scene == EScene::Escaping)
	{
		return;
	}

	PlayBark(FailedBark);
	Escape(GetPlayer());
}

void APangeaTrackTrail::Spook(ACharacter& Player)
{
	if (UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this); WorldState != nullptr && StealthFlag.IsValid())
	{
		WorldState->SetValue(StealthFlag, 0);
	}

	if (bCreatureHides)
	{
		Creature->TeleportTo(BaitVolume->GetComponentLocation() + FVector(0.0, 0.0, Creature->GetDefaultHalfHeight()), Creature->GetActorRotation());
	}

	PlayBark(SpookedBark);
	Escape(&Player);
}

void APangeaTrackTrail::Escape(AActor* const Threat)
{
	EndScene();
	Scene = EScene::Escaping;

	UPangeaCreatureFleeComponent* FleeComponent = Creature->FindComponentByClass<UPangeaCreatureFleeComponent>();
	if (FleeComponent == nullptr)
	{
		FleeComponent = NewObject<UPangeaCreatureFleeComponent>(Creature);
		FleeComponent->RegisterComponent();
	}

	FleeComponent->SetLeavesWorld(false);
	FleeComponent->OnFled.AddUniqueDynamic(this, &APangeaTrackTrail::HandleEscaped);
	FleeComponent->Flee(Threat);
	if (!FleeComponent->IsFleeing())
	{
		HandleEscaped(FleeComponent);
	}
}

void APangeaTrackTrail::HandleEscaped(UPangeaCreatureFleeComponent* const FleeComponent)
{
	// A tame creature must not keep the habit of running away when it is hurt.
	FleeComponent->DestroyComponent();
	Scene = EScene::None;

	if (UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this); WorldState != nullptr && EscapesKey.IsValid())
	{
		WorldState->AddValue(EscapesKey, 1);
	}

	const float MessageSeconds = 6.0f;
	UPangeaProgressionLibrary::ShowNotification(
		GetPlayer(), NSLOCTEXT("PangeaHunting", "NewPerimeter", "It got away. New tracks are marked on your map."), MessageSeconds);
}

void APangeaTrackTrail::SetCreatureHeld(const bool bHeld) const
{
	AAIController* const AIController = Cast<AAIController>(Creature->GetController());
	UBrainComponent* const Brain = AIController != nullptr ? AIController->GetBrainComponent() : nullptr;
	if (Brain == nullptr)
	{
		return;
	}

	const FString Reason(TEXT("Story trail"));
	if (bHeld)
	{
		AIController->StopMovement();
		Brain->PauseLogic(Reason);
	}
	else
	{
		Brain->ResumeLogic(Reason);
	}
}

void APangeaTrackTrail::SetCreatureHidden(const bool bNewHidden) const
{
	if (Creature->IsHidden() == bNewHidden)
	{
		return;
	}

	Creature->SetActorHiddenInGame(bNewHidden);
	Creature->SetActorEnableCollision(!bNewHidden);

	// Without collision it would fall through the ground.
	if (bNewHidden)
	{
		Creature->GetCharacterMovement()->DisableMovement();
	}
	else
	{
		Creature->GetCharacterMovement()->SetDefaultMovementMode();
	}
}

void APangeaTrackTrail::RefreshPrompt(const ACharacter& Player)
{
	UACFInteractionComponent* const Interaction = Player.FindComponentByClass<UACFInteractionComponent>();
	if (bPromptCrouched == Player.bIsCrouched || Interaction == nullptr)
	{
		return;
	}

	bPromptCrouched = Player.bIsCrouched;
	if (Interaction->GetCurrentBestInteractableActor() == this)
	{
		Interaction->UnregisterInteractable(this);
		Interaction->RegisterInteractable(this);
	}
	else
	{
		Interaction->RefreshInteractions();
	}
}

void APangeaTrackTrail::PlayBark(UADSWorldDialogue* const Bark) const
{
	const ACharacter* const Player = GetPlayer();
	if (Bark != nullptr && Player != nullptr)
	{
		UPangeaWorldDialogueLibrary::PlayWorldDialogue(Cast<APlayerController>(Player->GetController()), Bark);
	}
}

IPDTameableInterface* APangeaTrackTrail::GetTameable() const
{
	return Cast<IPDTameableInterface>(Creature->FindComponentByInterface(UPDTameableInterface::StaticClass()));
}

ACharacter* APangeaTrackTrail::GetPlayer() const
{
	// shortcut: the first player only, follow every hunter before shipping multiplayer.
	const APlayerController* const PlayerController = GetWorld()->GetFirstPlayerController();

	return PlayerController != nullptr ? PlayerController->GetCharacter() : nullptr;
}
