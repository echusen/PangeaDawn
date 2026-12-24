#include "Actors/PangeaHarvestableTree.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

APangeaHarvestableTree::APangeaHarvestableTree()
{
	TreeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TreeMesh"));
	TreeMesh->SetupAttachment(Root);
}

void APangeaHarvestableTree::OnLoaded_Implementation()
{
	if (!IsHarvested())
	{
		return;
	}

	StopBeingHarvestable();
	bFalling = true;
	if (LingerSeconds > 0.0f)
	{
		HideFelledTree();
	}
	else
	{
		SetTiltAngle(FallAngle);
	}
}

bool APangeaHarvestableTree::ShouldBeIgnored_Implementation()
{
	// A spawner puts its own trees back after loading; saving them too would double them.
	return !IsNetStartupActor();
}

void APangeaHarvestableTree::BeginPlay()
{
	Super::BeginPlay();

	StandingRotation = TreeMesh->GetComponentQuat();
}

void APangeaHarvestableTree::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(APangeaHarvestableTree, FallDirection);
}

void APangeaHarvestableTree::PlayHitFeedback()
{
	Super::PlayHitFeedback();

	// The felling hit starts the fall instead; a wobble would fight it.
	if (bFalling || IsHarvested() || WobbleAngle <= 0.0f)
	{
		return;
	}

	// Cosmetic only, so each machine picks its own sway direction.
	WobbleAxis = FVector::CrossProduct(FVector::UpVector, FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).Vector());
	WobbleStartTime = GetWorld()->GetTimeSeconds();
	GetWorldTimerManager().SetTimer(WobbleTimer, this, &APangeaHarvestableTree::UpdateWobble, 1.0f / 60.0f, true);
}

void APangeaHarvestableTree::OnHarvested(APawn* Harvester)
{
	Super::OnHarvested(Harvester);

	// The tree falls away from whoever cut it.
	FVector Away = IsValid(Harvester) ? GetActorLocation() - Harvester->GetActorLocation() : GetActorForwardVector();
	Away.Z = 0.0f;
	FallDirection = Away.GetSafeNormal(UE_SMALL_NUMBER, GetActorForwardVector());
	StartFalling();
}

void APangeaHarvestableTree::OnRep_FallDirection()
{
	StartFalling();
}

void APangeaHarvestableTree::StartFalling()
{
	if (bFalling || FallDirection.IsNearlyZero())
	{
		return;
	}

	bFalling = true;
	GetWorldTimerManager().ClearTimer(WobbleTimer);
	FallStartTime = GetWorld()->GetTimeSeconds();
	GetWorldTimerManager().SetTimer(FallTimer, this, &APangeaHarvestableTree::UpdateFall, 1.0f / 60.0f, true);
}

void APangeaHarvestableTree::UpdateFall()
{
	const float Alpha = FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - FallStartTime) / FallSeconds, 0.0f, 1.0f);

	// Ease in: the trunk starts slowly and speeds up the way a falling tree does.
	SetTiltAngle(FallAngle * Alpha * Alpha);

	if (Alpha >= 1.0f)
	{
		GetWorldTimerManager().ClearTimer(FallTimer);
		FinishFall();
	}
}

void APangeaHarvestableTree::SetTiltAngle(const float Degrees)
{
	const FVector Axis = FVector::CrossProduct(FVector::UpVector, FVector(FallDirection)).GetSafeNormal();
	TreeMesh->SetWorldRotation(FQuat(Axis, FMath::DegreesToRadians(Degrees)) * StandingRotation);
}

void APangeaHarvestableTree::HideFelledTree()
{
	TreeMesh->SetVisibility(false, true);
	TreeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void APangeaHarvestableTree::FinishFall()
{
	if (LingerSeconds > 0.0f)
	{
		// Hidden, not destroyed: a save needs the actor, or loading would put the tree back up.
		GetWorldTimerManager().SetTimer(LingerTimer, this, &APangeaHarvestableTree::HideFelledTree, LingerSeconds);
	}

	if (!HasAuthority())
	{
		return;
	}

	if (DropSpotClass != nullptr && FMath::FRand() < DropSpotChance)
	{
		const FVector SpotLocation = GetActorLocation() + FVector(FallDirection) * DropSpotDistance;
		FActorSpawnParameters SpawnParameters;
		SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		GetWorld()->SpawnActor<AActor>(DropSpotClass, SpotLocation, FRotator(0.0f, FallDirection.Rotation().Yaw, 0.0f), SpawnParameters);
	}
}

void APangeaHarvestableTree::UpdateWobble()
{
	const float Alpha = FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - WobbleStartTime) / WobbleSeconds, 0.0f, 1.0f);

	// Two damped swings, settling back to upright.
	const float Angle = FMath::DegreesToRadians(WobbleAngle) * FMath::Sin(Alpha * UE_TWO_PI * 2.0f) * (1.0f - Alpha);
	TreeMesh->SetWorldRotation(FQuat(WobbleAxis, Angle) * StandingRotation);

	if (Alpha >= 1.0f)
	{
		GetWorldTimerManager().ClearTimer(WobbleTimer);
	}
}
