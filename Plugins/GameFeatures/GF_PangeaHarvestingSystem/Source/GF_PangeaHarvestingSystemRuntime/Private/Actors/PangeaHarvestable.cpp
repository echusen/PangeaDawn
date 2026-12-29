#include "Actors/PangeaHarvestable.h"

#include "Components/SphereComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"

#include "AMSMapMarkerComponent.h"
#include "ANSUIPlayerSubsystem.h"
#include "AQSQuestFunctionLibrary.h"
#include "AQSQuestManagerComponent.h"
#include "AQSQuestTargetComponent.h"
#include "Components/ACFAbilitySystemComponent.h"
#include "Components/ACFInteractableComponent.h"
#include "Components/ACFInventoryComponent.h"
#include "DataAssets/PangeaHarvestableDefinition.h"
#include "Items/ACFItem.h"
#include "Progression/PangeaProgressionLibrary.h"
#include "Progression/PangeaStatLibrary.h"
#include "Senses/PangeaNoiseLibrary.h"
#include "Settings/PangeaStealthSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaHarvest, Log, All);

namespace PangeaHarvestableHelpers
{
	/** True while Pawn plays the swing: the ACF action Interactable starts on interaction. */
	static bool IsSwinging(const APawn* Pawn, const UACFInteractableComponent& Interactable)
	{
		const UACFAbilitySystemComponent* const Abilities = IsValid(Pawn) ? Pawn->FindComponentByClass<UACFAbilitySystemComponent>() : nullptr;
		return Abilities != nullptr && Abilities->GetCurrentActionTag().IsValid()
			&& Abilities->GetCurrentActionTag() == Interactable.GetInteractionActionTag();
	}
} // namespace PangeaHarvestableHelpers

APangeaHarvestable::APangeaHarvestable()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	InteractionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionVolume"));
	InteractionVolume->SetupAttachment(Root);
	InteractionVolume->InitSphereRadius(150.0f);
	InteractionVolume->SetRelativeLocation(FVector(0.0f, 0.0f, 100.0f));
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	// GameTraceChannel16 is the project's "Interactable" object channel, which the player's interaction sphere overlaps.
	InteractionVolume->SetCollisionObjectType(ECC_GameTraceChannel16);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Overlap);
	InteractionVolume->SetGenerateOverlapEvents(true);

	Interactable = CreateDefaultSubobject<UACFInteractableComponent>(TEXT("Interactable"));
	Interactable->SetupAttachment(Root);

	QuestTarget = CreateDefaultSubobject<UAQSQuestTargetComponent>(TEXT("QuestTarget"));

	QuestMarker = CreateDefaultSubobject<UAMSMapMarkerComponent>(TEXT("QuestMarker"));
	QuestMarker->SetupAttachment(Root);
	QuestMarker->SetRelativeLocation(FVector(0.0f, 0.0f, 200.0f));
}

bool APangeaHarvestable::IsHarvested() const
{
	return Definition != nullptr && HitsTaken >= Definition->SwingsToHarvest;
}

int32 APangeaHarvestable::GetSwingsRemaining() const
{
	return Definition != nullptr ? FMath::Max(0, Definition->SwingsToHarvest - HitsTaken) : 0;
}

float APangeaHarvestable::GetProgressPerSwing() const
{
	return Definition != nullptr ? 1.0f / FMath::Max(1, Definition->SwingsToHarvest) : 0.0f;
}

float APangeaHarvestable::GetHarvestProgress() const
{
	return FMath::Min(1.0f, HitsTaken * GetProgressPerSwing());
}

bool APangeaHarvestable::HasRequiredTool(const APawn* Pawn) const
{
	if (Definition == nullptr || Definition->RequiredTool == nullptr)
	{
		return true;
	}

	const UACFInventoryComponent* const Inventory = FindInventory(Pawn);
	return Inventory != nullptr && Inventory->HasAnyItemOfType(Definition->RequiredTool);
}

bool APangeaHarvestable::RegisterHit(APawn* Harvester)
{
	if (!HasAuthority())
	{
		UE_LOG(LogPangeaHarvest, Warning, TEXT("RegisterHit on %s ignored: only the server lands hits."), *GetName());
		return false;
	}

	if (Definition == nullptr)
	{
		UE_LOG(LogPangeaHarvest, Warning, TEXT("RegisterHit on %s ignored: no harvestable definition is assigned."), *GetName());
		return false;
	}

	if (IsHarvested())
	{
		return false;
	}

	++HitsTaken;
	// The server does not receive OnRep, so run it by hand to share the feedback and shutdown path with clients.
	OnRep_HitsTaken();
	UPangeaNoiseLibrary::MakeNoise(this, Harvester, GetActorLocation(), GetDefault<UPangeaStealthSettings>()->ChopNoise);
	UE_LOG(LogPangeaHarvest, Log, TEXT("%s hit by %s, %d swings left."), *GetName(), *GetNameSafe(Harvester), GetSwingsRemaining());

	if (!IsHarvested())
	{
		return false;
	}

	if (Harvester != nullptr)
	{
		GrantYield(*Harvester);
		UPangeaProgressionLibrary::AwardExperience(Harvester, Definition->Experience, NSLOCTEXT("PangeaHarvest", "Gathering", "Gathering"));
	}

	OnHarvested(Harvester);
	return true;
}

