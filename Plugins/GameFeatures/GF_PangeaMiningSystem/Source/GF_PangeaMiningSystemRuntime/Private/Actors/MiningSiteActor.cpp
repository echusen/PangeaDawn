#include "Actors/MiningSiteActor.h"

#include "Blueprint/UserWidget.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "SmartObjectComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

#include "Actors/ACFCharacter.h"
#include "Actors/MiningDiscoveryNodeActor.h"
#include "Actors/MiningScreenHost.h"
#include "Actors/MiningSettlementStockpileActor.h"
#include "Components/ACFInteractionComponent.h"
#include "Components/ACFInventoryComponent.h"
#include "Components/ACFStorageComponent.h"
#include "Components/MiningSiteComponent.h"
#include "Components/PangeaMiningConvoyComponent.h"
#include "Components/PangeaMiningTransportComponent.h"
#include "DataAssets/MiningSiteDefinition.h"
#include "Interfaces/MiningSitePresentationCoordinatorInterface.h"
#include "Runtime/MiningPresentationActorRetirement.h"
#include "Settings/PangeaMiningSettings.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaMiningSiteActor, Log, All);

AMiningSiteActor::AMiningSiteActor()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = false;
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	SiteMarkerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SiteMarkerMesh"));
	SiteMarkerMesh->SetupAttachment(SceneRoot);
	SiteMarkerMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	SiteChestMarker = CreateDefaultSubobject<USceneComponent>(TEXT("SiteChestMarker"));
	SiteChestMarker->SetupAttachment(SceneRoot);
	SiteChestMarker->SetRelativeLocation(FVector(300.0f, -220.0f, 0.0f));

	InteractionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionSphere"));
	InteractionSphere->SetupAttachment(SceneRoot);
	InteractionSphere->SetSphereRadius(300.0f);
	InteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	StatusText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("StatusText"));
	StatusText->SetupAttachment(SceneRoot);
	StatusText->SetRelativeLocation(FVector(0.0f, 0.0f, 240.0f));
	StatusText->SetHorizontalAlignment(EHorizTextAligment::EHTA_Center);
	StatusText->SetWorldSize(28.0f);
	StatusText->SetText(NSLOCTEXT("PangeaMining", "MineSignPreview", "Mining Site"));

	UStaticMeshComponent* const FireMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DebugCampfireMesh"));
	FireMesh->SetupAttachment(SceneRoot);
	FireMesh->SetRelativeLocation(FVector(-100.0f, 80.0f, 0.0f));
	FireMesh->SetRelativeScale3D(FVector(1.0f));
	FireMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	UStaticMeshComponent* const WorkstationMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DebugWorkstationMesh"));
	WorkstationMesh->SetupAttachment(SceneRoot);
	WorkstationMesh->SetRelativeLocation(FVector(-120.0f, -90.0f, 0.0f));
	WorkstationMesh->SetRelativeScale3D(FVector(0.6f));
	WorkstationMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> FireAsset(
		TEXT("/Game/Environment/Oppidam/Decoration/SM_Oppi_Deco_fire_camp_AB.SM_Oppi_Deco_fire_camp_AB"));
	if (FireAsset.Succeeded())
	{
		FireMesh->SetStaticMesh(FireAsset.Object);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> WorkstationAsset(TEXT("/Game/FullSample/Assets/Environment/Meshes/Crops/SM_Stone_03.SM_Stone_03"));

	if (WorkstationAsset.Succeeded())
	{
		WorkstationMesh->SetStaticMesh(WorkstationAsset.Object);
	}

	MiningSiteComponent = CreateDefaultSubobject<UMiningSiteComponent>(TEXT("MiningSiteComponent"));
	TransportComponent = CreateDefaultSubobject<UPangeaMiningTransportComponent>(TEXT("PangeaMiningTransport"));
	ConvoyComponent = CreateDefaultSubobject<UPangeaMiningConvoyComponent>(TEXT("PangeaMiningConvoy"));
}

void AMiningSiteActor::Serialize(FArchive& Ar)
{
	// ALS restores COMPONENT records before the ACTOR record. The component's
	// loading Serialize already retired the old convoy and read the saved cargo;
	// bAwaitingRestore stays true until ALS's final component-loaded callback.
	// Reset only when no component record was read (legacy actor saves), never
	// clear the newly restored escrow a second time from this actor hook.
	if (Ar.IsSaveGame() && Ar.IsLoading() && TransportComponent != nullptr && !TransportComponent->IsAwaitingRestore())
	{
		TransportComponent->PrepareForOwnerRestore();
	}

	Super::Serialize(Ar);
}

void AMiningSiteActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AMiningSiteActor, SettlementResourceActor);
}

void AMiningSiteActor::BeginPlay()
{
	Super::BeginPlay();

	if (StatusText != nullptr)
	{
		StatusText->SetVisibility(false);
	}

	if (MiningSiteComponent != nullptr)
	{
		MiningSiteComponent->OnSiteLevelChanged.AddUniqueDynamic(this, &ThisClass::HandleSiteLevelChanged);
		MiningSiteComponent->OnStorageChanged.AddUniqueDynamic(this, &ThisClass::UpdateStatusText);
		MiningSiteComponent->OnShipmentResolved.AddUniqueDynamic(this, &ThisClass::HandleShipmentResolved);
		MiningSiteComponent->OnMiningDayEnded.AddUniqueDynamic(this, &ThisClass::HandleMiningDayEnded);
		MiningSiteComponent->OnWorkforceChanged.AddUniqueDynamic(this, &ThisClass::HandleWorkforceChanged);
	}

	InteractionSphere->OnComponentBeginOverlap.AddUniqueDynamic(this, &ThisClass::HandleInteractionBegin);
	InteractionSphere->OnComponentEndOverlap.AddUniqueDynamic(this, &ThisClass::HandleInteractionEnd);
	RefreshLocalInteractionRegistration();

	UE_LOG(LogPangeaMiningSiteActor,
		Log,
		TEXT("Mining site actor BeginPlay. Actor=%s HasAuthority=%s Component=%s Definition=%s Settlement=%s Established=%s Level=%d Location=%s"),
		*GetNameSafe(this),
		HasAuthority() ? TEXT("true") : TEXT("false"),
		*GetNameSafe(MiningSiteComponent),
		MiningSiteComponent != nullptr ? *GetNameSafe(MiningSiteComponent->SiteDefinition) : TEXT("None"),
		*GetNameSafe(SettlementResourceActor),
		MiningSiteComponent != nullptr && MiningSiteComponent->IsEstablished() ? TEXT("true") : TEXT("false"),
		MiningSiteComponent != nullptr ? MiningSiteComponent->GetCurrentLevel() : INDEX_NONE,
		*GetActorLocation().ToString());

	RefreshLevelVisuals();
	DestroySiteChest();
	RefreshSiteChest();
	EnsurePresentationCoordinator();
	ResolveSettlementResourceActor();
	ConfigureSmartObjectComponents();
	DestroyOwnedPresentationActors();
	RefreshPresentationActors();
	UpdatePresentationActorMovement();
	UpdateStatusText();

	if (HasAuthority())
	{
		const IMiningSitePresentationCoordinatorInterface* const Coordinator = Cast<IMiningSitePresentationCoordinatorInterface>(PresentationCoordinator);
		const float RefreshInterval = Coordinator != nullptr ? Coordinator->GetPresentationRefreshInterval() : 1.0f;
		const float MovementInterval = Coordinator != nullptr ? Coordinator->GetPresentationMovementInterval() : 0.033f;
		GetWorldTimerManager().SetTimer(PresentationRefreshTimerHandle, this, &ThisClass::RefreshPresentationActors, RefreshInterval, true);
		GetWorldTimerManager().SetTimer(PresentationMovementTimerHandle, this, &ThisClass::UpdatePresentationActorMovement, MovementInterval, true);
	}
}

void AMiningSiteActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ConvoyComponent != nullptr)
	{
		ConvoyComponent->ClearPhysicalConvoy();
	}

	MiningScreenHost::Close(ActiveMenuWidget.Get());

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PresentationRefreshTimerHandle);
		World->GetTimerManager().ClearTimer(PresentationMovementTimerHandle);
	}

	ClearPresentationActors();

	for (const TWeakObjectPtr<UACFInteractionComponent>& InteractionComponent : RegisteredInteractionComponents)
	{
		if (InteractionComponent.IsValid())
		{
			InteractionComponent->UnregisterInteractable(this);
		}
	}

	RegisteredInteractionComponents.Reset();
	Super::EndPlay(EndPlayReason);
}

