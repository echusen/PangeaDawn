#include "Construction/PangeaConstructionSite.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#include "WorldState/PangeaWorldStateSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaConstruction, Log, All);

APangeaConstructionSite::APangeaConstructionSite()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void APangeaConstructionSite::StartConstruction()
{
	if (!HasAuthority() || bStarted || IsComplete())
	{
		return;
	}

	bStarted = true;
	if (UPangeaWorldStateSubsystem* const WorldState = GetWorldState(); WorldState != nullptr && StartedKey.IsValid())
	{
		WorldState->SetValue(StartedKey, 1);
	}

	UE_LOG(LogPangeaConstruction, Log, TEXT("%s: construction started at %.0f%%, speed x%.2f."), *GetName(), Progress * 100.0f, GetBuildSpeedMultiplier());
	GetWorldTimerManager().SetTimer(BuildTimer, this, &APangeaConstructionSite::AdvanceConstruction, UpdateInterval, true);
}

float APangeaConstructionSite::GetProgress() const
{
	return Progress;
}

bool APangeaConstructionSite::IsUnderConstruction() const
{
	return bStarted && !IsComplete();
}

bool APangeaConstructionSite::IsComplete() const
{
	return Progress >= 1.0f;
}

float APangeaConstructionSite::GetBuildSpeedMultiplier() const
{
	const UPangeaWorldStateSubsystem* const WorldState = GetWorldState();
	float Multiplier = 1.0f;
	for (const FPangeaBuildSpeedBonus& Bonus : SpeedBonuses)
	{
		if (WorldState != nullptr && WorldState->IsSet(Bonus.Flag))
		{
			Multiplier *= Bonus.SpeedMultiplier;
		}
	}

	return Multiplier;
}

void APangeaConstructionSite::BeginPlay()
{
	Super::BeginPlay();

	TArray<UStaticMeshComponent*> TaggedStages;
	GetComponents<UStaticMeshComponent>(TaggedStages);
	TaggedStages.RemoveAll([this](const UStaticMeshComponent* const Stage) { return !Stage->ComponentHasTag(StageComponentTag); });
	TaggedStages.Sort([](const UStaticMeshComponent& A, const UStaticMeshComponent& B) { return A.GetName() < B.GetName(); });
	Stages = TaggedStages;

	// Resume from the saved world state; a quest action starts a fresh build.
	const UPangeaWorldStateSubsystem* const WorldState = GetWorldState();
	if (HasAuthority() && WorldState != nullptr)
	{
		ApplyProgress(ProgressKey.IsValid() ? WorldState->GetValue(ProgressKey) / 100.0f : 0.0f);
		if (StartedKey.IsValid() && WorldState->IsSet(StartedKey))
		{
			StartConstruction();
		}
	}

	RefreshStages();
}

void APangeaConstructionSite::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this); // The engine keeps the timers of an actor whose map cell unloads.
	bStarted = false; // BeginPlay resumes from the world state when the cell loads again.
	Super::EndPlay(EndPlayReason);
}

void APangeaConstructionSite::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APangeaConstructionSite, Progress);
}

void APangeaConstructionSite::OnRep_Progress()
{
	RefreshStages();
	OnProgressChanged.Broadcast(Progress);
}

void APangeaConstructionSite::AdvanceConstruction()
{
	ApplyProgress(Progress + UpdateInterval * GetBuildSpeedMultiplier() / BuildSeconds);

	if (UPangeaWorldStateSubsystem* const WorldState = GetWorldState(); WorldState != nullptr && ProgressKey.IsValid())
	{
		WorldState->SetValue(ProgressKey, FMath::FloorToInt32(Progress * 100.0f));
	}

	if (IsComplete())
	{
		GetWorldTimerManager().ClearTimer(BuildTimer);
		UE_LOG(LogPangeaConstruction, Log, TEXT("%s: construction complete."), *GetName());
		OnCompleted.Broadcast();
	}
}

void APangeaConstructionSite::ApplyProgress(const float NewProgress)
{
	const float Clamped = FMath::Clamp(NewProgress, 0.0f, 1.0f);
	if (FMath::IsNearlyEqual(Clamped, Progress))
	{
		return;
	}

	Progress = Clamped;
	RefreshStages();
	OnProgressChanged.Broadcast(Progress);
}

void APangeaConstructionSite::RefreshStages() const
{
	const int32 StageCount = Stages.Num();
	for (int32 Index = 0; Index < StageCount; ++Index)
	{
		// Stage N shows once progress passes its share, so the last stage appears exactly on completion.
		const bool bBuilt = Progress >= static_cast<float>(Index + 1) / StageCount - KINDA_SMALL_NUMBER;
		if (UStaticMeshComponent* const Stage = Stages[Index]; IsValid(Stage))
		{
			Stage->SetVisibility(bBuilt);
			Stage->SetCollisionEnabled(bBuilt ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		}
	}
}

UPangeaWorldStateSubsystem* APangeaConstructionSite::GetWorldState() const
{
	return UPangeaWorldStateSubsystem::Get(this);
}
