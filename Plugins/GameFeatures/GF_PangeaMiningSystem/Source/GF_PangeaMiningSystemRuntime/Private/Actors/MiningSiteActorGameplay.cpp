#include "Actors/MiningSiteActor.h"

#include "Blueprint/UserWidget.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SphereComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "Actors/ACFCharacter.h"
#include "Actors/MiningScreenHost.h"
#include "Components/ACFInteractionComponent.h"
#include "Components/ACFStorageComponent.h"
#include "Components/MiningSiteComponent.h"
#include "DataAssets/MiningSiteDefinition.h"
#include "Items/ACFItem.h"
#include "Settings/PangeaMiningSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaMiningSiteActorInteraction, Log, All);

void AMiningSiteActor::HandleSiteLevelChanged(int32 OldLevel, int32 NewLevel)
{
	UE_LOG(LogPangeaMiningSiteActorInteraction,
		Log,
		TEXT("Mining site actor received level change. Actor=%s OldLevel=%d NewLevel=%d"),
		*GetNameSafe(this),
		OldLevel,
		NewLevel);
	RefreshLevelVisuals();
	RefreshSiteChest();
	ConfigureSmartObjectComponents();
	RefreshPresentationActors();
	UpdatePresentationActorMovement();
	UpdateStatusText();
}

void AMiningSiteActor::HandleShipmentResolved(const FMiningItemQuantity& RequestedShipment, int32 DeliveredQuantity, bool bLost)
{
	UACFStorageComponent* const SettlementStorage =
		SettlementResourceActor != nullptr ? SettlementResourceActor->FindComponentByClass<UACFStorageComponent>() : nullptr;
	const TSubclassOf<UACFItem> DeliveredItemClass =
		RequestedShipment.ItemClass && RequestedShipment.ItemClass->IsChildOf(UACFItem::StaticClass()) ? RequestedShipment.ItemClass.Get() : nullptr;

	if (!bLost && DeliveredQuantity > 0 && SettlementStorage != nullptr && DeliveredItemClass)
	{
		SettlementStorage->AddItem(FBaseItem(DeliveredItemClass, DeliveredQuantity));
	}

	UE_LOG(LogPangeaMiningSiteActorInteraction,
		Log,
		TEXT("Mining site shipment handled. Actor=%s Settlement=%s ItemClass=%s Delivered=%d Lost=%s"),
		*GetNameSafe(this),
		*GetNameSafe(SettlementResourceActor),
		*GetNameSafe(DeliveredItemClass.Get()),
		DeliveredQuantity,
		bLost ? TEXT("true") : TEXT("false"));
}

void AMiningSiteActor::OnInteractedByPawn_Implementation(APawn* Pawn, const FString& interactionType)
{
	if (interactionType == TEXT("Mining.RecruitWorker"))
	{
		// Routed by the pawn-owned ACF InteractionComponent, not an RPC on the unowned site.
		if (HasAuthority() && CanRecruitFromInteraction(Pawn))
		{
			MiningSiteComponent->RecruitWorker(ResolveUpgradeCostContext(Pawn));
		}

		return;
	}

	if (HandleCreatureInteraction(Pawn, interactionType))
	{
		return;
	}

	UE_LOG(LogPangeaMiningSiteActorInteraction,
		Log,
		TEXT("Mining site interaction accepted. Actor=%s Interactor=%s CanUpgrade=%s Level=%d"),
		*GetNameSafe(this),
		*GetNameSafe(Pawn),
		CanUpgradeFromInteraction(Pawn) ? TEXT("true") : TEXT("false"),
		MiningSiteComponent != nullptr ? MiningSiteComponent->GetCurrentLevel() : INDEX_NONE);
}

void AMiningSiteActor::OnLocalInteractedByPawn_Implementation(APawn* Pawn, const FString& interactionType)
{
	if (interactionType.StartsWith(TEXT("Mining."))) // Buttons of the open menu, not a request to open it.
	{
		return;
	}

	UE_LOG(LogPangeaMiningSiteActorInteraction,
		Log,
		TEXT("Mining site locally interacted. Actor=%s Pawn=%s Level=%d"),
		*GetNameSafe(this),
		*GetNameSafe(Pawn),
		MiningSiteComponent != nullptr ? MiningSiteComponent->GetCurrentLevel() : INDEX_NONE);
	OpenInteractionMenu(Pawn);
}