TArray<UActorComponent*> AMiningSiteActor::GetComponentsToSave_Implementation() const
{
	TArray<UActorComponent*> ComponentsToSave;

	if (MiningSiteComponent != nullptr)
	{
		ComponentsToSave.Add(MiningSiteComponent);
	}

	if (TransportComponent != nullptr)
	{
		ComponentsToSave.Add(TransportComponent);
	}

	return ComponentsToSave;
}

void AMiningSiteActor::OnLoaded_Implementation()
{
	UE_LOG(LogPangeaMiningSiteActor,
		Warning,
		TEXT("Mining site OnLoaded start. Actor=%s Established=%s Level=%d ExistingChest=%s"),
		*GetNameSafe(this),
		MiningSiteComponent != nullptr && MiningSiteComponent->IsEstablished() ? TEXT("true") : TEXT("false"),
		MiningSiteComponent != nullptr ? MiningSiteComponent->GetCurrentLevel() : INDEX_NONE,
		*GetNameSafe(SpawnedSiteChest));

	RefreshLocalInteractionRegistration();
	RefreshLevelVisuals();
	DestroySiteChest();
	RefreshSiteChest();
	EnsurePresentationCoordinator();
	ResolveSettlementResourceActor();
	ConfigureSmartObjectComponents();
	DestroyOwnedPresentationActors();
	ClearPresentationActors();
	RefreshPresentationActors();
	UpdatePresentationActorMovement();
	UpdateStatusText();

	UE_LOG(LogPangeaMiningSiteActor, Warning, TEXT("Mining site OnLoaded end. Actor=%s Chest=%s"), *GetNameSafe(this), *GetNameSafe(SpawnedSiteChest));
}

void AMiningSiteActor::DestroySiteChest()
{
	UE_LOG(LogPangeaMiningSiteActor,
		Warning,
		TEXT("DestroySiteChest called. Actor=%s ExistingChest=%s World=%s"),
		*GetNameSafe(this),
		*GetNameSafe(SpawnedSiteChest),
		*GetNameSafe(GetWorld()));

	if (GetWorld() == nullptr)
	{
		SpawnedSiteChestInteractionSphere = nullptr;
		SpawnedSiteChest = nullptr;

		return;
	}

	if (MiningSiteComponent != nullptr)
	{
		MiningSiteComponent->SetLinkedStorageComponent(nullptr);
	}

	UClass* ChestClass = nullptr;

	if (MiningSiteComponent != nullptr && MiningSiteComponent->SiteDefinition != nullptr && !MiningSiteComponent->SiteDefinition->SiteChestActorClass.IsNull())
	{
		ChestClass = MiningSiteComponent->SiteDefinition->SiteChestActorClass.LoadSynchronous();
	}

	const FName ChestSiteTag = FName(*FString::Printf(TEXT("Mining.SiteChest.%s"), *GetName()));
	TArray<AActor*> ChestsToDestroy;

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* const CandidateChest = *It;
		if (CandidateChest == nullptr || CandidateChest == this)
		{
			continue;
		}

		const bool bOwnedBySite = CandidateChest->GetOwner() == this;
		const bool bTaggedForSite = CandidateChest->ActorHasTag(ChestSiteTag);
		const bool bMatchesChestClass = ChestClass != nullptr && CandidateChest->IsA(ChestClass);

		// Class and distance do not prove ownership. Nearby mines can use exactly
		// the same chest class; never remove their storage during our restore.
		if (bTaggedForSite || CandidateChest == SpawnedSiteChest || (bOwnedBySite && bMatchesChestClass))
		{
			ChestsToDestroy.Add(CandidateChest);
		}
	}

	for (AActor* ChestActor : ChestsToDestroy)
	{
		if (ChestActor != nullptr)
		{
			UE_LOG(LogPangeaMiningSiteActor,
				Warning,
				TEXT("DestroySiteChest removing chest actor. Site=%s Chest=%s"),
				*GetNameSafe(this),
				*GetNameSafe(ChestActor));
			ChestActor->Destroy();
		}
	}

	SpawnedSiteChestInteractionSphere = nullptr;
	SpawnedSiteChest = nullptr;
}

