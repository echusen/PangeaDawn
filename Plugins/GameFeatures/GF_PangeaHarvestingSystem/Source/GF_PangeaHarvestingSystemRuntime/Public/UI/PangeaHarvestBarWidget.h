#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "PangeaHarvestBarWidget.generated.h"

class UProgressBar;

/** Cast bar of the HUD. Visible while the owning player harvests something and filled by their UPangeaHarvesterComponent. */
UCLASS(Abstract)
class GF_PANGEAHARVESTINGSYSTEMRUNTIME_API UPangeaHarvestBarWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Bar that shows the progress. */
	UPROPERTY(BlueprintReadOnly, Category = "Pangea|Harvesting", meta = (BindWidget))
	TObjectPtr<UProgressBar> Bar;
};