void AMiningSiteActor::UpdateStatusText()
{
	if (StatusText == nullptr || MiningSiteComponent == nullptr)
	{
		return;
	}

	StatusText->SetText(FText::FormatNamed(GetDefault<UPangeaMiningSettings>()->MineSignText,
		TEXT("Level"),
		FText::AsNumber(MiningSiteComponent->GetCurrentLevel()),
		TEXT("Stored"),
		FText::AsNumber(MiningSiteComponent->GetStoredUnits()),
		TEXT("Capacity"),
		FText::AsNumber(MiningSiteComponent->GetStorageCapacity())));
}

void AMiningSiteActor::OnInteractableRegisteredByPawn_Implementation(APawn* Pawn)
{
	UE_LOG(LogPangeaMiningSiteActorInteraction, Log, TEXT("Mining site interactable registered. Actor=%s Pawn=%s"), *GetNameSafe(this), *GetNameSafe(Pawn));
}

void AMiningSiteActor::OnInteractableUnregisteredByPawn_Implementation(APawn* Pawn)
{
	UE_LOG(LogPangeaMiningSiteActorInteraction, Log, TEXT("Mining site interactable unregistered. Actor=%s Pawn=%s"), *GetNameSafe(this), *GetNameSafe(Pawn));
}

FText AMiningSiteActor::GetInteractableName_Implementation()
{
	if (MiningSiteComponent == nullptr || !MiningSiteComponent->IsEstablished())
	{
		return FText::GetEmpty();
	}

	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	const FText& Prompt = MiningSiteComponent->CanUpgradeSite() ? Settings->UpgradePromptText : Settings->MinePromptText;

	return FText::FormatNamed(Prompt, TEXT("Level"), FText::AsNumber(MiningSiteComponent->GetCurrentLevel()));
}

bool AMiningSiteActor::CanBeInteracted_Implementation(APawn* Pawn)
{
	return Pawn != nullptr && MiningSiteComponent != nullptr && MiningSiteComponent->IsEstablished();
}

void AMiningSiteActor::OpenInteractionMenu(APawn* InteractingPawn)
{
	if (InteractingPawn == nullptr)
	{
		return;
	}

	if (ActiveMenuWidget.IsValid())
	{
		MiningScreenHost::Close(ActiveMenuWidget.Get());
	}

	ActiveMenuWidget = nullptr;

	APlayerController* const PlayerController = Cast<APlayerController>(InteractingPawn->GetController());
	if (PlayerController == nullptr || !PlayerController->IsLocalController() || PlayerController->GetLocalPlayer() == nullptr)
	{
		return;
	}

	ActiveMenuWidget = MiningScreenHost::Open(PlayerController, TEXT("UI.Widget.Pangea.MiningSite"));
	if (!ActiveMenuWidget.IsValid())
	{
		return;
	}

	if (UFunction* InitializeFunction = ActiveMenuWidget.Get()->FindFunction(TEXT("InitializeFromSite")))
	{
		struct FInitializeFromSiteParams
		{
			AMiningSiteActor* InSiteActor;
			APawn* InInteractingPawn;
		};

		FInitializeFromSiteParams Params{ this, InteractingPawn };
		ActiveMenuWidget.Get()->ProcessEvent(InitializeFunction, &Params);
	}
}

void AMiningSiteActor::ClearActiveMenuWidget(UUserWidget* Widget)
{
	if (Widget == nullptr || ActiveMenuWidget.Get() == Widget)
	{
		ActiveMenuWidget = nullptr;
	}
}