void AMiningSiteActor::DestroyOwnedPresentationActors()
{
	if (!HasAuthority() || GetWorld() == nullptr)
	{
		return;
	}

	const FName SiteTag = FName(*FString::Printf(TEXT("Mining.Site.%s"), *GetName()));

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* const Candidate = *It;
		if (Candidate == nullptr || Candidate == this)
		{
			continue;
		}

		const bool bIsPresentationActor =
			Candidate->ActorHasTag(TEXT("Mining.Worker")) || Candidate->ActorHasTag(TEXT("Mining.Guard")) || Candidate->ActorHasTag(TEXT("Mining.Courier"));

		const bool bMatchesSiteTag = Candidate->ActorHasTag(SiteTag);
		const bool bOwnedBySite = Candidate->GetOwner() == this && bIsPresentationActor;
		const bool bExplicitlyTracked = SpawnedWorkerActors.Contains(Candidate) || SpawnedGuardActors.Contains(Candidate) || SpawnedCourierActor == Candidate;

		// Possessed pawns are controller-owned; their exact site tag / tracked
		// reference identifies them. Proximity is never an ownership fallback.
		if (!(bOwnedBySite || bMatchesSiteTag || bExplicitlyTracked))
		{
			continue;
		}

		PangeaMiningPrivate::RetirePresentationActor(Candidate);
	}

	SpawnedWorkerActors.Reset();
	SpawnedGuardActors.Reset();
	SpawnedCourierActor = nullptr;
}

void AMiningSiteActor::ResolveSettlementResourceActor()
{
	if (GetWorld() == nullptr)
	{
		return;
	}

	for (TActorIterator<AMiningDiscoveryNodeActor> It(GetWorld()); It; ++It)
	{
		AMiningDiscoveryNodeActor* const DiscoveryNode = *It;
		if (DiscoveryNode == nullptr || DiscoveryNode->EstablishedSite != this || DiscoveryNode->SettlementResourceActor == nullptr)
		{
			continue;
		}

		SettlementResourceActor = DiscoveryNode->SettlementResourceActor;
		return;
	}

	if (SettlementResourceActor != nullptr && IsValid(SettlementResourceActor))
	{
		return;
	}

	AMiningSettlementStockpileActor* NearestStockpile = nullptr;
	double BestDistanceSq = TNumericLimits<double>::Max();

	for (TActorIterator<AMiningSettlementStockpileActor> It(GetWorld()); It; ++It)
	{
		AMiningSettlementStockpileActor* const Stockpile = *It;
		if (Stockpile == nullptr)
		{
			continue;
		}

		const double DistanceSq = FVector::DistSquared2D(Stockpile->GetActorLocation(), GetActorLocation());
		if (DistanceSq < BestDistanceSq)
		{
			BestDistanceSq = DistanceSq;
			NearestStockpile = Stockpile;
		}
	}

	if (NearestStockpile != nullptr)
	{
		SettlementResourceActor = NearestStockpile;
	}
}

void AMiningSiteActor::RefreshLevelVisuals()
{
	if (!HasAuthority() || MiningSiteComponent == nullptr || !MiningSiteComponent->IsEstablished())
	{
		UE_LOG(LogPangeaMiningSiteActor,
			Log,
			TEXT("RefreshLevelVisuals skipped. Actor=%s HasAuthority=%s Component=%s Established=%s"),
			*GetNameSafe(this),
			HasAuthority() ? TEXT("true") : TEXT("false"),
			*GetNameSafe(MiningSiteComponent),
			MiningSiteComponent != nullptr && MiningSiteComponent->IsEstablished() ? TEXT("true") : TEXT("false"));
		return;
	}

	if (SpawnedLevelVisuals != nullptr)
	{
		SpawnedLevelVisuals->Destroy();
		SpawnedLevelVisuals = nullptr;
	}

	FMiningSiteLevelDefinition LevelDefinition;

	if (!MiningSiteComponent->GetCurrentLevelDefinition(LevelDefinition) || LevelDefinition.VisualSetClass.IsNull())
	{
		UE_LOG(LogPangeaMiningSiteActor, Log, TEXT("No visual set configured. Actor=%s Level=%d"), *GetNameSafe(this), MiningSiteComponent->GetCurrentLevel());
		return;
	}

	UClass* const VisualClass = LevelDefinition.VisualSetClass.LoadSynchronous();
	if (VisualClass == nullptr)
	{
		UE_LOG(LogPangeaMiningSiteActor,
			Warning,
			TEXT("Failed to load visual set. Actor=%s Level=%d"),
			*GetNameSafe(this),
			MiningSiteComponent->GetCurrentLevel());
		return;
	}

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	SpawnedLevelVisuals = GetWorld()->SpawnActor<AActor>(VisualClass, GetActorTransform(), SpawnParameters);
	if (SpawnedLevelVisuals != nullptr)
	{
		SpawnedLevelVisuals->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		UE_LOG(LogPangeaMiningSiteActor,
			Log,
			TEXT("Spawned mining visual set. Actor=%s Visual=%s Level=%d"),
			*GetNameSafe(this),
			*GetNameSafe(SpawnedLevelVisuals),
			MiningSiteComponent->GetCurrentLevel());
	}

	UpdateStatusText();
}

