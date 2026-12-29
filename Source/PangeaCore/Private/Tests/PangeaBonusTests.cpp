#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include "Attributes/PangeaAttributeSet.h"
#include "Progression/PangeaProgressionLibrary.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaBonusTest, "Pangea.Progression.Bonus", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaBonusTest::RunTest(const FString& Parameters)
{
	const FGameplayAttribute Looting = GetDefault<UPangeaAttributeSet>()->LootingAttribute();
	TestEqual(TEXT("Nobody has no bonus"), UPangeaProgressionLibrary::GetBonus(nullptr, Looting), 0);

	UWorld* const World = UWorld::CreateWorld(EWorldType::EditorPreview, false);
	AActor* const Actor = World->SpawnActor<AActor>();
	UAbilitySystemComponent* const AbilitySystem = NewObject<UAbilitySystemComponent>(Actor);
	AbilitySystem->RegisterComponent();
	TestEqual(TEXT("A character without the attribute set has no bonus"), UPangeaProgressionLibrary::GetBonus(Actor, Looting), 0);

	AbilitySystem->AddSet<UPangeaAttributeSet>();
	TestEqual(TEXT("The bonus starts at zero"), UPangeaProgressionLibrary::GetBonus(Actor, Looting), 0);

	AbilitySystem->SetNumericAttributeBase(Looting, 2.0f);
	TestEqual(TEXT("The bonus is the attribute"), UPangeaProgressionLibrary::GetBonus(Actor, Looting), 2);

	AbilitySystem->SetNumericAttributeBase(Looting, -1.0f);
	TestEqual(TEXT("A malus does not go below zero"), UPangeaProgressionLibrary::GetBonus(Actor, Looting), 0);

	World->DestroyWorld(false);
	return true;
}

#endif
