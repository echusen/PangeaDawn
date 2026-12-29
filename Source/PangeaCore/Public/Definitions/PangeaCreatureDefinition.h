#pragma once

#include "CoreMinimal.h"
#include "Data/ACFCharacterDataAsset.h"
#include "Types/BreedingTypes.h"
#include "PangeaCreatureDefinition.generated.h"

class AActor;
class UGameplayEffect;

/**
 * The one data asset of a creature. The ACF part holds team, attributes, abilities, mesh and capsule; the fragments hold
 * everything Pangea adds (taming, hunting, breeding, growth, mining, creature log, senses). ACF spawners take it directly.
 */
UCLASS(BlueprintType)
class PANGEACORE_API UPangeaCreatureDefinition : public UACFCharacterDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Definition")
	FName SpeciesId = NAME_None;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Definition")
	TSoftClassPtr<AActor> CreatureClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Definition")
	ECreatureGenderAssignmentMode GenderAssignmentMode = ECreatureGenderAssignmentMode::Randomize;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Definition", meta=(EditCondition="GenderAssignmentMode == ECreatureGenderAssignmentMode::UseDefault", EditConditionHides))
	ECreatureGender DefaultGender = ECreatureGender::Female;

	/**
	 * Endless effect on the player while this creature is tame, on its feet and close. Several creatures with the same effect
	 * count once.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Companion")
	TSubclassOf<UGameplayEffect> CompanionEffect;

	/** What CompanionEffect does, in a few words for the companion list, for example "+1 looting". */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Companion")
	FText CompanionEffectText;

	/** True when the ACF part is filled in. A definition without a team only identifies the species. */
	UFUNCTION(BlueprintPure, Category="Definition")
	bool HasCharacterProfile() const { return Team.IsValid(); }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	template <typename T>
	T* GetFragment() const
	{
		return Cast<T>(GetFragmentByClass(T::StaticClass()));
	}
};
