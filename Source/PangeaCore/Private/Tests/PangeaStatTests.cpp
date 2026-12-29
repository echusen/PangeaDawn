#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include "Attributes/PangeaAttributeSet.h"
#include "Progression/PangeaStatLibrary.h"
#include "Settings/PangeaProgressionSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPangeaStatTest, "Pangea.Progression.Stats", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaStatTest::RunTest(const FString& Parameters)
{
	const UPangeaProgressionSettings* const Settings = GetDefault<UPangeaProgressionSettings>();
	const UPangeaAttributeSet* const Attributes = GetDefault<UPangeaAttributeSet>();
	TestEqual(TEXT("Nobody tames like a new player"), UPangeaStatLibrary::GetTamingEase(nullptr, nullptr), 1.0f);
	TestEqual(TEXT("Nobody gets one roll for loot"), UPangeaStatLibrary::GetLootRolls(nullptr), 1.0f);

	UWorld* const World = UWorld::CreateWorld(EWorldType::EditorPreview, false);
	AActor* const Actor = World->SpawnActor<AActor>();
	UAbilitySystemComponent* const AbilitySystem = NewObject<UAbilitySystemComponent>(Actor);
	AbilitySystem->RegisterComponent();
	AbilitySystem->AddSet<UPangeaAttributeSet>();
	AbilitySystem->SetNumericAttributeBase(Attributes->PersuasionAttribute(), Settings->StartPersuasion);
	TestEqual(TEXT("A new player tames normally"), UPangeaStatLibrary::GetTamingEase(Actor, nullptr), 1.0f);
	TestEqual(TEXT("A new player is noticed normally"), UPangeaStatLibrary::GetNoticeScale(Actor), 1.0f);
	TestEqual(TEXT("A new player frightens normally"), UPangeaStatLibrary::GetFearScale(Actor), 1.0f);
	TestEqual(TEXT("Eggs of a new player take the normal time"), UPangeaStatLibrary::GetBreedingTimeScale(Actor), 1.0f);

	AbilitySystem->SetNumericAttributeBase(Attributes->TamingAttribute(), 10.0f);
	TestEqual(TEXT("Taming makes the round easier"), UPangeaStatLibrary::GetTamingEase(Actor, nullptr), 1.0f + 10.0f * Settings->TamingEasePerPoint);

	AbilitySystem->SetNumericAttributeBase(Attributes->TamingAttribute(), 100000.0f);
	TestEqual(TEXT("Taming has an upper limit"), UPangeaStatLibrary::GetTamingEase(Actor, nullptr), Settings->LargestTamingEase);

	AbilitySystem->SetNumericAttributeBase(Attributes->StealthAttribute(), 100000.0f);
	TestEqual(TEXT("Nobody becomes invisible"), UPangeaStatLibrary::GetNoticeScale(Actor), Settings->SlowestNotice);

	AbilitySystem->SetNumericAttributeBase(Attributes->TrackingAttribute(), 2.0f * Settings->TrackingPointsPerLevel);
	TestEqual(TEXT("Tracking points become levels"), UPangeaStatLibrary::GetTrackingLevels(Actor), 2);

	World->DestroyWorld(false);
	return true;
}

#endif
