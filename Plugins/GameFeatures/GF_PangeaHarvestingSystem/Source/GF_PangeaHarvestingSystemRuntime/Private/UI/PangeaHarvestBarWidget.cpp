#include "UI/PangeaHarvestBarWidget.h"

#include "Components/ProgressBar.h"
#include "GameFramework/Pawn.h"

#include "Components/PangeaHarvesterComponent.h"

void UPangeaHarvestBarWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const APawn* const Pawn = GetOwningPlayerPawn();
	const UPangeaHarvesterComponent* const Harvester = Pawn != nullptr ? Pawn->FindComponentByClass<UPangeaHarvesterComponent>() : nullptr;
	const bool bHarvesting = Harvester != nullptr && Harvester->IsHarvesting();
	// Opacity instead of visibility: a hidden widget stops ticking and could never show itself again.
	SetRenderOpacity(bHarvesting ? 1.0f : 0.0f);
	if (bHarvesting)
	{
		Bar->SetPercent(Harvester->GetHarvestProgress());
	}
}
