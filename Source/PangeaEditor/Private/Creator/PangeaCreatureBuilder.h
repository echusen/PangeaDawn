#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

class UACFAbilitySet;
class UAnimInstance;
class UAnimMontage;
class UAnimSequence;
class UAnimationAsset;
class UBlendSpace;
class UBlueprint;
class UPangeaCreatureDefinition;
class UPangeaNewCreature;
struct FActionAbilityConfig;
struct FGameplayTag;

/**
 * Makes the assets of one new creature from a template. The template itself never changes. A body with another skeleton gets
 * its own animation Blueprint, blend space, montages and ability set; otherwise the new creature shares those of the template.
 */
class FPangeaCreatureBuilder
{
public:
	FPangeaCreatureBuilder(const UPangeaNewCreature& InRequest, TArray<FText>& InMessages);

	/** Null when a step failed; everything made until then is deleted again. The request must have passed the review. */
	UPangeaCreatureDefinition* Build();

	/** Blueprint component that holds the list of species the player can identify. */
	static const TCHAR* const LogBlueprintPath;

	/** Story flag of a species in the creature log. */
	static FString GetLogTag(const FString& SpeciesName);

private:
	bool MakeAnimationBlueprint();
	bool MakeBlendSpace(UBlendSpace& Original, const FString& Suffix);
	bool MakeAbilities();
	bool MakeBlueprint();
	bool MakeDefinition();
	bool AddSharedData();
	void SetFragments();

	/** Copy of a template montage that plays Clip once. HitTime below zero: the notifies keep their relative times. */
	UAnimMontage* MakeMontage(UAnimMontage& Original, UAnimSequence& Clip, const FString& Role, float HitTime);

	/** Uses Clip for the ability with this tag. Without a clip the creature loses the ability. */
	bool SetAbility(const TCHAR* TagName, UAnimSequence* Clip, const FString& Role, float HitTime);

	/** Ability of the template, otherwise of any other creature that has one with a montage. */
	const FActionAbilityConfig* FindAbility(const FGameplayTag& Tag) const;

	/** New clip for the part an old clip plays, judged by its name. */
	UAnimSequence* FindClipFor(const UAnimationAsset& Old) const;

	template <typename T>
	T* Copy(T& Original, const FString& AssetName, const TCHAR* SubFolder = TEXT(""));

	bool Fail(const FString& Reason);

	const UPangeaNewCreature& Request;
	UPangeaCreatureDefinition& Template;
	TArray<FText>& Messages;
	FString Folder;

	/** Every new asset, in the order they were made. */
	TArray<UObject*> Created;

	/** Animations of the template and what replaces them. */
	TMap<UAnimationAsset*, UAnimationAsset*> Replacements;

	UPangeaCreatureDefinition* Definition = nullptr;
	UBlueprint* Blueprint = nullptr;
	UACFAbilitySet* Abilities = nullptr;
	TSubclassOf<UAnimInstance> AnimationClass;
};