void APangeaHarvestable::OnInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType)
{
	// When the swing cannot start (actions locked, for example), ACF skips the montage and calls this directly. No swing
	// means no hit, and no ability will end to free the node again, so free it here.
	if (HasAuthority() && Interactable->GetInteractionActionTag().IsValid() && !PangeaHarvestableHelpers::IsSwinging(Pawn, *Interactable))
	{
		Interactable->EndInteraction();
		return;
	}

	if (HasAuthority() && IsValid(Pawn) && HasRequiredTool(Pawn))
	{
		RegisterHit(Pawn);
	}
}

void APangeaHarvestable::OnInteractableRegisteredByPawn_Implementation(APawn* Pawn)
{
	if (Definition != nullptr && !IsHarvested() && IsValid(Pawn) && !HasRequiredTool(Pawn))
	{
		ShowMessage(*Pawn, Definition->MissingToolMessage);
	}
}

FText APangeaHarvestable::GetInteractableName_Implementation()
{
	return Interactable->GetInteractableName();
}

bool APangeaHarvestable::CanBeInteracted_Implementation(APawn* Pawn)
{
	// A press during a swing must not count: ACF would land it as an extra hit without a montage.
	return Definition != nullptr && !IsHarvested() && HasRequiredTool(Pawn) && !PangeaHarvestableHelpers::IsSwinging(Pawn, *Interactable);
}

void APangeaHarvestable::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this); // The engine keeps the timers of an actor whose map cell unloads.
	Super::EndPlay(EndPlayReason);
}

void APangeaHarvestable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APangeaHarvestable, HitsTaken);
}

void APangeaHarvestable::PlayHitFeedback()
{
	if (Definition == nullptr)
	{
		return;
	}

	const FVector HitLocation = GetActorLocation() + FVector(0.0f, 0.0f, Definition->HitHeight);
	if (Definition->HitSound != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Definition->HitSound, HitLocation);
	}

	if (Definition->HitEffect != nullptr)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Definition->HitEffect, HitLocation, GetActorRotation());
	}
}

void APangeaHarvestable::OnHarvested(APawn* Harvester)
{
}

void APangeaHarvestable::OnRep_HitsTaken()
{
	PlayHitFeedback();

	if (IsHarvested())
	{
		StopBeingHarvestable();
	}
}

void APangeaHarvestable::StopBeingHarvestable()
{
	if (bStoppedBeingHarvestable)
	{
		return;
	}

	bStoppedBeingHarvestable = true;
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Interactable->SetInteractionEnabled(false);

	// A harvested node leaves the target registry so later objectives skip it.
	if (UAQSQuestManagerComponent* const QuestManager = UAQSQuestFunctionLibrary::GetQuestManager(this); QuestManager != nullptr && IsValid(QuestTarget))
	{
		QuestManager->UnregisterTarget(QuestTarget);
	}

	// The running objective still lists the node, so ACF's marker manager would pin it again on its next refresh.
	// Without a marker component it has nothing to pin; EndPlay of the component removes the current pin.
	if (IsValid(QuestMarker))
	{
		QuestMarker->DestroyComponent();
		QuestMarker = nullptr;
	}
}

void APangeaHarvestable::GrantYield(APawn& Harvester) const
{
	UACFInventoryComponent* const Inventory = FindInventory(&Harvester);
	if (Inventory == nullptr || Definition->YieldItem == nullptr)
	{
		UE_LOG(LogPangeaHarvest, Warning, TEXT("%s harvested by %s without yield: no inventory or no yield item."), *GetName(),
			*Harvester.GetName());
		return;
	}

	const int32 FirstRoll = Definition->RollYieldCount();
	int32 Count = FirstRoll;
	// Whole rolls for sure, and the rest is the chance of one more.
	for (float Rolls = UPangeaStatLibrary::GetLootRolls(&Harvester) - 1.0f; Rolls > 0.0f && FMath::FRand() < Rolls; Rolls -= 1.0f)
	{
		Count = FMath::Max(Count, Definition->RollYieldCount());
	}

	if (Count > 0)
	{
		Inventory->AddItemToInventoryByClass(Definition->YieldItem, Count, false);
	}

	ShowMessage(Harvester, Definition->YieldMessage);
	if (Count > FirstRoll)
	{
		ShowMessage(Harvester, FText::Format(NSLOCTEXT("PangeaHarvest", "LootingHelped", "Your looting bonus found {0} more."), FText::AsNumber(Count - FirstRoll)));
	}
}

UACFInventoryComponent* APangeaHarvestable::FindInventory(const APawn* Pawn)
{
	if (!IsValid(Pawn))
	{
		return nullptr;
	}

	if (UACFInventoryComponent* const Inventory = Pawn->FindComponentByClass<UACFInventoryComponent>())
	{
		return Inventory;
	}

	const AController* const Controller = Pawn->GetController();
	return Controller != nullptr ? Controller->FindComponentByClass<UACFInventoryComponent>() : nullptr;
}

void APangeaHarvestable::ShowMessage(const APawn& Pawn, const FText& Message)
{
	// shortcut: only the local player sees it (listen-server host or standalone); a client RPC is needed for remote clients.
	const APlayerController* const PlayerController = Cast<APlayerController>(Pawn.GetController());
	if (PlayerController == nullptr || !PlayerController->IsLocalController() || Message.IsEmpty())
	{
		return;
	}

	const UGameInstance* const GameInstance = PlayerController->GetGameInstance();
	UANSUIPlayerSubsystem* const UI = GameInstance != nullptr ? GameInstance->GetSubsystem<UANSUIPlayerSubsystem>() : nullptr;
	if (UI != nullptr)
	{
		UI->BroadcastNotification(Message, 3.0f);
	}
}
