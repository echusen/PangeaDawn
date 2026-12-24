#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/ScopeExit.h"

#include "ACFPrimaryAttributeSet.h"
#include "Components/PangeaGASStatisticsComponent.h"
#include "Components/PangeaTamingComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaTamedLevelingTest, "Pangea.ACF.Taming.OnlyTamedCreaturesLevelUp", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPangeaTamedLevelingTest::RunTest(const FString& Parameters)
{
	UWorld* const World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Temporary test world"), World))
	{
		return false;
	}

	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};

	AActor* const Creature = World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("Creature"), Creature))
	{
		return false;
	}

	UAbilitySystemComponent* const AbilitySystem = NewObject<UAbilitySystemComponent>(Creature);
	UPangeaTamingComponent* const Taming = NewObject<UPangeaTamingComponent>(Creature);
	UPangeaGASStatisticsComponent* const Statistics = NewObject<UPangeaGASStatisticsComponent>(Creature);
	for (UActorComponent* const Component : TArray<UActorComponent*>{ AbilitySystem, Taming, Statistics })
	{
		Creature->AddInstanceComponent(Component);
		Component->RegisterComponent();
	}
	AbilitySystem->AddSet<UACFPrimaryAttributeSet>();
	Creature->DispatchBeginPlay();

	const FGameplayAttribute Strength = GetDefault<UACFPrimaryAttributeSet>()->StrengthAttribute();
	const FGameplayAttribute Constitution = GetDefault<UACFPrimaryAttributeSet>()->ConstitutionAttribute();
	AbilitySystem->SetNumericAttributeBase(Strength, 5.0f);
	AbilitySystem->SetNumericAttributeBase(Constitution, 0.0f);

	Statistics->AddExp(1000);
	TestEqual(TEXT("A wild creature gains no level"), Statistics->GetCurrentLevel(), 1);

	Taming->TamedState = ETameState::Tamed;
	Statistics->AddExp(99);
	TestEqual(TEXT("Not enough experience for level 2"), Statistics->GetCurrentLevel(), 1);
	Statistics->AddExp(1 + 200);
	TestEqual(TEXT("100 and 200 experience give two levels"), Statistics->GetCurrentLevel(), 3);
	TestEqual(TEXT("No experience is left over"), Statistics->GetCurrentExp(), 0);
	TestEqual(TEXT("Every level adds one strength"), AbilitySystem->GetNumericAttributeBase(Strength), 7.0f);
	TestEqual(TEXT("Every level adds one constitution, which drives health"), AbilitySystem->GetNumericAttributeBase(Constitution), 2.0f);

	for (int32 Kill = 0; Kill < 100; ++Kill)
	{
		Statistics->AddExp(500);
	}
	TestEqual(TEXT("Leveling stops at the maximum"), Statistics->GetCurrentLevel(), 10);

	return !HasAnyErrors();
}

#endif
