// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PangeaBreedingStableWidget.generated.h"

class APangeaEggActor;
class UPangeaBreedableComponent;
class UPangeaBreedingStableComponent;
class UButton;
class UWidgetSwitcher;

/**
 * Native base of the breeding stable screen: holds the selected parent pair, validates it every tick
 * to drive the breed button and summary text, sends breeding requests to the stable and forwards spawned eggs to Blueprint.
 */
UCLASS()
class PANGEABREEDINGSYSTEM_API UPangeaBreedingStableWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UPangeaBreedingStableWidget(const FObjectInitializer& ObjectInitializer);

	/** The stable this UI represents */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Breeding|References", meta = (ExposeOnSpawn = true))
	TObjectPtr<UPangeaBreedingStableComponent> CurrentStable;

	/** Currently selected male creature */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Breeding|Selection")
	TObjectPtr<UPangeaBreedableComponent> SelectedMale;

	/** Currently selected female creature */
	UPROPERTY(BlueprintReadWrite, EditAnywhere, Category = "Breeding|Selection")
	TObjectPtr<UPangeaBreedableComponent> SelectedFemale;

	/** Called when the player initiates a breeding attempt */
	UFUNCTION(BlueprintCallable, Category = "Breeding|UI")
	void TryBreedUI();

	/** Adds an egg to the UI list (designer overrides this in Blueprint) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Breeding|UI")
	void AddEggEntry(APangeaEggActor* Egg);

	/** Clears UI selection (designer override optional) */
	UFUNCTION(BlueprintImplementableEvent, Category = "Breeding|UI")
	void ClearSelection();

	/** The creatures that can breed here changed: one came, left or grew up. Fill the lists of males and females again. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Breeding|UI")
	void OnParentsChanged();

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Holds the two views of the page: first the creatures, then breeding. */
	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidgetOptional))
	TObjectPtr<UWidgetSwitcher> Views;

	/** Shows who is at the stable and who travels with the player. */
	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidgetOptional))
	TObjectPtr<UButton> CreaturesTab;

	/** Shows the parents and the eggs. */
	UPROPERTY(BlueprintReadOnly, Category = "Breeding|UI", meta = (BindWidgetOptional))
	TObjectPtr<UButton> BreedingTab;

	UFUNCTION()
	void ShowCreatures();

	UFUNCTION()
	void ShowBreeding();

	/** Callback for when an egg is spawned from the stable */
	UFUNCTION()
	void OnEggSpawned(APangeaEggActor* NewEgg);

	/** Validates that both selected parents are breedable and belong to the same species */
	bool ValidateParentPair(UPangeaBreedableComponent* Male, UPangeaBreedableComponent* Female, FString& OutReason) const;

	/** The line above the breed button: what is missing for a pair, or that it is ready. Reason comes from ValidateParentPair. */
	FText GetHint(bool bValidPair, const FString& Reason) const;

private:
	void ShowView(int32 Index);

	/** Announces OnParentsChanged when needed, and forgets a selected parent that left. */
	void WatchParents();

	/** Creatures in the lists of males and females. */
	TArray<TWeakObjectPtr<UPangeaBreedableComponent>> ShownParents;
};
