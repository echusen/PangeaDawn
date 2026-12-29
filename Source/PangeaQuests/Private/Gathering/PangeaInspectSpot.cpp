#include "Gathering/PangeaInspectSpot.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "Components/ACFInteractableComponent.h"
#include "Components/ACFInventoryComponent.h"
#include "Items/ACFItem.h"
#include "PangeaQuestNotifications.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "Progression/PangeaStatLibrary.h"
#include "WorldState/PangeaWorldStateSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaInspect, Log, All);

APangeaInspectSpot::APangeaInspectSpot()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	InteractionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionVolume"));
	InteractionVolume->SetupAttachment(Root);
	InteractionVolume->InitSphereRadius(120.0f);
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	// GameTraceChannel16 is the project's "Interactable" object channel, which the player's interaction sphere overlaps.
	InteractionVolume->SetCollisionObjectType(ECC_GameTraceChannel16);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Overlap);
	InteractionVolume->SetGenerateOverlapEvents(true);

	Interactable = CreateDefaultSubobject<UACFInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(Root);

	FoundMessage = NSLOCTEXT("PangeaQuests", "FeathersAcquired", "Colourful feathers acquired.");
	NothingFoundMessage = NSLOCTEXT("PangeaQuests", "NothingFound", "Nothing of use here.");
}

void APangeaInspectSpot::OnInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType)
{
	if (!HasAuthority() || bInspected || !IsValid(Pawn))
	{
		return;
	}

	bInspected = true;
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Interactable->SetInteractionEnabled(false);

	const APlayerController* const PlayerController = Cast<APlayerController>(Pawn->GetController());
	const float Roll = FMath::FRand();
	const bool bFound = FoundItem != nullptr && Roll < GetFindChance(Pawn);
	if (!bFound)
	{
		PangeaQuestNotifications::Show(PlayerController, NothingFoundMessage, 3.0f);
		SetLifeSpan(LingerSeconds);
		return;
	}

	UACFInventoryComponent* Inventory = Pawn->FindComponentByClass<UACFInventoryComponent>();
	if (Inventory == nullptr && Pawn->GetController() != nullptr)
	{
		Inventory = Pawn->GetController()->FindComponentByClass<UACFInventoryComponent>();
	}

	if (Inventory != nullptr)
	{
		Inventory->AddItemToInventoryByClass(FoundItem, FoundCount, false);
	}

	if (UPangeaWorldStateSubsystem* const WorldState = UPangeaWorldStateSubsystem::Get(this); WorldState != nullptr && FoundFlag.IsValid())
	{
		WorldState->SetValue(FoundFlag, 1);
	}

	UE_LOG(LogPangeaInspect, Log, TEXT("%s: %s found %s."), *GetName(), *Pawn->GetName(), *GetNameSafe(FoundItem));
	PangeaQuestNotifications::Show(PlayerController, FoundMessage, 3.0f);
	if (Roll >= FindChance)
	{
		PangeaQuestNotifications::Show(PlayerController, NSLOCTEXT("PangeaQuests", "LootingHelped", "You would have missed it without your looting bonus."), 3.0f);
	}

	SetLifeSpan(LingerSeconds);
}

FText APangeaInspectSpot::GetInteractableName_Implementation()
{
	return Interactable->GetInteractableName();
}

bool APangeaInspectSpot::CanBeInteracted_Implementation(APawn* Pawn)
{
	return !bInspected;
}

float APangeaInspectSpot::GetFindChance(const APawn* Looter) const
{
	return 1.0f - FMath::Pow(1.0f - FindChance, UPangeaStatLibrary::GetLootRolls(Looter));
}
