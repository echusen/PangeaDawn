#include "Creatures/PangeaRepelGroupObjective.h"

#include "Engine/World.h"
#include "TimerManager.h"

#include "ACFAITypes.h"
#include "Actors/ACFCharacter.h"
#include "Components/ACFGroupAIComponent.h"
#include "Creatures/PangeaCreatureFleeComponent.h"
#include "WorldState/PangeaWorldStateSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaRepelGroup, Log, All);

void UPangeaRepelGroupObjective::OnObjectiveStarted_Implementation()
{
	Super::OnObjectiveStarted_Implementation();

	UWorld* const World = GetWorld();
	if (World == nullptr || World->GetNetMode() == NM_Client)
	{
		return;
	}

	const UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(World);
	if (SkipWhenSet.IsValid() && WorldState != nullptr && WorldState->IsSet(SkipWhenSet))
	{
		UE_LOG(LogPangeaRepelGroup, Log, TEXT("%s skipped: %s is set."), *GetObjectiveTag().ToString(), *SkipWhenSet.ToString());
		CompleteObjective();
		return;
	}

	bRunning = true;
	bAnyTracked = false;
	StartTime = World->GetTimeSeconds();
	for (const AActor* const Target : GetObjectiveTargetsActors())
	{
		if (UACFGroupAIComponent* const Group = IsValid(Target) ? Target->FindComponentByClass<UACFGroupAIComponent>() : nullptr)
		{
			Groups.Add(Group);
			Group->SpawnGroup();
		}
	}

	if (Groups.IsEmpty())
	{
		UE_LOG(LogPangeaRepelGroup, Warning, TEXT("%s: no target has an ACF group component."), *GetObjectiveTag().ToString());
	}

	World->GetTimerManager().SetTimer(CheckTimer, this, &UPangeaRepelGroupObjective::CheckCreatures, CheckInterval, true);
	CheckCreatures();
}

void UPangeaRepelGroupObjective::OnObjectiveCompleted_Implementation()
{
	StopTracking();
	Super::OnObjectiveCompleted_Implementation();
}

void UPangeaRepelGroupObjective::OnObjectiveInterrupted_Implementation()
{
	for (UACFGroupAIComponent* const Group : Groups)
	{
		if (IsValid(Group))
		{
			Group->DespawnGroup();
		}
	}

	StopTracking();
	Super::OnObjectiveInterrupted_Implementation();
}

void UPangeaRepelGroupObjective::HandleCreatureDeath(AACFCharacter* Creature)
{
	ResolveCreature(Creature, SlainCounter);
}

void UPangeaRepelGroupObjective::HandleCreatureFled(UPangeaCreatureFleeComponent* FleeComponent)
{
	ResolveCreature(FleeComponent != nullptr ? Cast<AACFCharacter>(FleeComponent->GetOwner()) : nullptr, FledCounter);
}

void UPangeaRepelGroupObjective::CheckCreatures()
{
	if (!bRunning)
	{
		return;
	}

	// Groups may spawn over several frames, so new agents are picked up on every check.
	for (const UACFGroupAIComponent* const Group : Groups)
	{
		TArray<FAIAgentsInfo> Agents;
		if (IsValid(Group))
		{
			Group->GetGroupAgents(Agents);
		}

		for (const FAIAgentsInfo& Agent : Agents)
		{
			AACFCharacter* const Creature = Agent.AICharacter;
			if (IsValid(Creature) && Creature->IsAlive() && !Creatures.Contains(Creature))
			{
				TrackCreature(*Creature);
			}
		}
	}

	// A creature removed some other way (despawn, level unload) no longer blocks the objective.
	Creatures.RemoveAll([](const TWeakObjectPtr<AACFCharacter>& Creature) { return !Creature.IsValid(); });

	const bool bNothingSpawned = !bAnyTracked && GetWorld()->GetTimeSeconds() - StartTime > 5.0;
	if ((bAnyTracked && Creatures.IsEmpty()) || bNothingSpawned)
	{
		UE_CLOG(bNothingSpawned, LogPangeaRepelGroup, Warning, TEXT("%s: nothing spawned within 5 seconds, completing."), *GetObjectiveTag().ToString());
		StopTracking();
		CompleteObjective();
	}
}

void UPangeaRepelGroupObjective::TrackCreature(AACFCharacter& Creature)
{
	Creatures.Add(&Creature);
	bAnyTracked = true;
	Creature.OnDeath.AddUniqueDynamic(this, &UPangeaRepelGroupObjective::HandleCreatureDeath);
	if (UPangeaCreatureFleeComponent* const FleeComponent = Creature.FindComponentByClass<UPangeaCreatureFleeComponent>())
	{
		FleeComponent->OnFled.AddUniqueDynamic(this, &UPangeaRepelGroupObjective::HandleCreatureFled);
	}
}

void UPangeaRepelGroupObjective::ResolveCreature(const AACFCharacter* Creature, const FGameplayTag& Counter)
{
	const int32 RemovedCount = Creature != nullptr && bRunning
		? Creatures.RemoveAll([Creature](const TWeakObjectPtr<AACFCharacter>& Tracked) { return Tracked.Get() == Creature; })
		: 0;
	if (RemovedCount == 0)
	{
		return;
	}

	if (UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(GetWorld()); WorldState != nullptr && Counter.IsValid())
	{
		WorldState->AddValue(Counter, 1);
	}

	UE_LOG(LogPangeaRepelGroup,
		Log,
		TEXT("%s: %s resolved (%s), %d left."),
		*GetObjectiveTag().ToString(),
		*Creature->GetName(),
		*Counter.ToString(),
		Creatures.Num());

	if (Creatures.IsEmpty())
	{
		StopTracking();
		CompleteObjective();
	}
}

void UPangeaRepelGroupObjective::StopTracking()
{
	if (!bRunning)
	{
		return;
	}

	bRunning = false;
	if (const UWorld* const World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CheckTimer);
	}

	for (const TWeakObjectPtr<AACFCharacter>& Creature : Creatures)
	{
		if (Creature.IsValid())
		{
			Creature->OnDeath.RemoveDynamic(this, &UPangeaRepelGroupObjective::HandleCreatureDeath);
			if (UPangeaCreatureFleeComponent* const FleeComponent = Creature->FindComponentByClass<UPangeaCreatureFleeComponent>())
			{
				FleeComponent->OnFled.RemoveDynamic(this, &UPangeaRepelGroupObjective::HandleCreatureFled);
			}
		}
	}

	Creatures.Reset();
	Groups.Reset();
}
