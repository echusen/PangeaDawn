#include "Gathering/PangeaFellableTree.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

#include "Components/ACFInteractableComponent.h"
#include "Components/ACFInventoryComponent.h"
#include "Items/ACFItem.h"
#include "PangeaQuestNotifications.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaTree, Log, All);

APangeaFellableTree::APangeaFellableTree()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	TreeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TreeMesh"));
	TreeMesh->SetupAttachment(Root);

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

	MissingToolMessage = NSLOCTEXT("PangeaQuests", "TreeNeedsAxe", "I need an axe to fell this tree.");
	YieldMessage = NSLOCTEXT("PangeaQuests", "TimberAcquired", "Timber acquired.");
}

bool APangeaFellableTree::IsFelled() const
{
	return bFelled;
}

bool APangeaFellableTree::HasRequiredTool(const APawn* Pawn) const
{
	if (RequiredTool == nullptr)
	{
		return true;
	}

	const UACFInventoryComponent* const Inventory = FindInventory(Pawn);
	return Inventory != nullptr && Inventory->HasAnyItemOfType(RequiredTool);
}

void APangeaFellableTree::OnInteractedByPawn_Implementation(APawn* Pawn, const FString& InteractionType)
{
	if (!HasAuthority() || bFelled || !IsValid(Pawn) || !HasRequiredTool(Pawn))
	{
		return;
	}

	Fell(*Pawn);
}

void APangeaFellableTree::OnInteractableRegisteredByPawn_Implementation(APawn* Pawn)
{
	if (!bFelled && IsValid(Pawn) && !HasRequiredTool(Pawn))
	{
		PangeaQuestNotifications::Show(Cast<APlayerController>(Pawn->GetController()), MissingToolMessage, 3.0f);
	}
}

FText APangeaFellableTree::GetInteractableName_Implementation()
{
	return Interactable->GetInteractableName();
}

bool APangeaFellableTree::CanBeInteracted_Implementation(APawn* Pawn)
{
	return !bFelled && HasRequiredTool(Pawn);
}

void APangeaFellableTree::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APangeaFellableTree, FallDirection);
}

void APangeaFellableTree::OnRep_FallDirection()
{
	StartFalling();
}

void APangeaFellableTree::Fell(APawn& Woodcutter)
{
	if (UACFInventoryComponent* const Inventory = FindInventory(&Woodcutter); Inventory != nullptr && YieldItem != nullptr)
	{
		Inventory->AddItemToInventoryByClass(YieldItem, YieldCount, false);
	}

	PangeaQuestNotifications::Show(Cast<APlayerController>(Woodcutter.GetController()), YieldMessage, 3.0f);

	// The tree falls away from whoever cut it.
	FVector Away = GetActorLocation() - Woodcutter.GetActorLocation();
	Away.Z = 0.0f;
	FallDirection = Away.GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector());
	UE_LOG(LogPangeaTree, Log, TEXT("%s felled by %s."), *GetName(), *Woodcutter.GetName());
	StartFalling();
}

void APangeaFellableTree::StartFalling()
{
	if (bFelled || FallDirection.IsNearlyZero())
	{
		return;
	}

	bFelled = true;
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Interactable->SetInteractionEnabled(false);
	StandingRotation = TreeMesh->GetComponentQuat();
	FallStartTime = GetWorld()->GetTimeSeconds();
	GetWorldTimerManager().SetTimer(FallTimer, this, &APangeaFellableTree::UpdateFall, 1.0f / 60.0f, true);
}

void APangeaFellableTree::UpdateFall()
{
	const float Alpha = FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - FallStartTime) / FallSeconds, 0.0f, 1.0f);

	// Ease in: the trunk starts slowly and speeds up the way a falling tree does.
	const float Angle = FMath::DegreesToRadians(FallAngle) * Alpha * Alpha;
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, FVector(FallDirection)).GetSafeNormal();
	TreeMesh->SetWorldRotation(FQuat(Axis, Angle) * StandingRotation);

	if (Alpha >= 1.0f)
	{
		GetWorldTimerManager().ClearTimer(FallTimer);
		FinishFall();
	}
}

void APangeaFellableTree::FinishFall()
{
	if (HasAuthority() && DropSpotClass != nullptr && FMath::FRand() < DropSpotChance)
	{
		const FVector SpotLocation = GetActorLocation() + FVector(FallDirection) * DropSpotDistance;
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		GetWorld()->SpawnActor<AActor>(DropSpotClass, SpotLocation, FRotator(0.0f, FallDirection.Rotation().Yaw, 0.0f), SpawnParameters);
	}

	if (HasAuthority() && LingerSeconds > 0.0f)
	{
		SetLifeSpan(LingerSeconds);
	}
}

UACFInventoryComponent* APangeaFellableTree::FindInventory(const APawn* Pawn)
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
