#include "SearchAreas/PangeaSearchAreaObjective.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

#include "SearchAreas/PangeaSearchArea.h"
#include "SearchAreas/PangeaSearchAreaSubsystem.h"
#include "WorldState/PangeaWorldStateSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaSearchArea, Log, All);

void UPangeaSearchAreaObjective::OnObjectiveStarted_Implementation()
{
	Super::OnObjectiveStarted_Implementation();

	UPangeaSearchAreaSubsystem* const Subsystem = UWorld::GetSubsystem<UPangeaSearchAreaSubsystem>(GetWorld());
	if (Subsystem == nullptr || !SearchGroup.IsValid())
	{
		UE_LOG(LogPangeaSearchArea, Warning, TEXT("%s: no search area subsystem or no SearchGroup set."), *GetObjectiveTag().ToString());
		return;
	}

	const UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(Subsystem->GetWorld());
	if (SingleAreaWhenSet.IsValid() && WorldState != nullptr && WorldState->IsSet(SingleAreaWhenSet))
	{
		Subsystem->ExcludeNonPreferredAreas(SearchGroup);
	}

	if (SkipWhenSet.IsValid() && WorldState != nullptr && WorldState->IsSet(SkipWhenSet))
	{
		UE_LOG(LogPangeaSearchArea, Log, TEXT("%s skipped: %s is set."), *GetObjectiveTag().ToString(), *SkipWhenSet.ToString());
		CompleteObjective();
		return;
	}

	if (Completion == EPangeaSearchCompletion::LastArea && Subsystem->GetUnsearchedAreaCount(SearchGroup) == 0)
	{
		// Everything was searched already (for example by an earlier FirstArea objective): the item is found.
		if (const APawn* const PlayerPawn = UGameplayStatics::GetPlayerPawn(Subsystem->GetWorld(), 0))
		{
			CompleteWithFind(PlayerPawn->GetActorLocation() + PlayerPawn->GetActorForwardVector() * 150.0f);
		}
		else
		{
			CompleteObjective();
		}

		return;
	}

	bSearching = true;
	AreaSearchedHandle = Subsystem->OnAreaSearched.AddUObject(this, &UPangeaSearchAreaObjective::HandleAreaSearched);
	Subsystem->ActivateSearchGroup(SearchGroup);
}

void UPangeaSearchAreaObjective::OnObjectiveCompleted_Implementation()
{
	StopSearching();
	Super::OnObjectiveCompleted_Implementation();
}

void UPangeaSearchAreaObjective::OnObjectiveInterrupted_Implementation()
{
	StopSearching();
	Super::OnObjectiveInterrupted_Implementation();
}

void UPangeaSearchAreaObjective::HandleAreaSearched(APangeaSearchArea& Area)
{
	if (!bSearching || Area.GetSearchGroup() != SearchGroup)
	{
		return;
	}

	const UPangeaSearchAreaSubsystem* const Subsystem = UWorld::GetSubsystem<UPangeaSearchAreaSubsystem>(GetWorld());
	const bool bFound = Completion == EPangeaSearchCompletion::FirstArea || (Subsystem != nullptr && Subsystem->GetUnsearchedAreaCount(SearchGroup) == 0);
	if (bFound)
	{
		StopSearching();
		CompleteWithFind(Area.GetActorLocation());
	}
}

void UPangeaSearchAreaObjective::CompleteWithFind(const FVector& FindLocation)
{
	// Spawn first: the found actor registers its quest target before the next objective starts and gathers targets.
	SpawnFoundActor(FindLocation);
	CompleteObjective();
}

void UPangeaSearchAreaObjective::SpawnFoundActor(const FVector& FindLocation) const
{
	UWorld* const World = GetWorld();
	if (FoundActorClass == nullptr || World == nullptr || World->GetNetMode() == NM_Client)
	{
		return;
	}

	// Drop the actor onto the ground below the find location; areas are often centred above the terrain.
	FVector SpawnLocation = FindLocation;
	FHitResult Hit;
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(PangeaSearchFoundActor), false);
	if (const APawn* const PlayerPawn = UGameplayStatics::GetPlayerPawn(World, 0))
	{
		QueryParams.AddIgnoredActor(PlayerPawn);
	}

	if (World->LineTraceSingleByChannel(Hit, FindLocation + FVector(0.0f, 0.0f, 500.0f), FindLocation - FVector(0.0f, 0.0f, 3000.0f), ECC_Visibility, QueryParams))
	{
		SpawnLocation = Hit.ImpactPoint + FVector(0.0f, 0.0f, 10.0f);
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	const AActor* const Spawned = World->SpawnActor<AActor>(FoundActorClass, SpawnLocation, FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f), SpawnParameters);
	UE_LOG(LogPangeaSearchArea, Log, TEXT("%s found: spawned %s at %s."), *GetObjectiveTag().ToString(), *GetNameSafe(Spawned), *SpawnLocation.ToString());
}

void UPangeaSearchAreaObjective::StopSearching()
{
	if (!bSearching)
	{
		return;
	}

	bSearching = false;
	if (UPangeaSearchAreaSubsystem* const Subsystem = UWorld::GetSubsystem<UPangeaSearchAreaSubsystem>(GetWorld()))
	{
		Subsystem->OnAreaSearched.Remove(AreaSearchedHandle);
		Subsystem->DeactivateSearchGroup(SearchGroup);
	}

	AreaSearchedHandle.Reset();
}