void AMiningSiteActor::RefreshSiteChest()
{
	UE_LOG(LogPangeaMiningSiteActor,
		Warning,
		TEXT("RefreshSiteChest called. Actor=%s Established=%s Level=%d ExistingChest=%s World=%s"),
		*GetNameSafe(this),
		MiningSiteComponent != nullptr && MiningSiteComponent->IsEstablished() ? TEXT("true") : TEXT("false"),
		MiningSiteComponent != nullptr ? MiningSiteComponent->GetCurrentLevel() : INDEX_NONE,
		*GetNameSafe(SpawnedSiteChest),
		*GetNameSafe(GetWorld()));

	if (MiningSiteComponent == nullptr || !MiningSiteComponent->IsEstablished() || MiningSiteComponent->SiteDefinition == nullptr)
	{
		UE_LOG(LogPangeaMiningSiteActor, Warning, TEXT("RefreshSiteChest early-out missing site state. Actor=%s"), *GetNameSafe(this));
		return;
	}

	if (MiningSiteComponent->SiteDefinition->SiteChestActorClass.IsNull())
	{
		UE_LOG(LogPangeaMiningSiteActor,
			Warning,
			TEXT("RefreshSiteChest early-out no chest class. Actor=%s Definition=%s"),
			*GetNameSafe(this),
			*GetNameSafe(MiningSiteComponent->SiteDefinition));
		return;
	}

	UClass* const ChestClass = MiningSiteComponent->SiteDefinition->SiteChestActorClass.LoadSynchronous();
	const FTransform RelativeTransform = MiningSiteComponent->SiteDefinition->SiteChestRelativeTransform;

	if (ChestClass == nullptr)
	{
		UE_LOG(LogPangeaMiningSiteActor,
			Warning,
			TEXT("Failed to load site chest class. Actor=%s Definition=%s"),
			*GetNameSafe(this),
			*GetNameSafe(MiningSiteComponent->SiteDefinition));
		return;
	}

	if (IsValid(SpawnedSiteChest) && SpawnedSiteChest->IsA(ChestClass))
	{
		if (MiningSiteComponent != nullptr)
		{
			MiningSiteComponent->SetLinkedStorageComponent(SpawnedSiteChest->FindComponentByClass<UACFStorageComponent>());
		}

		UE_LOG(LogPangeaMiningSiteActor,
			Warning,
			TEXT("RefreshSiteChest reusing existing chest. Actor=%s Chest=%s"),
			*GetNameSafe(this),
			*GetNameSafe(SpawnedSiteChest));
		return;
	}

	if (IsValid(SpawnedSiteChest))
	{
		DestroySiteChest();
	}

	FTransform SpawnTransform = SiteChestMarker != nullptr ? SiteChestMarker->GetComponentTransform() : RelativeTransform * GetActorTransform();

	// The mine can stand on uneven ground. Put the chest on it instead of at the height of the marker.
	FHitResult Ground;
	const FVector ChestLocation = SpawnTransform.GetLocation();
	FCollisionQueryParams GroundParams(SCENE_QUERY_STAT(PangeaMiningChest), false, this);

	if (GetWorld()->LineTraceSingleByObjectType(
			Ground, ChestLocation + FVector(0., 0., 150.), ChestLocation - FVector(0., 0., 300.), FCollisionObjectQueryParams(ECC_WorldStatic), GroundParams)
		&& !Ground.bStartPenetrating)
	{
		SpawnTransform.SetLocation(Ground.ImpactPoint);
	}

	const FName ChestSiteTag = FName(*FString::Printf(TEXT("Mining.SiteChest.%s"), *GetName()));

	FActorSpawnParameters SpawnParameters;
	SpawnParameters.Owner = this;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParameters.ObjectFlags |= RF_Transient;

	SpawnedSiteChest = GetWorld()->SpawnActor<AActor>(ChestClass, SpawnTransform, SpawnParameters);
	if (SpawnedSiteChest != nullptr)
	{
		SpawnedSiteChest->SetReplicates(true);
		SpawnedSiteChest->SetReplicateMovement(true);
		SpawnedSiteChest->SetNetDormancy(DORM_Awake);
		SpawnedSiteChest->bAlwaysRelevant = true;
		SpawnedSiteChest->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
		SpawnedSiteChest->Tags.AddUnique(ChestSiteTag);

		TArray<UStaticMeshComponent*> ExistingStaticMeshComponents;
		SpawnedSiteChest->GetComponents<UStaticMeshComponent>(ExistingStaticMeshComponents);

		if (ExistingStaticMeshComponents.IsEmpty())
		{
			UStaticMeshComponent* const ChestVisualMesh = NewObject<UStaticMeshComponent>(SpawnedSiteChest, TEXT("MiningSiteChestVisualMesh"));
			if (ChestVisualMesh != nullptr)
			{
				ChestVisualMesh->SetupAttachment(SpawnedSiteChest->GetRootComponent());
				ChestVisualMesh->SetRelativeLocation(FVector::ZeroVector);
				ChestVisualMesh->SetRelativeRotation(FRotator::ZeroRotator);
				ChestVisualMesh->SetRelativeScale3D(FVector(0.9f));
				ChestVisualMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);

				if (UStaticMesh* ChestMeshAsset =
						LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Environment/Oppidam/Decoration/SM_Oppi_Deco_Chest_AD.SM_Oppi_Deco_Chest_AD")))
				{
					ChestVisualMesh->SetStaticMesh(ChestMeshAsset);
				}

				ChestVisualMesh->RegisterComponent();
			}
		}

		if (MiningSiteComponent != nullptr)
		{
			ClearSpawnedSiteChestInventory();
			MiningSiteComponent->SetLinkedStorageComponent(SpawnedSiteChest->FindComponentByClass<UACFStorageComponent>());
		}

		SpawnedSiteChestInteractionSphere = NewObject<USphereComponent>(SpawnedSiteChest, TEXT("MiningSiteChestInteractionSphere"));
		if (SpawnedSiteChestInteractionSphere != nullptr)
		{
			SpawnedSiteChestInteractionSphere->SetupAttachment(SpawnedSiteChest->GetRootComponent());
			SpawnedSiteChestInteractionSphere->SetSphereRadius(GetDefault<UPangeaMiningSettings>()->ChestReach);
			SpawnedSiteChestInteractionSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			SpawnedSiteChestInteractionSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
			SpawnedSiteChestInteractionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
			SpawnedSiteChestInteractionSphere->RegisterComponent();
			SpawnedSiteChestInteractionSphere->OnComponentBeginOverlap.AddUniqueDynamic(this, &ThisClass::HandleSiteChestInteractionBegin);
			SpawnedSiteChestInteractionSphere->OnComponentEndOverlap.AddUniqueDynamic(this, &ThisClass::HandleSiteChestInteractionEnd);
		}

		UE_LOG(LogPangeaMiningSiteActor,
			Log,
			TEXT("Spawned mining site chest. Actor=%s Chest=%s ChestClass=%s"),
			*GetNameSafe(this),
			*GetNameSafe(SpawnedSiteChest),
			*GetNameSafe(ChestClass));
		UE_LOG(LogPangeaMiningSiteActor,
			Log,
			TEXT("Mining site chest transform. Actor=%s MarkerUsed=%s ChestLocation=%s RelativeFallback=%s"),
			*GetNameSafe(this),
			SiteChestMarker != nullptr ? TEXT("true") : TEXT("false"),
			*SpawnedSiteChest->GetActorLocation().ToString(),
			*RelativeTransform.GetLocation().ToString());
	}
}

