// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PangeaFarmRosterWidget.generated.h"

class APDDinosaurBase;
class UButton;
class UImage;
class UPanelWidget;
class UPangeaBreedingFarmComponent;
class UTextBlock;

/** One tamed creature on the farm page, with the button that moves it between the farm and the player. */
UCLASS(Abstract)
class PANGEABREEDINGSYSTEM_API UPangeaFarmRosterEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Shows Creature and whether it can move right now. */
	void Show(APDDinosaurBase* NewCreature, UPangeaBreedingFarmComponent* NewFarm);

	/** Moves the creature to the farm, or takes it along when it lives there. */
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
	TWeakObjectPtr<UPangeaBreedingFarmComponent> Farm;
};

/**
 * View of the farm page that shows which tamed creatures travel with the player and which live at the farm, moves them, and
 * upgrades the farm. It belongs into a UPangeaBreedingFarmWidget and takes the farm from there.
 */
UCLASS(Abstract)
class PANGEABREEDINGSYSTEM_API UPangeaFarmRosterWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Row for one creature. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Breeding|UI")
	TSubclassOf<UPangeaFarmRosterEntryWidget> EntryClass;

	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UPanelWidget> CompanionList;

	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UPanelWidget> FarmList;

	/** Heading with the used and all places, for example "With you 2/3". */
	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> CompanionCount;

	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidget))
	TObjectPtr<UTextBlock> FarmCount;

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
	void FillList(UPanelWidget& List, const TArray<APDDinosaurBase*>& Creatures, UPangeaBreedingFarmComponent* Farm);

	float SecondsToRefresh = 0.0f;
};
