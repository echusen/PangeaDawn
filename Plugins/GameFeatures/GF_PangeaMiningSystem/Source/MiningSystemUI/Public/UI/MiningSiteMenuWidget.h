#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MiningSiteMenuWidget.generated.h"

class AMiningSiteActor;
class APawn;
class APDDinosaurBase;
class UBorder;
class UButton;
class UTextBlock;
class UVerticalBox;

/**
 * Mining site menu. Shows the site's level, storage, crew and next upgrade cost, refreshes on a
 * timer while open, and forwards upgrade, recruit, sync and advance-day requests to the site actor.
 */
UCLASS()
class MININGSYSTEMUI_API UMiningSiteMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Binds the menu to a mining site and the pawn using it, then refreshes every text and button. */
	UFUNCTION(BlueprintCallable, Category = "Mining")
	void InitializeFromSite(AMiningSiteActor* InSiteActor, APawn* InInteractingPawn);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	void BuildWidgetTree();
	void RefreshUI();
	void CloseMenu();
	FText BuildStatusText() const;
	FText BuildCostText() const;
	FText BuildHintText() const;
	void UpdateActionLabels();
	void RefreshCreature();
	void SendInteraction(const FString& InteractionType);

	UFUNCTION()
	void HandleRefreshTick();

	UFUNCTION()
	void OnUpgradeClicked();

	UFUNCTION()
	void OnRecruitWorkerClicked();

	/** Puts the offered creature to work, or sends the working one back. */
	UFUNCTION()
	void OnCreatureClicked();

	/** Offers the next free creature. */
	UFUNCTION()
	void OnNextCreatureClicked();

	UFUNCTION()
	void OnSyncProductionClicked();

	UFUNCTION()
	void OnAdvanceDayClicked();

	UFUNCTION()
	void OnCloseClicked();

	UPROPERTY(Transient)
	TObjectPtr<AMiningSiteActor> SiteActor;

	UPROPERTY(Transient)
	TObjectPtr<APawn> InteractingPawn;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> RootBorder;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> RootBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CostText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> UpgradeButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> UpgradeButtonText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> RecruitWorkerButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RecruitWorkerButtonText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> SyncProductionButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SyncProductionButtonText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> AdvanceDayButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> AdvanceDayButtonText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> CloseButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CloseButtonText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CreatureText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> CreatureButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CreatureButtonText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> NextCreatureButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NextCreatureButtonText;

	/** Creature the button puts to work. */
	TWeakObjectPtr<APDDinosaurBase> OfferedCreature;

	FTimerHandle RefreshTimerHandle;
};
