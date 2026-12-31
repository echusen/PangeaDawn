// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "RequirementEntryWidget.generated.h"

class UImage;
class UTextBlock;
class UUpgradeRequirement;

/** One row of the upgrade menu's requirement list. Shows a requirement and whether the player meets it. */
UCLASS()
class PANGEABASEUPGRADESYSTEM_API URequirementEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Requirement this row stands for. */
	UPROPERTY(BlueprintReadOnly, Category = "Requirement")
	TObjectPtr<UUpgradeRequirement> Requirement;

	/** Optional bound image that shows the icon of a required item. Other requirements leave it as it is in the widget. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UImage> RequirementIcon;

	/** Colour of the status text when the player meets the requirement. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Requirement|UI")
	FLinearColor MetColor = FLinearColor(0.35f, 0.75f, 0.35f);

	/** Colour of the status text while the requirement is not met. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Requirement|UI")
	FLinearColor UnmetColor = FLinearColor(0.9f, 0.35f, 0.22f);

	/** Optional bound text block that shows the requirement description. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> RequirementText;

	/** Optional bound text block that shows Met or Not Met. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	/** Stores the requirement and fills the bound text blocks. bMet selects the status text. */
	UFUNCTION(BlueprintCallable, Category = "Requirement")
	void InitFromRequirement(UUpgradeRequirement* InRequirement, bool bMet);

protected:
	virtual void NativeConstruct() override;

private:
	bool bRequirementMet = false;
};
