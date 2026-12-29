#pragma once

#include "CoreMinimal.h"
#include "ACFBaseAttributeSet.h"

#include "PangeaAttributeSet.generated.h"

/**
 * Player attributes that ACF does not have. Persuasion is a primary attribute like Strength: it has a start value and is
 * saved. All others are bonuses: they start at zero and only gameplay effects raise them (companions, skills, equipment), so
 * they must stay out of the table of saved attributes. UPangeaStatLibrary turns them into what they do in the game, with
 * the numbers of the Project Settings under Pangea > Stats and Skills.
 */
UCLASS()
class PANGEACORE_API UPangeaAttributeSet : public UACFBaseAttributeSet
{
	GENERATED_BODY()

public:
	/** How well the player gets along with creatures and people. The base of taming and intimidation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pangea Primary")
	FGameplayAttributeData Persuasion;
	ATTRIBUTE_ACCESSORS(UPangeaAttributeSet, Persuasion);

	/** Each point forgives one more mistake in a taming round with a large creature. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pangea Bonuses")
	FGameplayAttributeData LargeTaming;
	ATTRIBUTE_ACCESSORS(UPangeaAttributeSet, LargeTaming);

	/** Each point rolls once more for loot; the best roll counts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pangea Bonuses")
	FGameplayAttributeData Looting;
	ATTRIBUTE_ACCESSORS(UPangeaAttributeSet, Looting);

	/** Makes every taming round easier, on top of Persuasion. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pangea Bonuses")
	FGameplayAttributeData Taming;
	ATTRIBUTE_ACCESSORS(UPangeaAttributeSet, Taming);

	/** Counts on top of the tracking skill the player has practiced. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pangea Bonuses")
	FGameplayAttributeData Tracking;
	ATTRIBUTE_ACCESSORS(UPangeaAttributeSet, Tracking);

	/** Makes creatures and enemies notice the player later, on top of Intelligence and Dexterity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pangea Bonuses")
	FGameplayAttributeData Stealth;
	ATTRIBUTE_ACCESSORS(UPangeaAttributeSet, Stealth);

	/** Frightens creatures and impresses people, on top of what Persuasion and Intelligence give. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pangea Bonuses")
	FGameplayAttributeData Intimidation;
	ATTRIBUTE_ACCESSORS(UPangeaAttributeSet, Intimidation);

	/** Makes eggs hatch and young creatures grow faster. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pangea Bonuses")
	FGameplayAttributeData Husbandry;
	ATTRIBUTE_ACCESSORS(UPangeaAttributeSet, Husbandry);

	/** Makes the player jog and sprint faster. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "Pangea Bonuses")
	FGameplayAttributeData Running;
	ATTRIBUTE_ACCESSORS(UPangeaAttributeSet, Running);

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
};
