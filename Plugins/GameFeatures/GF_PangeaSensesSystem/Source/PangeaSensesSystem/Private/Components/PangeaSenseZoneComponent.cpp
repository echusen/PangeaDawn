#include "Components/PangeaSenseZoneComponent.h"

#include "Engine/World.h"

#include "Subsystems/PangeaSensesSubsystem.h"

UPangeaSenseZoneComponent::UPangeaSenseZoneComponent()
{
	InitSphereRadius(500.0f);
	SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
}

void UPangeaSenseZoneComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UPangeaSensesSubsystem* const World = GetWorld()->GetSubsystem<UPangeaSensesSubsystem>())
	{
		World->AddZone(this);
	}
}

void UPangeaSenseZoneComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UPangeaSensesSubsystem* const World = GetWorld()->GetSubsystem<UPangeaSensesSubsystem>())
	{
		World->RemoveZone(this);
	}

	Super::EndPlay(EndPlayReason);
}
