#include "Revival/PangeaRevivalStone.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"

#include "WorldState/PangeaWorldStateSubsystem.h"

APangeaRevivalStone::APangeaRevivalStone()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);

	RevivalPoint = CreateDefaultSubobject<USceneComponent>(TEXT("RevivalPoint"));
	RevivalPoint->SetupAttachment(Root);
	RevivalPoint->SetRelativeLocation(FVector(200.0, 0.0, 100.0));
}

FTransform APangeaRevivalStone::FindRevivalTransform(const UObject* WorldContextObject, const FVector DeathLocation)
{
	const UWorld* const World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	FTransform Closest(DeathLocation);
	double ClosestDistanceSquared = TNumericLimits<double>::Max();

	const auto Consider = [&](const FVector& Location, const FRotator& Rotation)
	{
		const double DistanceSquared = FVector::DistSquared(Location, DeathLocation);
		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			Closest = FTransform(FRotator(0.0, Rotation.Yaw, 0.0), Location);
		}
	};

	for (TActorIterator<APlayerStart> Start(World); Start; ++Start)
	{
		Consider(Start->GetActorLocation(), Start->GetActorRotation());
	}

	for (TActorIterator<APangeaRevivalStone> Stone(World); Stone; ++Stone)
	{
		if (Stone->IsUnlocked())
		{
			Consider(Stone->RevivalPoint->GetComponentLocation(), Stone->RevivalPoint->GetComponentRotation());
		}
	}

	return Closest;
}

bool APangeaRevivalStone::IsUnlocked() const
{
	const UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this);
	return !RequiredFlag.IsValid() || (WorldState != nullptr && WorldState->IsSet(RequiredFlag));
}

void APangeaRevivalStone::BeginPlay()
{
	Super::BeginPlay();

	if (UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this))
	{
		WorldState->OnValueChanged.AddUniqueDynamic(this, &APangeaRevivalStone::HandleWorldStateChanged);
	}

	Refresh();
}

void APangeaRevivalStone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The world state outlives the level.
	if (UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this))
	{
		WorldState->OnValueChanged.RemoveDynamic(this, &APangeaRevivalStone::HandleWorldStateChanged);
	}

	Super::EndPlay(EndPlayReason);
}

void APangeaRevivalStone::HandleWorldStateChanged(const FGameplayTag Key, const int32 NewValue)
{
	if (Key == RequiredFlag)
	{
		Refresh();
	}
}

void APangeaRevivalStone::Refresh()
{
	const bool bUnlocked = IsUnlocked();
	SetActorHiddenInGame(!bUnlocked);
	SetActorEnableCollision(bUnlocked);
	OnUnlockedChanged(bUnlocked);
}
