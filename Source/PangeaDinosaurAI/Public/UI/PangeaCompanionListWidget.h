#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "PangeaCompanionListWidget.generated.h"

class APDDinosaurBase;
class UBorder;
class UPangeaCompanionCommandComponent;
class UProgressBar;
class UTextBlock;
class UVerticalBox;

/** HUD list of the player's tamed creatures: name, level, health and what each one does. Hidden without companions. */
UCLASS()
class PANGEADINOSAURAI_API UPangeaCompanionListWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Most creatures shown at once. */
	UPROPERTY(EditAnywhere, Category = "Pangea|Companions", meta = (ClampMin = "1"))
	int32 MaxRows = 6;

	/** Shown below the list, so the player knows how to give orders. */
	UPROPERTY(EditAnywhere, Category = "Pangea|Companions")
	FText HintText = NSLOCTEXT("PangeaCompanions", "WheelHint", "Hold Left Ctrl to give orders");

private:
	/** Widgets of one creature. */
	struct FRow
	{
		TWeakObjectPtr<UBorder> Border;
		TWeakObjectPtr<UTextBlock> Name;
		TWeakObjectPtr<UTextBlock> Activity;
		TWeakObjectPtr<UProgressBar> Health;
	};

	void Refresh();
	void AddRow();
	void UpdateRow(const FRow& Row, const APDDinosaurBase& Creature, const UPangeaCompanionCommandComponent& Commander) const;
	UTextBlock* MakeText(int32 Size, const FLinearColor& Color);

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> List;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Hint;

	TArray<FRow> Rows;
	float SecondsToRefresh = 0.0f;
};