bool AMiningSiteActor::CanUpgradeFromInteraction(APawn* InteractingPawn) const
{
	if (MiningSiteComponent == nullptr || !MiningSiteComponent->IsEstablished() || !MiningSiteComponent->CanUpgradeSite())
	{
		return false;
	}

	TArray<FMiningItemQuantity> UpgradeCost;
	MiningSiteComponent->GetNextUpgradeCost(UpgradeCost);

	if (UpgradeCost.IsEmpty())
	{
		return true;
	}

	UObject* const CostContext = const_cast<UObject*>(ResolveUpgradeCostContext(InteractingPawn));
	const bool bCanUpgrade = MiningSiteComponent->CanPurchaseUpgrade(CostContext);
	UE_LOG(LogPangeaMiningSiteActorInteraction,
		Verbose,
		TEXT("CanUpgradeFromInteraction evaluated. Actor=%s Interactor=%s CostContext=%s Settlement=%s Result=%s Level=%d"),
		*GetNameSafe(this),
		*GetNameSafe(InteractingPawn),
		*GetNameSafe(CostContext),
		*GetNameSafe(SettlementResourceActor),
		bCanUpgrade ? TEXT("true") : TEXT("false"),
		MiningSiteComponent->GetCurrentLevel());
	return bCanUpgrade;
}

void AMiningSiteActor::ServerPurchaseNextUpgrade_Implementation(APawn* InteractingPawn)
{
	if (MiningSiteComponent == nullptr || !MiningSiteComponent->IsEstablished())
	{
		return;
	}

	UObject* const CostContext = ResolveUpgradeCostContext(InteractingPawn);
	const bool bResult = MiningSiteComponent->PurchaseUpgrade(CostContext);
	UE_LOG(LogPangeaMiningSiteActorInteraction,
		Log,
		TEXT("ServerPurchaseNextUpgrade resolved. Actor=%s Interactor=%s CostContext=%s Result=%s Level=%d"),
		*GetNameSafe(this),
		*GetNameSafe(InteractingPawn),
		*GetNameSafe(CostContext),
		bResult ? TEXT("true") : TEXT("false"),
		MiningSiteComponent->GetCurrentLevel());
}

void AMiningSiteActor::ServerSyncProduction_Implementation()
{
	if (MiningSiteComponent == nullptr)
	{
		return;
	}

	MiningSiteComponent->SyncProductionFromWorldTime();
	UpdateStatusText();
	UE_LOG(LogPangeaMiningSiteActorInteraction,
		Log,
		TEXT("ServerSyncProduction resolved. Actor=%s Stored=%d/%d Level=%d"),
		*GetNameSafe(this),
		MiningSiteComponent->GetStoredUnits(),
		MiningSiteComponent->GetStorageCapacity(),
		MiningSiteComponent->GetCurrentLevel());
}

void AMiningSiteActor::ServerAdvanceOneSimulatedDay_Implementation()
{
	if (MiningSiteComponent == nullptr || MiningSiteComponent->SiteDefinition == nullptr)
	{
		return;
	}

	const float SimulatedDaySeconds = FMath::Max(1.0f, MiningSiteComponent->SiteDefinition->SimulatedDaySeconds);
	const int32 ProducedQuantity = MiningSiteComponent->ProduceForElapsedSeconds(SimulatedDaySeconds);
	MiningSiteComponent->TryAutoShipment();
	UpdateStatusText();

	UE_LOG(LogPangeaMiningSiteActorInteraction,
		Log,
		TEXT("ServerAdvanceOneSimulatedDay resolved. Actor=%s Produced=%d Stored=%d/%d Level=%d"),
		*GetNameSafe(this),
		ProducedQuantity,
		MiningSiteComponent->GetStoredUnits(),
		MiningSiteComponent->GetStorageCapacity(),
		MiningSiteComponent->GetCurrentLevel());
}

void AMiningSiteActor::RefreshLocalInteractionRegistration()
{
	if (InteractionSphere == nullptr)
	{
		return;
	}

	TArray<AActor*> OverlappingActors;
	InteractionSphere->GetOverlappingActors(OverlappingActors, APawn::StaticClass());

	for (AActor* OverlappingActor : OverlappingActors)
	{
		if (APawn* OverlappingPawn = Cast<APawn>(OverlappingActor))
		{
			if (UACFInteractionComponent* InteractionComponent = OverlappingPawn->FindComponentByClass<UACFInteractionComponent>())
			{
				RegisterWithInteractionComponent(InteractionComponent);
			}
		}
	}
}

