#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "PangeaCommandWheelWidget.generated.h"

class UBorder;
class UTextBlock;

/** Draws the command wheel of UPangeaCompanionCommandComponent. Give it a square slot in the middle of the HUD. */
UCLASS()
class PANGEADINOSAURAI_API UPangeaCommandWheelWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	/** One entry per order, in the order of EPangeaCompanionOrder. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Entries;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RecipientText;

	/** Button plates of the UI theme for the other orders and for the one the player points at. */
	UPROPERTY(Transient)
	FSlateBrush IdleBrush;

	UPROPERTY(Transient)
	FSlateBrush PointedBrush;

	/** Runs from 0 (closed) to 1 (open), so the wheel grows instead of popping up. */
	float Openness = 0.0f;
};
