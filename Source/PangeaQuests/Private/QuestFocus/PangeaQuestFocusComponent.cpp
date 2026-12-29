#include "QuestFocus/PangeaQuestFocusComponent.h"

#include "Engine/World.h"
#include "TimerManager.h"

#include "AQSQuestManagerComponent.h"
#include "Gathering/PangeaItemCheckObjective.h"
#include "Graph/AQSQuest.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaQuestFocus, Log, All);

UPangeaQuestFocusComponent::UPangeaQuestFocusComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UPangeaQuestFocusComponent::BeginPlay()
{
	Super::BeginPlay();

	// Quest state is server authoritative.
	if (!GetOwner()->HasAuthority())
	{
		return;
	}

	QuestManager = GetOwner()->FindComponentByClass<UAQSQuestManagerComponent>();
	if (QuestManager == nullptr)
	{
		UE_LOG(LogPangeaQuestFocus, Warning, TEXT("%s has no quest manager, so the quest focus does not follow the player."), *GetOwner()->GetName());
		return;
	}

	QuestManager->OnObjectiveCompleted.AddDynamic(this, &UPangeaQuestFocusComponent::HandleObjectiveCompleted);
	QuestManager->OnQuestStarted.AddDynamic(this, &UPangeaQuestFocusComponent::HandleQuestStarted);
	QuestManager->OnQuestEnded.AddDynamic(this, &UPangeaQuestFocusComponent::HandleQuestEnded);
	QuestManager->OnTrackedQuestChanged.AddDynamic(this, &UPangeaQuestFocusComponent::HandleTrackedQuestChanged);
	// The first quest may already be tracked.
	HandleTrackedQuestChanged();
}

FGameplayTag UPangeaQuestFocusComponent::ChooseFocus(const FGameplayTag& ProgressedQuest,
	const FGameplayTag& FollowUp,
	const FGameplayTag& TrackedQuest,
	const TArray<FGameplayTag>& FocusHistory,
	const TArray<FGameplayTag>& InProgressQuests)
{
	for (const FGameplayTag& Quest : { ProgressedQuest, FollowUp, TrackedQuest })
	{
		if (InProgressQuests.Contains(Quest))
		{
			return Quest;
		}
	}

	for (int32 Index = FocusHistory.Num() - 1; Index >= 0; --Index)
	{
		if (InProgressQuests.Contains(FocusHistory[Index]))
		{
			return FocusHistory[Index];
		}
	}

	return InProgressQuests.IsEmpty() ? FGameplayTag() : InProgressQuests[0];
}

void UPangeaQuestFocusComponent::HandleObjectiveCompleted(const FGuid& ObjectiveId, const FGameplayTag& Quest)
{
	// Loading a save restarts the running quests, and ACF then reports their open objectives as completed. Only during
	// that moment does the tracked tag, already read from the save, differ from the tracked quest.
	const UAQSQuest* const TrackedQuest = QuestManager->GetCurrentlyTrackedQuest();
	if (TrackedQuest != nullptr && TrackedQuest->GetQuestTag() != QuestManager->GetCurrentlyTrackedQuestTag())
	{
		return;
	}

	// Items are often picked up while working on another quest (felled trees drop feathers), so they never take the focus.
	const UAQSQuest* const QuestObject = QuestManager->GetQuest(Quest);
	const bool bIsItemObjective = QuestObject != nullptr && Cast<UPangeaItemCheckObjective>(QuestObject->GetObjectiveById(ObjectiveId)) != nullptr;
	if (bIsItemObjective && QuestManager->GetCurrentlyTrackedQuestTag() != Quest)
	{
		return;
	}

	ProgressedQuest = Quest;
	RequestFocusUpdate();
}

void UPangeaQuestFocusComponent::HandleQuestStarted(const FGameplayTag& Quest)
{
	// A follow-up can start before or after its parent ends.
	const FGameplayTag* const FollowUp = FollowUpQuests.Find(ProgressedQuest);
	if (FollowUp != nullptr && *FollowUp == Quest)
	{
		RequestFocusUpdate();
	}
}

void UPangeaQuestFocusComponent::HandleQuestEnded(const FGameplayTag& Quest, const bool bSuccessful)
{
	FocusHistory.Remove(Quest);

	// Another quest that ends by itself must not undo the player's choice in the journal.
	if (Quest == ProgressedQuest || !QuestManager->GetCurrentlyTrackedQuestTag().IsValid())
	{
		RequestFocusUpdate();
	}
}

void UPangeaQuestFocusComponent::HandleTrackedQuestChanged()
{
	const FGameplayTag TrackedQuest = QuestManager->GetCurrentlyTrackedQuestTag();
	if (!TrackedQuest.IsValid())
	{
		return;
	}

	FocusHistory.Remove(TrackedQuest);
	FocusHistory.Add(TrackedQuest);
}

void UPangeaQuestFocusComponent::RequestFocusUpdate()
{
	if (bUpdateRequested)
	{
		return;
	}

	// The quest manager is in the middle of its own update here: the quest may end and the next one may start in this frame.
	bUpdateRequested = true;
	GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UPangeaQuestFocusComponent::UpdateFocus);
}

void UPangeaQuestFocusComponent::UpdateFocus()
{
	bUpdateRequested = false;

	TArray<FGameplayTag> InProgressQuests;
	for (const UAQSQuest* const Quest : QuestManager->GetInProgressQuests())
	{
		if (Quest != nullptr)
		{
			InProgressQuests.Add(Quest->GetQuestTag());
		}
	}

	// A quest can end in one of several follow-ups (Taco or Meddylos). They are chained in the map, and the first one that runs counts.
	FGameplayTag FollowUp = FollowUpQuests.FindRef(ProgressedQuest);
	for (int32 Step = 0; Step < FollowUpQuests.Num() && FollowUp.IsValid() && !InProgressQuests.Contains(FollowUp); ++Step)
	{
		FollowUp = FollowUpQuests.FindRef(FollowUp);
	}

	const FGameplayTag TrackedQuest = QuestManager->GetCurrentlyTrackedQuestTag();
	const FGameplayTag Focus = ChooseFocus(ProgressedQuest, FollowUp, TrackedQuest, FocusHistory, InProgressQuests);
	if (!Focus.IsValid() || Focus == TrackedQuest)
	{
		return;
	}

	UE_LOG(LogPangeaQuestFocus, Log, TEXT("Focus moves from %s to %s."), *TrackedQuest.ToString(), *Focus.ToString());
	QuestManager->TrackInProgressQuestByTag(Focus);
}
