#include "Actors/PangeaTrackTrail.h"

#include "Components/SphereComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

#include "AQSQuestFunctionLibrary.h"
#include "AQSQuestManagerComponent.h"
#include "AQSQuestObjective.h"
#include "Components/PangeaHunterSenseComponent.h"
#include "Components/PangeaTrackEmitterComponent.h"
#include "Graph/AQSQuest.h"
#include "WorldState/PangeaWorldStateSubsystem.h"

namespace PangeaTrackTrail
{
static constexpr float FootLateralOffset = 28.0f;
static constexpr float GroundOffset = 5.0f;
static constexpr float GroundTraceHalfHeight = 1000.0f;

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

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	DungMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DungMesh"));
	DungMesh->SetupAttachment(RootComponent);
	DungMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	InteractionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionVolume"));
	InteractionVolume->SetupAttachment(RootComponent);
	InteractionVolume->InitSphereRadius(150.0f);
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	// GameTraceChannel16 is the project's "Interactable" object channel, which the player's interaction sphere overlaps.
	InteractionVolume->SetCollisionObjectType(ECC_GameTraceChannel16);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Overlap);

	Trail = CreateDefaultSubobject<USplineComponent>(TEXT("Trail"));
	Trail->SetupAttachment(RootComponent);

	// The trail is authored, so the emitter never records movement.
	TrackEmitter = CreateDefaultSubobject<UPangeaTrackEmitterComponent>(TEXT("TrackEmitter"));
	TrackEmitter->PrimaryComponentTick.bStartWithTickEnabled = false;

	HalfwayVolume = CreateDefaultSubobject<USphereComponent>(TEXT("HalfwayVolume"));
	HalfwayVolume->SetupAttachment(RootComponent);
	HalfwayVolume->InitSphereRadius(600.0f);
	// Pawns only: this actor is interactable, and the interaction sphere must not find it here.
	HalfwayVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HalfwayVolume->SetCollisionObjectType(ECC_WorldDynamic);
	HalfwayVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	HalfwayVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	Prompt = NSLOCTEXT("PangeaHunting", "RevealTracks", "Reveal the creature's tracks");
}

void APangeaTrackTrail::OnInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType)
{
	UAQSQuestManagerComponent* const QuestManager = UAQSQuestFunctionLibrary::GetQuestManager(this);
	if (HasAuthority() && QuestManager != nullptr && InspectObjective.IsValid())
	{
		PangeaTrackTrail::CompleteObjective(*QuestManager, InspectObjective);
	}
}

void APangeaTrackTrail::OnLocalInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType)
{
	UPangeaHunterSenseComponent* const HunterSense = IsValid(Pawn) ? Pawn->FindComponentByClass<UPangeaHunterSenseComponent>() : nullptr;
	if (HunterSense == nullptr)
	{
		return;
	}

	// shortcut: fills the replicated track points on the local machine, build them on the server before shipping multiplayer.
	BuildTracks();
	HunterSense->RevealTracksOf(this, GetRevealSeconds(GetProficiency()));
}

FText APangeaTrackTrail::GetInteractableName_Implementation()
{
	return Prompt;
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
}

void APangeaTrackTrail::BeginPlay()
{
	Super::BeginPlay();

	HalfwayVolume->OnComponentBeginOverlap.AddDynamic(this, &APangeaTrackTrail::HandleHalfwayReached);

	if (UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this))
	{
		WorldState->OnValueChanged.AddDynamic(this, &APangeaTrackTrail::HandleWorldStateChanged);
	}

	RefreshHeapRequirement();
}

void APangeaTrackTrail::HandleHalfwayReached(UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	const ACharacter* const Character = Cast<ACharacter>(OtherActor);
	UAQSQuestManagerComponent* const QuestManager = UAQSQuestFunctionLibrary::GetQuestManager(this);
	if (!HasAuthority() || Character == nullptr || !Character->IsPlayerControlled() || QuestManager == nullptr
		|| !QuestManager->IsObjectiveInProgressByTag(HalfwayObjective))
	{
		return;
	}

	if (UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this); WorldState != nullptr && StealthFlag.IsValid())
	{
		WorldState->SetValue(StealthFlag, Character->bIsCrouched ? 1 : 0);
	}

	PangeaTrackTrail::CompleteObjective(*QuestManager, HalfwayObjective);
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
	return WorldState != nullptr && ProficiencyKey.IsValid() ? WorldState->GetValue(ProficiencyKey) : 0;
}

void APangeaTrackTrail::RefreshHeapRequirement()
{
	const bool bNeedsHeap = GetProficiency() < SelfSufficientProficiency;
	TrackEmitter->SetHiddenUntilRevealed(bNeedsHeap);

	if (!bNeedsHeap)
	{
		BuildTracks();
	}
}