void AMiningSiteActor::ClearSpawnedSiteChestInventory()
{
	UACFStorageComponent* const StorageComponent = SpawnedSiteChest != nullptr ? SpawnedSiteChest->FindComponentByClass<UACFStorageComponent>() : nullptr;
	if (StorageComponent == nullptr)
	{
		return;
	}

	const TArray<FInventoryItem> ExistingItems = StorageComponent->GetInventory();
	int32 ClearedUnits = 0;

	for (const FInventoryItem& ExistingItem : ExistingItems)
	{
		if (ExistingItem.Count <= 0)
		{
			continue;
		}

		StorageComponent->RemoveItem(ExistingItem, ExistingItem.Count);
		ClearedUnits += ExistingItem.Count;
	}

	if (ClearedUnits > 0)
	{
		UE_LOG(LogPangeaMiningSiteActor,
			Log,
			TEXT("Cleared inherited mining chest contents. Actor=%s Chest=%s ClearedUnits=%d"),
			*GetNameSafe(this),
			*GetNameSafe(SpawnedSiteChest),
			ClearedUnits);
	}
}

void AMiningSiteActor::RefreshPresentationActors()
{
	// Actual ACF deaths create economic vacancies. Removing a culled presentation pawn does not.
	// Remove the dead pawn from the active station list, but allow its death/ragdoll to finish.
	for (int32 Index = SpawnedWorkerActors.Num() - 1; Index >= 0; --Index)
	{
		AActor* const Worker = SpawnedWorkerActors[Index];
		if (!IsValid(Worker) || Worker->ActorHasTag(TEXT("Mining.WorkerDeathRecorded")))
		{
			if (IsValid(Worker))
			{
				Worker->SetLifeSpan(GetDefault<UPangeaMiningSettings>()->DeadWorkerSeconds);
			}

			SpawnedWorkerActors.RemoveAt(Index);
		}
	}

	if (IMiningSitePresentationCoordinatorInterface* Coordinator = Cast<IMiningSitePresentationCoordinatorInterface>(PresentationCoordinator))
	{
		Coordinator->RefreshPresentationActors(*this, MiningSiteComponent, SpawnedSiteChest, SpawnedWorkerActors, SpawnedGuardActors, SpawnedCourierActor);
	}

	for (AActor* Actor : SpawnedWorkerActors)
	{
		if (AACFCharacter* Worker = Cast<AACFCharacter>(Actor))
		{
			Worker->OnDeath.AddUniqueDynamic(this, &ThisClass::HandleWorkerDeath);
		}
	}
}

