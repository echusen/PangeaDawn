#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "PangeaNotificationListWidget.generated.h"

class UBorder;
class USoundBase;
class UTextBlock;
class UVerticalBox;

/**
 * Shows every ACF notification as a card that slides in, wraps long text and stays long enough to be read.
 * Place it on the HUD; the width of its slot is the width of the cards.
 */
UCLASS()
class PANGEACORE_API UPangeaNotificationListWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Adds a card. The same text again restarts the card that is already on screen and counts it up. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Notifications")
	void AddNotification(const FText& Message, float Duration);

	/** Seconds a message stays on screen: at least MinimumSeconds, more for long text. */
	static float GetReadingSeconds(const FText& Message, float MinimumSeconds);

	/** Cards on the screen, including those that are fading out. */
	int32 GetCardCount() const
	{
		return Cards.Num();
	}

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Cards on screen at once. A new one pushes the oldest out. */
	UPROPERTY(EditAnywhere, Category = "Pangea|Notifications", meta = (ClampMin = "1"))
	int32 MaxCards = 4;

	/** Text size of a card. */
	UPROPERTY(EditAnywhere, Category = "Pangea|Notifications", meta = (ClampMin = "8"))
	int32 FontSize = 15;

	/** Background of a card. */
	UPROPERTY(EditAnywhere, Category = "Pangea|Notifications")
	FLinearColor CardColor = FLinearColor(0.015f, 0.018f, 0.022f, 0.82f);

	/** Outline of a card. New cards flash in this color. */
	UPROPERTY(EditAnywhere, Category = "Pangea|Notifications")
	FLinearColor AccentColor = FLinearColor(0.85f, 0.58f, 0.2f, 1.0f);

	/** Played when a card appears. Optional. */
	UPROPERTY(EditAnywhere, Category = "Pangea|Notifications")
	TObjectPtr<USoundBase> AppearSound;

private:
	/** One message on the screen. */
	struct FCard
	{
		FText Message;
		TWeakObjectPtr<UBorder> Border;
		TWeakObjectPtr<UTextBlock> Label;
		float Age = 0.0f;
		float Lifetime = 0.0f;
		int32 Count = 1;
	};

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> List;

	TArray<FCard> Cards;
};
