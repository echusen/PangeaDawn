// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#include "Actors/PangeaWildNest.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#include "Characters/PDDinosaurBase.h"
#include "Components/ACFInteractableComponent.h"
#include "Components/ACFInventoryComponent.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Helpers/PangeaBreedingLibrary.h"
#include "Items/PangeaEggItem.h"
#include "Progression/PangeaProgressionLibrary.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaNest, Log, All);

APangeaWildNest::APangeaWildNest()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	NestMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("NestMesh"));
	NestMesh->SetupAttachment(Root);

	EggMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EggMesh"));
	EggMesh->SetupAttachment(Root);
	EggMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	InteractionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionVolume"));
	InteractionVolume->SetupAttachment(Root);
	InteractionVolume->InitSphereRadius(200.0f);
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	// GameTraceChannel16 is the project's "Interactable" object channel, which the player's interaction sphere overlaps.
	InteractionVolume->SetCollisionObjectType(ECC_GameTraceChannel16);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Overlap);
	InteractionVolume->SetGenerateOverlapEvents(true);

	Interactable = CreateDefaultSubobject<UACFInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(Root);
}

void APangeaWildNest::BeginPlay()
{
	Super::BeginPlay();

	// Empty at this point only when its map cell loads again.
	if (HasAuthority() && !bHasEgg)
	{
		StartRespawnTimer();
	}
}

void APangeaWildNest::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this); // The engine keeps the timers of an actor whose map cell unloads.
	Super::EndPlay(EndPlayReason);
}

bool APangeaWildNest::StealEgg(APawn* Thief)
{
	if (!HasAuthority() || !bHasEgg || !IsValid(Thief))
	{
		return false;
	}

	if (EggItem == nullptr)
	{
		UE_LOG(LogPangeaNest, Warning, TEXT("%s has no EggItem assigned, so its egg cannot be stolen."), *GetName());
		return false;
	}

	UACFInventoryComponent* const Inventory = Thief->FindComponentByClass<UACFInventoryComponent>();
	if (Inventory == nullptr || Inventory->NumberOfItemCanTake(EggItem) < 1)
	{
		UPangeaProgressionLibrary::ShowNotification(Thief, NSLOCTEXT("PangeaNest", "CannotCarryEgg", "You cannot carry the egg. Make room in your inventory."));
		return false;
	}

	Inventory->AddItemToInventoryByClass(EggItem, 1, false);
	SetHasEgg(false);
	StartRespawnTimer();

	UPangeaProgressionLibrary::AwardExperience(Thief, StealExperience, NSLOCTEXT("PangeaNest", "EggStolen", "Egg stolen"));
	ProvokeParents(*Thief);
	OnEggStolen.Broadcast(Thief);

	return true;
}

void APangeaWildNest::ProvokeParents(APawn& Thief) const
{
	const UPangeaCreatureDefinition* const EggDefinition = EggItem->GetDefaultObject<UPangeaEggItem>()->CreatureDefinition;
	if (EggDefinition == nullptr)
	{
		return;
	}

	int32 ProvokedCount = 0;

	for (TActorIterator<APDDinosaurBase> Dinosaur(GetWorld()); Dinosaur; ++Dinosaur)
	{
		const UPangeaCreatureDefinition* const Definition = UPangeaBreedingLibrary::GetCreatureDefinitionFromActor(*Dinosaur);
		if (Definition != nullptr && Definition->SpeciesId == EggDefinition->SpeciesId
			&& FVector::DistSquared(Dinosaur->GetActorLocation(), GetActorLocation()) <= FMath::Square(GuardRadius))
		{
			Dinosaur->Provoke(&Thief);
			ProvokedCount += Dinosaur->IsProvoked() ? 1 : 0;
		}
	}

	if (ProvokedCount > 0)
	{
		UPangeaProgressionLibrary::ShowNotification(&Thief, NSLOCTEXT("PangeaNest", "ParentsProvoked", "The parents saw you. Fight or run!"));
	}

	UE_LOG(LogPangeaNest, Log, TEXT("%s robbed by %s, %d parents provoked."), *GetName(), *Thief.GetName(), ProvokedCount);
}

void APangeaWildNest::StartRespawnTimer()
{
	if (RespawnSeconds > 0.0f)
	{
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &APangeaWildNest::LayEgg, RespawnSeconds, false);
	}
}

void APangeaWildNest::OnLoaded_Implementation()
{
	GetWorldTimerManager().ClearTimer(RespawnTimer);
	RefreshEgg();

	if (!bHasEgg)
	{
		StartRespawnTimer();
	}
}

void APangeaWildNest::LayEgg()
{
	SetHasEgg(true);
}

void APangeaWildNest::SetHasEgg(const bool bNewHasEgg)
{
	bHasEgg = bNewHasEgg;
	// The server does not receive OnRep, so run it by hand.
	OnRep_HasEgg();
}

void APangeaWildNest::OnRep_HasEgg()
{
	RefreshEgg();

	if (!bHasEgg && AlarmSound != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, AlarmSound, GetActorLocation());
	}
}

void APangeaWildNest::RefreshEgg()
{
	EggMesh->SetVisibility(bHasEgg, true);
	InteractionVolume->SetCollisionEnabled(bHasEgg ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
	Interactable->SetInteractionEnabled(bHasEgg);
	// The last interaction left the component busy, which would block the next egg.
	Interactable->EndInteraction();
}

void APangeaWildNest::OnInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType)
{
	if (HasAuthority() && !StealEgg(Pawn))
	{
		Interactable->EndInteraction();
	}
}

FText APangeaWildNest::GetInteractableName_Implementation()
{
	return Interactable->GetInteractableName();
}

bool APangeaWildNest::CanBeInteracted_Implementation(APawn* Pawn)
{
	return bHasEgg;
}

void APangeaWildNest::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APangeaWildNest, bHasEgg);
}
