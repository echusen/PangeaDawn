#include "Actors/PangeaBreakableBoulder.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "GeometryCollection/GeometryCollectionObject.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"

#include "Progression/PangeaProgressionLibrary.h"
#include "Senses/PangeaNoiseLibrary.h"
#include "Settings/PangeaStealthSettings.h"
#include "Types/PangeaChargeDamageType.h"

APangeaBreakableBoulder::APangeaBreakableBoulder()
{
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
}

float APangeaBreakableBoulder::TakeDamage(
	const float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const bool bCharge = DamageEvent.DamageTypeClass != nullptr && DamageEvent.DamageTypeClass->IsChildOf<UPangeaChargeDamageType>();
	if (!HasAuthority() || bSmashed || !bCharge || DamageAmount <= 0.0f)
	{
		return 0.0f;
	}

	FHitResult Hit;
	FVector Direction;
	DamageEvent.GetBestHitInfo(this, DamageCauser, Hit, Direction);
	BlowDirection = Direction.GetSafeNormal2D();
	bSmashed = true;
	OnRep_Smashed(); // The server does not receive OnRep.

	UPangeaNoiseLibrary::MakeNoise(this, DamageCauser, GetActorLocation(), GetDefault<UPangeaStealthSettings>()->SmashNoise);

	FTimerHandle RubbleTimer;
	const float SettleSeconds = 0.8f;
	GetWorldTimerManager().SetTimer(RubbleTimer, this, &APangeaBreakableBoulder::LeaveRubble, SettleSeconds, false);

	// Its spawner puts up a new boulder some time after this one is gone.
	SetLifeSpan(GoneAfterSeconds);
	return DamageAmount;
}

void APangeaBreakableBoulder::OnInteractableRegisteredByPawn_Implementation(APawn* Pawn)
{
	if (!bSmashed && IsValid(Pawn) && Pawn->IsLocallyControlled())
	{
		UPangeaProgressionLibrary::ShowNotification(Pawn, HintMessage);
	}
}

void APangeaBreakableBoulder::OnRep_Smashed()
{
	StopBeingHarvestable();
	Mesh->SetVisibility(false, true);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (SmashSound != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SmashSound, GetActorLocation());
	}

	if (SmashEffect != nullptr)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, SmashEffect, Mesh->Bounds.Origin, GetActorRotation());
	}

	ShowPieces();
}

void APangeaBreakableBoulder::ShowPieces()
{
	if (Pieces == nullptr)
	{
		return;
	}

	PiecesComponent = NewObject<UGeometryCollectionComponent>(this);
	PiecesComponent->SetupAttachment(Root);
	PiecesComponent->SetRelativeTransform(Mesh->GetRelativeTransform());
	PiecesComponent->SetRestCollection(Pieces);
	PiecesComponent->SetCollisionProfileName(TEXT("PhysicsActor"));
	// The pieces only have to look right. They must not trip the creature that broke them or push the camera around.
	PiecesComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	PiecesComponent->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	PiecesComponent->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	// It simulates by default. Calling SetSimulatePhysics before registering would build its physics too early, and the pieces would never move.
	PiecesComponent->RegisterComponent();

	// Chaos only knows the pieces a few frames after they are registered, and they have to come apart before they can fly.
	FTimerHandle CrackTimer;
	FTimerHandle ThrowTimer;
	FTimerHandle SinkTimer;
	const float CrackDelay = 0.03f;
	const float ThrowDelay = 0.09f;
	const float SinkDelay = 5.0f;
	GetWorldTimerManager().SetTimer(CrackTimer, this, &APangeaBreakableBoulder::CrackPieces, CrackDelay, false);
	GetWorldTimerManager().SetTimer(ThrowTimer, this, &APangeaBreakableBoulder::ThrowPieces, ThrowDelay, false);
	GetWorldTimerManager().SetTimer(SinkTimer, this, &APangeaBreakableBoulder::LetPiecesSink, SinkDelay, false);
}

void APangeaBreakableBoulder::CrackPieces()
{
	const float Strain = 5000000.0f;
	PiecesComponent->ApplyExternalStrain(0, Mesh->Bounds.Origin, Mesh->Bounds.SphereRadius * 2.0f, 0, 1.0f, Strain);
}

void APangeaBreakableBoulder::ThrowPieces()
{
	// From a little behind and below the middle, so the pieces burst apart as well as fly forwards and up.
	const float Radius = Mesh->Bounds.SphereRadius;
	const FVector Origin = Mesh->Bounds.Origin - FVector(BlowDirection) * Radius * 0.25 - FVector(0.0, 0.0, Radius * 0.35);
	PiecesComponent->AddRadialImpulse(Origin, Radius * 3.0f, ThrowSpeed, RIF_Linear, true);
}

void APangeaBreakableBoulder::LetPiecesSink()
{
	PiecesComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void APangeaBreakableBoulder::LeaveRubble()
{
	if (RubbleClass == nullptr)
	{
		return;
	}

	for (int32 Index = 0; Index < RubbleCount; ++Index)
	{
		// Around the old place and a little further along the blow.
		const FRotator Around(0.0, 360.0 * Index / RubbleCount + FMath::FRandRange(-20.0, 20.0), 0.0);
		const double Distance = FMath::FRandRange(90.0, 220.0);
		const double Drift = 120.0;
		const FVector Place = GetActorLocation() + Around.Vector() * Distance + FVector(BlowDirection) * Drift;
		const FVector TraceOffset(0.0, 0.0, 300.0);
		// Only the ground itself. The pieces count as static too and ignoring their owner does not skip them, so take the lowest hit.
		const FCollisionQueryParams GroundParams(SCENE_QUERY_STAT(PangeaRubble), false, this);
		TArray<FHitResult> Hits;
		if (!GetWorld()->LineTraceMultiByObjectType(Hits, Place + TraceOffset, Place - TraceOffset, ECC_WorldStatic, GroundParams))
		{
			continue;
		}

		const FVector Ground = Hits.Last().ImpactPoint;

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FRotator Rotation(0.0, FMath::FRandRange(0.0, 360.0), 0.0);
		if (APangeaHarvestable* const Rubble = GetWorld()->SpawnActor<APangeaHarvestable>(RubbleClass, Ground, Rotation, Params))
		{
			Rubble->SetLifeSpan(RubbleSeconds);
		}
	}
}

void APangeaBreakableBoulder::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearAllTimersForObject(this);
	Super::EndPlay(EndPlayReason);
}

void APangeaBreakableBoulder::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APangeaBreakableBoulder, bSmashed);
	DOREPLIFETIME(APangeaBreakableBoulder, BlowDirection);
}
