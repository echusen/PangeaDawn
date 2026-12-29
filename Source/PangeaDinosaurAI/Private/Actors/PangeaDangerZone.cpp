// Fill out your copyright notice in the Description page of Project Settings.

#include "Actors/PangeaDangerZone.h"

#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

#include "ACFGASStatisticsComponent.h"
#include "ARSFunctionLibrary.h"
#include "Actors/ACFCharacter.h"
#include "Progression/PangeaProgressionLibrary.h"

namespace PangeaDangerZone
{
constexpr float CheckInterval = 0.5f;
}

APangeaDangerZone::APangeaDangerZone()
{
	PrimaryActorTick.bCanEverTick = false;

	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->InitBoxExtent(FVector(1000.0, 1000.0, 500.0));
	// Players are looked up by location, because a rider has no collision of its own.
	Volume->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	WarningMessage = NSLOCTEXT("PangeaDangerZone", "Warning", "You will not survive here on foot. Come back on a stronger creature.");
}

void APangeaDangerZone::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		FTimerHandle CheckTimer;
		GetWorldTimerManager().SetTimer(CheckTimer, this, &APangeaDangerZone::CheckPlayers, PangeaDangerZone::CheckInterval, true);
	}
}

void APangeaDangerZone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this); // The engine keeps the timers of an actor whose map cell unloads.
	Super::EndPlay(EndPlayReason);
}

bool APangeaDangerZone::IsSafeFor(const APawn* Pawn) const
{
	return Pawn != nullptr && SafeMounts.ContainsByPredicate([Pawn](const TSubclassOf<APawn>& Mount) { return Mount != nullptr && Pawn->IsA(Mount); });
}

void APangeaDangerZone::CheckPlayers()
{
	const FBox Region(-Volume->GetUnscaledBoxExtent(), Volume->GetUnscaledBoxExtent());

	for (FConstPlayerControllerIterator Iterator = GetWorld()->GetPlayerControllerIterator(); Iterator; ++Iterator)
	{
		// A mounted player possesses the mount.
		APlayerController* const PlayerController = Iterator->Get();
		AACFCharacter* const Character = PlayerController != nullptr ? PlayerController->GetPawn<AACFCharacter>() : nullptr;
		const bool bInside = Character != nullptr
			&& Region.IsInsideOrOn(Volume->GetComponentTransform().InverseTransformPosition(Character->GetActorLocation()));
		if (!bInside || !Character->IsAlive() || IsSafeFor(Character))
		{
			ExposedSeconds.Remove(PlayerController);
			continue;
		}

		float* Exposed = ExposedSeconds.Find(PlayerController);
		if (Exposed == nullptr)
		{
			Exposed = &ExposedSeconds.Add(PlayerController, 0.0f);
			UPangeaProgressionLibrary::ShowNotification(Character, WarningMessage, 5.0f);
		}

		*Exposed += PangeaDangerZone::CheckInterval;
		UACFGASStatisticsComponent* const Statistics = Character->FindComponentByClass<UACFGASStatisticsComponent>();
		if (*Exposed > GraceSeconds && Statistics != nullptr)
		{
			Statistics->ModifyStatistic(UARSFunctionLibrary::GetHealthTag(), -DamagePerSecond * PangeaDangerZone::CheckInterval);
		}
	}
}
