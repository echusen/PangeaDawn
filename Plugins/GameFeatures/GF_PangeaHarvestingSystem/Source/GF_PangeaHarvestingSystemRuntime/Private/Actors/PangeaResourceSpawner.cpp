#include "Actors/PangeaResourceSpawner.h"

#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

#include "Actors/PangeaHarvestable.h"

APangeaResourceSpawner::APangeaResourceSpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	Area = CreateDefaultSubobject<USphereComponent>(TEXT("Area"));
	Area->InitSphereRadius(1500.0f);
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetRootComponent(Area);
}

void APangeaResourceSpawner::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority() && !NodeClasses.IsEmpty())
	{
		for (int32 Index = 0; Index < NodeCount; ++Index)
		{
			SpawnNode();
		}
	}
}

void APangeaResourceSpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this);

	// Nodes live in the persistent level. When only this spawner streams out they must go too, or it would double them later.
	for (APangeaHarvestable* const Node : Nodes)
	{
		if (IsValid(Node))
		{
			Node->OnDestroyed.RemoveDynamic(this, &APangeaResourceSpawner::HandleNodeDestroyed);
			Node->Destroy();
		}
	}

	Nodes.Reset();
	Super::EndPlay(EndPlayReason);
}

void APangeaResourceSpawner::HandleNodeDestroyed(AActor* Node)
{
	Nodes.RemoveAll([Node](const APangeaHarvestable* const Other) { return Other == Node; });
	SpawnNodeAfter(RespawnSeconds);
}

void APangeaResourceSpawner::SpawnNodeAfter(const float Seconds)
{
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, this, &APangeaResourceSpawner::SpawnNode, Seconds, false);
}

void APangeaResourceSpawner::SpawnNode()
{
	FVector Location;
	if (!FindFreePlace(Location))
	{
		// The ground or its navigation may still be streaming in.
		const float RetrySeconds = 5.0f;
		SpawnNodeAfter(RetrySeconds);
		return;
	}

	const TSubclassOf<APangeaHarvestable> NodeClass = NodeClasses[FMath::RandHelper(NodeClasses.Num())];
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Rotation(0.0, FMath::FRandRange(0.0, 360.0), 0.0);
	APangeaHarvestable* const Node = GetWorld()->SpawnActor<APangeaHarvestable>(NodeClass, Location, Rotation, Params);
	if (Node != nullptr)
	{
		Node->OnDestroyed.AddUniqueDynamic(this, &APangeaResourceSpawner::HandleNodeDestroyed);
		Nodes.Add(Node);
	}
}

bool APangeaResourceSpawner::FindFreePlace(FVector& OutLocation) const
{
	const UNavigationSystemV1* const Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (Navigation == nullptr)
	{
		return false;
	}

	const int32 MaxTries = 10;
	for (int32 Try = 0; Try < MaxTries; ++Try)
	{
		FNavLocation Place;
		if (!Navigation->GetRandomPointInNavigableRadius(GetActorLocation(), Area->GetScaledSphereRadius(), Place))
		{
			return false;
		}

		const bool bTooClose = Nodes.ContainsByPredicate(
			[&Place, this](const APangeaHarvestable* const Node)
			{ return IsValid(Node) && FVector::DistSquared(Node->GetActorLocation(), Place.Location) < FMath::Square(MinSpacing); });
		if (bTooClose)
		{
			continue;
		}

		// The navigation mesh floats above the ground, so drop the node onto it.
		FHitResult Ground;
		const FVector TraceOffset(0.0, 0.0, 200.0);
		if (GetWorld()->LineTraceSingleByChannel(Ground, Place.Location + TraceOffset, Place.Location - TraceOffset, ECC_WorldStatic))
		{
			OutLocation = Ground.ImpactPoint;
			return true;
		}
	}

	return false;
}
