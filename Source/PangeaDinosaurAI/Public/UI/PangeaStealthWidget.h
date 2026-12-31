#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/PangeaStealthComponent.h"

#include "PangeaStealthWidget.generated.h"

/**
 * Shows for every enemy how close it is to finding the player: a ring above its head that fills, or at the edge of the
 * screen, with a pointer, when the enemy is out of view. The sign inside tells the sense: an eye that opens, sound waves,
 * or drifting scent. Reads UPangeaStealthComponent. Give it a slot that fills the HUD.
 */
UCLASS()
class PANGEADINOSAURAI_API UPangeaStealthWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	/** Awareness below this is not shown. */
	UPROPERTY(EditAnywhere, Category = "Pangea|Stealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ShownFrom = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Pangea|Stealth", meta = (ClampMin = "4.0"))
	float RingRadius = 15.0f;

	/** How quickly the ring follows the awareness of the enemy. Higher is snappier. */
	UPROPERTY(EditAnywhere, Category = "Pangea|Stealth", meta = (ClampMin = "1.0"))
	float FillSpeed = 14.0f;

private:
	/** What is on screen for one enemy. It follows the enemy smoothly, because enemies think only a few times per second. */
	struct FMark
	{
		TWeakObjectPtr<AACFAIController> Controller;
		EPangeaNotice Notice = EPangeaNotice::Senses;
		float Awareness = 0.0f;
		float Opacity = 0.0f;

		/** Runs from 1 to 0 after the enemy has noticed with another sense or has become much surer. */
		float Pulse = 0.0f;

		/** Seconds since the fight began; negative while there is none. */
		float SecondsAlert = -1.0f;
	};

	/** Position on the widget for an enemy: above its head, or at the edge in its direction. OutPointer is that direction, or zero while the enemy is in view. */
	FVector2D GetMarkPosition(const AActor& Enemy, const FVector2D& Size, FVector2D& OutPointer) const;

	TArray<FMark> Marks;
};
