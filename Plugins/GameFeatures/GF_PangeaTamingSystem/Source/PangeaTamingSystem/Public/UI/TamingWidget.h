// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UI/ACFHUDUserWidget.h"

#include "Minigame/PangeaStruggleRound.h"
#include "Minigame/PangeaTamingRound.h"

#include "TamingWidget.generated.h"

class APangeaTamingStruggle;
class UBorder;
class UImage;
class UTextBlock;

/** Broadcast when the taming minigame ends. bSuccess is true when the creature was calmed in time. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTamingMinigameResult, bool, bSuccess);

/**
 * Taming minigame page: a marker sweeps over a bar and the player presses the confirm key while it is inside the calm
 * zone. In a struggle the bar shows the tamer's grip instead, and the player answers each pull with a direction key.
 * Reports the outcome through OnResult to UPangeaTamingComponent. The Blueprint supplies the bar and the label.
 */
UCLASS()
class PANGEATAMINGSYSTEM_API UTamingWidget : public UACFHUDUserWidget
{
	GENERATED_BODY()

public:
	/** Broadcast when the minigame ends, with true on success and false on too many mistakes, timeout, cancel or teardown. */
	UPROPERTY(BlueprintAssignable, Category = "Taming")
	FOnTamingMinigameResult OnResult;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Judges one press of the confirm key. Ends the minigame when it was the last one needed or one mistake too many. */
	UFUNCTION(BlueprintCallable, Category = "Taming")
	void Press();

private:
	friend class UPangeaTamingComponent;

	/** Starts the round. Called by the taming component once the result delegate is bound. */
	void StartRound(const FPangeaTamingRound& InRound, float Seconds, const FText& InTitle);

	/** Starts a struggle. Scene shows every pull with the creature's body. */
	void StartStruggle(const FPangeaStruggleRound& InRound, APangeaTamingStruggle* InScene);

	void TickStruggle(float InDeltaTime, bool bGamepad);
	void UpdateKeyPrompt(float InDeltaTime, bool bGamepad);
	void OnTimeExpired();
	bool IsRunning() const;
	void Finish(bool bSuccess);
	void BuildBar();
	void UpdateBar(float InDeltaTime);
	void UpdateLabel(const FText& ConfirmKeyName);

	/** The part of the bar in which a press counts. */
	UPROPERTY(Transient)
	TObjectPtr<UImage> ZoneImage;

	/** The moving marker. */
	UPROPERTY(Transient)
	TObjectPtr<UImage> MarkerImage;

	/** Card with the key that answers the current pull. Built for a struggle only. */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> KeyCard;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> KeyLabel;

	FPangeaTamingRound Round;
	FPangeaStruggleRound Struggle;
	TWeakObjectPtr<APangeaTamingStruggle> StruggleScene;
	bool bStruggle = false;
	FText Title;
	FTimerHandle TimerHandle;

	/** Fades from 1 to 0 after a press; bLastPressHit picks the color. */
	float PressFlash = 0.0f;
	bool bLastPressHit = false;
};