void AMiningSiteActor::ClearPresentationActors()
{
	if (IMiningSitePresentationCoordinatorInterface* Coordinator = Cast<IMiningSitePresentationCoordinatorInterface>(PresentationCoordinator))
	{
		Coordinator->ClearPresentationActors(SpawnedWorkerActors, SpawnedGuardActors, SpawnedCourierActor);
	}
}

void AMiningSiteActor::UpdatePresentationActorMovement()
{
	if (IMiningSitePresentationCoordinatorInterface* Coordinator = Cast<IMiningSitePresentationCoordinatorInterface>(PresentationCoordinator))
	{
		Coordinator->UpdatePresentationActorMovement(*this,
			MiningSiteComponent,
			SpawnedSiteChest,
			SpawnedWorkerActors,
			SpawnedGuardActors,
			SpawnedCourierActor,
			WorkerSmartObjectComponents,
			GuardSmartObjectComponents);
	}
}

void AMiningSiteActor::ConfigureSmartObjectComponents()
{
	if (IMiningSitePresentationCoordinatorInterface* Coordinator = Cast<IMiningSitePresentationCoordinatorInterface>(PresentationCoordinator))
	{
		Coordinator->ConfigureSmartObjectComponents(*this, MiningSiteComponent, WorkerSmartObjectComponents, GuardSmartObjectComponents);
	}
}

void AMiningSiteActor::EnsurePresentationCoordinator()
{
	if (!HasAuthority() || PresentationCoordinator != nullptr)
	{
		return;
	}

	UClass* const CoordinatorClass =
		LoadClass<UActorComponent>(nullptr, TEXT("/Script/GF_PangeaMiningSystemRuntime.MiningSitePresentationCoordinatorComponent"));
	if (CoordinatorClass == nullptr)
	{
		UE_LOG(LogPangeaMiningSiteActor, Warning, TEXT("Failed to load presentation coordinator class. Actor=%s"), *GetNameSafe(this));
		return;
	}

	PresentationCoordinator = NewObject<UActorComponent>(this, CoordinatorClass, TEXT("PresentationCoordinator"));
	if (PresentationCoordinator == nullptr)
	{
		return;
	}

	AddInstanceComponent(PresentationCoordinator);
	AddOwnedComponent(PresentationCoordinator);
	PresentationCoordinator->RegisterComponent();
}