void AMiningSiteActor::RegisterWithInteractionComponent(UACFInteractionComponent* InteractionComponent)
{
	if (InteractionComponent == nullptr)
	{
		return;
	}

	InteractionComponent->RegisterInteractable(this);
	RegisteredInteractionComponents.AddUnique(InteractionComponent);
}

void AMiningSiteActor::UnregisterFromInteractionComponent(UACFInteractionComponent* InteractionComponent)
{
	if (InteractionComponent == nullptr)
	{
		return;
	}

	InteractionComponent->UnregisterInteractable(this);
	RegisteredInteractionComponents.RemoveAll(
		[InteractionComponent](const TWeakObjectPtr<UACFInteractionComponent>& Entry) { return Entry.Get() == InteractionComponent; });
}

void AMiningSiteActor::RegisterChestWithInteractionComponent(UACFInteractionComponent* InteractionComponent)
{
	if (InteractionComponent == nullptr || SpawnedSiteChest == nullptr)
	{
		return;
	}

	InteractionComponent->RegisterInteractable(SpawnedSiteChest);
}

void AMiningSiteActor::UnregisterChestFromInteractionComponent(UACFInteractionComponent* InteractionComponent)
{
	if (InteractionComponent == nullptr || SpawnedSiteChest == nullptr)
	{
		return;
	}

	InteractionComponent->UnregisterInteractable(SpawnedSiteChest);
}

UObject* AMiningSiteActor::ResolveUpgradeCostContext(APawn* InteractingPawn) const
{
	if (SettlementResourceActor != nullptr)
	{
		return SettlementResourceActor;
	}

	return InteractingPawn;
}

void AMiningSiteActor::HandleInteractionBegin(UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (APawn* OverlappingPawn = Cast<APawn>(OtherActor))
	{
		RegisterWithInteractionComponent(OverlappingPawn->FindComponentByClass<UACFInteractionComponent>());
		UE_LOG(LogPangeaMiningSiteActorInteraction,
			Log,
			TEXT("Mining site overlap begin. Actor=%s Interactor=%s"),
			*GetNameSafe(this),
			*GetNameSafe(OverlappingPawn));
	}
}

void AMiningSiteActor::HandleInteractionEnd(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (APawn* OverlappingPawn = Cast<APawn>(OtherActor))
	{
		UnregisterFromInteractionComponent(OverlappingPawn->FindComponentByClass<UACFInteractionComponent>());
		UE_LOG(LogPangeaMiningSiteActorInteraction,
			Log,
			TEXT("Mining site overlap end. Actor=%s Interactor=%s"),
			*GetNameSafe(this),
			*GetNameSafe(OverlappingPawn));
	}
}

void AMiningSiteActor::HandleSiteChestInteractionBegin(UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (APawn* OverlappingPawn = Cast<APawn>(OtherActor))
	{
		RegisterChestWithInteractionComponent(OverlappingPawn->FindComponentByClass<UACFInteractionComponent>());
		UE_LOG(LogPangeaMiningSiteActorInteraction,
			Log,
			TEXT("Mining site chest overlap begin. Site=%s Chest=%s Interactor=%s"),
			*GetNameSafe(this),
			*GetNameSafe(SpawnedSiteChest),
			*GetNameSafe(OverlappingPawn));
	}
}

void AMiningSiteActor::HandleSiteChestInteractionEnd(
	UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (APawn* OverlappingPawn = Cast<APawn>(OtherActor))
	{
		UnregisterChestFromInteractionComponent(OverlappingPawn->FindComponentByClass<UACFInteractionComponent>());
		UE_LOG(LogPangeaMiningSiteActorInteraction,
			Log,
			TEXT("Mining site chest overlap end. Site=%s Chest=%s Interactor=%s"),
			*GetNameSafe(this),
			*GetNameSafe(SpawnedSiteChest),
			*GetNameSafe(OverlappingPawn));
	}
}
