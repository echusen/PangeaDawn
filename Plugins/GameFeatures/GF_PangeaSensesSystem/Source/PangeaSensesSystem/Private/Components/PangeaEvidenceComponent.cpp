#include "Components/PangeaEvidenceComponent.h"

#include "Engine/World.h"

#include "Subsystems/PangeaSensesSubsystem.h"

void UPangeaEvidenceComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UPangeaSensesSubsystem* const World = GetWorld()->GetSubsystem<UPangeaSensesSubsystem>())
	{
		World->AddEvidence(this);
	}
}

void UPangeaEvidenceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UPangeaSensesSubsystem* const World = GetWorld()->GetSubsystem<UPangeaSensesSubsystem>())
	{
		World->RemoveEvidence(this);
	}

	Super::EndPlay(EndPlayReason);
}
