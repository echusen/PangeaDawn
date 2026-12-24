#include "Actors/PangeaResourceNode.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

APangeaResourceNode::APangeaResourceNode()
{
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	// Knee-high things. As obstacles they stop a dinosaur dead: the navigation mesh does not know about them.
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

void APangeaResourceNode::OnHarvested(APawn* Harvester)
{
	Super::OnHarvested(Harvester);

	FullScale = GetActorScale3D();
	VanishStartTime = GetWorld()->GetTimeSeconds();
	SetLifeSpan(VanishSeconds);
	const float ShrinkInterval = 0.02f;
	GetWorldTimerManager().SetTimer(ShrinkTimer, this, &APangeaResourceNode::Shrink, ShrinkInterval, true);
}

void APangeaResourceNode::Shrink()
{
	const double Remaining = 1.0 - (GetWorld()->GetTimeSeconds() - VanishStartTime) / VanishSeconds;
	// A zero scale is not invertible and makes the engine warn.
	SetActorScale3D(FullScale * FMath::Max(Remaining, 0.01));
}
