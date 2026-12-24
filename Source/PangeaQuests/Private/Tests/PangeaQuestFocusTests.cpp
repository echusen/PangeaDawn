#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "GameplayTagContainer.h"

#include "QuestFocus/PangeaQuestFocusComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaQuestFocusTest, "Pangea.Quests.Focus.FollowsTheQuestLine", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaQuestFocusTest::RunTest(const FString& Parameters)
{
	const auto Tag = [](const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(Name); };
	const FGameplayTag Palisade = Tag(TEXT("Quest.BuildPalisade"));
	const FGameplayTag Track = Tag(TEXT("Quest.LearnToTrack"));
	const FGameplayTag Woman = Tag(TEXT("Quest.ScaredWoman"));
	const FGameplayTag Feathers = Tag(TEXT("Quest.ScaredWomanFeathers"));
	const FGameplayTag None;
	const auto Choose = &UPangeaQuestFocusComponent::ChooseFocus;

	TestEqual(TEXT("Progress moves the focus to that quest"), Choose(Track, None, Palisade, { Palisade }, { Track, Palisade }), Track);
	TestEqual(TEXT("An accepted follow-up gets the focus"), Choose(Woman, Feathers, None, { Palisade }, { Track, Palisade, Feathers }), Feathers);
	TestEqual(TEXT("A follow-up beats a quest that is still tracked"), Choose(Woman, Feathers, Palisade, { Palisade }, { Track, Palisade, Feathers }), Feathers);
	TestEqual(TEXT("A declined follow-up returns to the previous quest"), Choose(Woman, Feathers, None, { Track, Palisade }, { Track, Palisade }), Palisade);
	TestEqual(TEXT("The next quest that ACF tracked stays"), Choose(Woman, None, Palisade, { Track, Palisade }, { Track, Palisade }), Palisade);
	TestEqual(TEXT("Without a history any open quest is used"), Choose(Woman, None, None, {}, { Track }), Track);
	TestFalse(TEXT("No open quest means no focus"), Choose(Woman, Feathers, None, { Palisade }, {}).IsValid());

	return !HasAnyErrors();
}
#endif
