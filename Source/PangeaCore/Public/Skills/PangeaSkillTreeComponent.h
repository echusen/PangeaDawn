#pragma once

#include "CoreMinimal.h"
#include "ACFSkillTreeComponent.h"

#include "PangeaSkillTreeComponent.generated.h"

struct FOnAttributeChangeData;

/**
 * Skill trees of the player. Different from ACF's component, one learned neighbour is enough to learn a skill, every new
 * level gives skill points, and learned skills work again after loading a game. It replaces the ACF component that the
 * player Blueprint inherits, so the ACF widgets find this one.
 */
UCLASS(ClassGroup = (Pangea), meta = (BlueprintSpawnableComponent))
class PANGEACORE_API UPangeaSkillTreeComponent : public UACFSkillTreeComponent
{
	GENERATED_BODY()

public:
	/** Like ACF's Can Unlock Skill, but one learned skill below is enough. Use it instead of the ACF function. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Skills")
	bool CanLearnSkill(const FGameplayTag& SkillTreeTag, const FGuid& SkillNodeId, ECanUnlockSkillResult& OutResult);

	virtual void UnlockSkillFromTree_Implementation(const FGameplayTag& SkillTreeTag, const FGuid& SkillNodeId) override;

	/** The save system calls it by name after it has restored the learned skills. */
	UFUNCTION()
	void OnComponentLoaded();

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void HandleLevelUp(int32 NewLevel);

	/** Gives the ability and the effect of a skill, in place of those it gave before. */
	void ApplySkill(const FGameplayTag& SkillTreeTag, const UACFBaseSkillNode& Node);
	void HandleRunningChanged(const FOnAttributeChangeData& Change);

	/** Speeds of the character without any bonus. Zero until the first bonus. */
	float JogSpeed = 0.0f;
	float SprintSpeed = 0.0f;
};
