#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/IConsoleManager.h"

#include "DevMenu/PangeaDevCheats.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPangeaDevMenuTest, "Pangea.Editor.DevMenu", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaDevMenuTest::RunTest(const FString& Parameters)
{
	// The menu reaches these by name only, so a rename compiles and breaks the button.
	const auto TestFunction = [this](const TCHAR* const ClassPath, const FString& Command)
	{
		FString Function = Command;
		Command.Split(TEXT(" "), &Function, nullptr);
		const UClass* const Class = FindObject<UClass>(nullptr, ClassPath);
		TestTrue(FString::Printf(TEXT("%s has %s"), ClassPath, *Function), Class != nullptr && Class->FindFunctionByName(*Function) != nullptr);
	};

	for (const FPangeaDevCall& DevCall : FPangeaDevCheats::GetCalls())
	{
		TestFunction(DevCall.ClassPath, DevCall.Command);
	}

	TestFunction(TEXT("/Script/PangeaSensesSystem.PangeaSensesComponent"), TEXT("Forget"));
	TestFunction(TEXT("/Script/PangeaSensesSystem.PangeaSensesComponent"), TEXT("Explain"));
	TestFunction(TEXT("/Script/PangeaSensesSystem.PangeaSensesComponent"), TEXT("Tell"));
	TestFunction(TEXT("/Script/PangeaSensesSystem.PangeaSensesComponent"), TEXT("Frighten"));
	TestFunction(TEXT("/Script/PangeaBreedingSystem.PangeaBreedableComponent"), TEXT("SetGender"));
	TestFunction(TEXT("/Script/PangeaBreedingSystem.PangeaBreedingStableComponent"), TEXT("SendToStable"));
	TestFunction(TEXT("/Script/DaySequence.DaySequenceActor"), TEXT("SetTimeOfDay"));
	TestFunction(TEXT("/Script/PangeaSensesSystem.PangeaSensesSubsystem"), TEXT("SetWind"));
	TestFunction(TEXT("/Script/PangeaSensesSystem.PangeaSensesSubsystem"), TEXT("ClearWind"));

	const UClass* const Stable = FindObject<UClass>(nullptr, TEXT("/Script/PangeaBreedingSystem.PangeaBreedingStableActor"));
	TestTrue(TEXT("The stable has a keeper spot"), Stable != nullptr && Stable->GetDefaultObject()->GetDefaultSubobjectByName(TEXT("KeeperSpot")) != nullptr);

	for (const TCHAR* const Path : FPangeaDevCheats::GetSetupAssets())
	{
		TestNotNull(Path, LoadObject<UObject>(nullptr, Path));
	}

	const UClass* const WeaponTraces = FindObject<UClass>(nullptr, TEXT("/Script/CollisionsManager.ACMCollisionManagerComponent"));
	TestTrue(TEXT("Weapon traces have a debug setting"), WeaponTraces != nullptr && WeaponTraces->FindPropertyByName(TEXT("ShowDebugInfo")) != nullptr);

	for (const FPangeaDevVariable& Variable : FPangeaDevCheats::GetVariables())
	{
		TestNotNull(Variable.Name, IConsoleManager::Get().FindConsoleVariable(Variable.Name));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
