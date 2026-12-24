#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"

#include "PangeaQuestFocusComponent.generated.h"

class UAQSQuestManagerComponent;

/**
 * Keeps the tracked quest on the quest line the player is working on. ACF tracks a new quest only while nothing is
 * tracked, so a follow-up quest that starts during its parent's last dialogue never gets the focus by itself.
 *
 * Add it next to the quest manager on the player controller. Completing an objective focuses its quest. When a quest
 * ends, its follow-up gets the focus, or else the quest that was focused before. A quest the player picks in the
 * journal stays focused until the player makes progress in another one.
 */
UCLASS(ClassGroup = (Quests), meta = (BlueprintSpawnableComponent))
class PANGEAQUESTS_API UPangeaQuestFocusComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPangeaQuestFocusComponent();

	/**
	 * Returns the quest that should have the focus.
	 * @param ProgressedQuest Quest the player made progress in last. It may have ended.
	 * @param FollowUp Quest that continues ProgressedQuest. May be invalid.
	 * @param TrackedQuest Quest that has the focus now. May be invalid.
	 * @param FocusHistory Quests that had the focus before, newest last.
	 * @param InProgressQuests Quests the player can still work on.
	 */
	static FGameplayTag ChooseFocus(const FGameplayTag& ProgressedQuest,
		const FGameplayTag& FollowUp,
		const FGameplayTag& TrackedQuest,
		const TArray<FGameplayTag>& FocusHistory,
		const TArray<FGameplayTag>& InProgressQuests);

protected:
	virtual void BeginPlay() override;

	/** The quest that continues each quest line. Key: a quest. Value: the quest to focus when it ends, if it was started. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Pangea|Quest Focus", meta = (ForceInlineRow, Categories = "Quest"))
	TMap<FGameplayTag, FGameplayTag> FollowUpQuests;

private:
	UFUNCTION()
	void HandleObjectiveCompleted(const FGuid& ObjectiveId, const FGameplayTag& Quest);

	UFUNCTION()
	void HandleQuestStarted(const FGameplayTag& Quest);

	UFUNCTION()
	void HandleQuestEnded(const FGameplayTag& Quest, bool bSuccessful);

	UFUNCTION()
	void HandleTrackedQuestChanged();

	void RequestFocusUpdate();
	void UpdateFocus();

	UPROPERTY(Transient)
	TObjectPtr<UAQSQuestManagerComponent> QuestManager;

	/** Quest the player made progress in last. */
	FGameplayTag ProgressedQuest;

	/** Quests that had the focus, newest last. */
	TArray<FGameplayTag> FocusHistory;

	bool bUpdateRequested = false;
};
