#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "PangeaCreatureLogWidget.generated.h"

class UPanelWidget;
class UTextBlock;
class UPangeaCreatureDefinition;

/** One species in the creature log. A species that is not identified yet shows no name and a hint instead of facts. */
UCLASS(Abstract)
class GF_PANGEAHUNTINGSYSTEMRUNTIME_API UPangeaCreatureLogEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Fills the text blocks from Entry. */
	void InitFromDefinition(const UPangeaCreatureDefinition& Definition, bool bIdentified);

protected:
	/** Shows the species name, or "Unknown creature". */
	UPROPERTY(BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	/** Shows the description, or how to identify the species. */
	UPROPERTY(BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (BindWidget))
	TObjectPtr<UTextBlock> DescriptionText;

	/** Shows the facts. Hidden while the species is not identified. */
	UPROPERTY(BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (BindWidget))
	TObjectPtr<UTextBlock> FactsText;
};

/** Creature log page of the in-game menu. Lists every species each time the menu opens. */
UCLASS(Abstract)
class GF_PANGEAHUNTINGSYSTEMRUNTIME_API UPangeaCreatureLogWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Rebuilds the list from the owning player's creature log. */
	UFUNCTION(BlueprintCallable, Category = "Hunting|Creature Log")
	void RefreshEntries();

protected:
	virtual void NativeConstruct() override;

	/** Panel the species rows are added to. */
	UPROPERTY(BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (BindWidget))
	TObjectPtr<UPanelWidget> EntryList;

	/** Shows how many species are identified, for example "2 / 4". */
	UPROPERTY(BlueprintReadOnly, Category = "Hunting|Creature Log", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CountText;

	/** Row widget created for each species. Required. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hunting|Creature Log")
	TSubclassOf<UPangeaCreatureLogEntryWidget> EntryClass;
};
