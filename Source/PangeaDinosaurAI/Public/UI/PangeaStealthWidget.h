#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "PangeaStealthWidget.generated.h"

/**
 * Shows for every enemy how close it is to finding the player: a ring above its head that fills, or at the edge of the
 * screen when the enemy is out of view. Reads UPangeaStealthComponent. Give it a slot that fills the HUD.
 */
UCLASS()
class PANGEADINOSAURAI_API UPangeaStealthWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	/** Awareness below this is not shown. */
	UPROPERTY(EditAnywhere, Category = "Pangea|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ShownFrom = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Pangea|Stealth", meta = (ClampMin = "4.0"))
	float RingRadius = 15.0f;

private:
	/** Position on the widget for an enemy: above its head, or at the edge in its direction. */
	FVector2D GetMarkPosition(const AActor& Enemy, const FVector2D& Size) const;
};
