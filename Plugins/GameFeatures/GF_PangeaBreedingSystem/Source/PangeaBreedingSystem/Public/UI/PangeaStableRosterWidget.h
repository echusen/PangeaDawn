// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PangeaStableRosterWidget.generated.h"

class APDDinosaurBase;
class UButton;
class UImage;
class UPanelWidget;
class UPangeaBreedingStableComponent;
class UTextBlock;

/** One tamed creature on the stable page, with the button that moves it between the stable and the player. */
UCLASS(Abstract)
class PANGEABREEDINGSYSTEM_API UPangeaStableRosterEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Shows Creature and whether it can move right now. */
	void Show(APDDinosaurBase* NewCreature, UPangeaBreedingStableComponent* NewStable);

	/** Moves the creature to the stable, or takes it along when it lives there. */
	UFUNCTION(BlueprintCallable, Category = "Breeding|UI")
	void Move();

protected:
	virtual void NativeOnInitialized() override;

	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	/** Sex, affection and what the creature does, or why it cannot move. */
	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> DetailText;

	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UButton> MoveButton;

	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> MoveLabel;

	/** Portrait from the creature definition. */
	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Portrait;

private:
	TWeakObjectPtr<APDDinosaurBase> Creature;
	TWeakObjectPtr<UPangeaBreedingStableComponent> Stable;
};

/**
 * View of the stable page that shows which tamed creatures travel with the player and which live at the stable, moves them, and
 * upgrades the stable. It belongs into a UPangeaBreedingStableWidget and takes the stable from there.
 */
UCLASS(Abstract)
class PANGEABREEDINGSYSTEM_API UPangeaStableRosterWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Row for one creature. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Breeding|UI")
	TSubclassOf<UPangeaStableRosterEntryWidget> EntryClass;

	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UPanelWidget> CompanionList;

	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UPanelWidget> StableList;

	/** Heading with the used and all places, for example "With you 2/3". */
	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> CompanionCount;

	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> StableCount;

	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> LevelText;

	/** What the next level brings and costs. */
	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> UpgradeText;

	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UButton> UpgradeButton;

private:
	UFUNCTION()
	void Upgrade();

	void Refresh();
	void FillList(UPanelWidget& List, const TArray<APDDinosaurBase*>& Creatures, UPangeaBreedingStableComponent* Stable);

	float SecondsToRefresh = 0.0f;
};
