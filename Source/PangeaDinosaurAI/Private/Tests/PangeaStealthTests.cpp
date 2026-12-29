#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/PangeaStealthComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPangeaStealthTest, "Pangea.Stealth.AwarenessRate", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaStealthTest::RunTest(const FString& Parameters)
{
	const auto Rate = [](const TFunctionRef<void(FPangeaExposure&)> Change)
	{
		FPangeaExposure Exposure;
		Exposure.Distance = 800.0f;
		Exposure.bClearView = true;
		Change(Exposure);
		return UPangeaStealthComponent::GetAwarenessRate(Exposure);
	};

	const float Standing = Rate([](FPangeaExposure&) {});
	TestTrue(TEXT("A standing player in plain view is noticed"), Standing > 0.0f);
	TestTrue(TEXT("Closer is faster"), Rate([](FPangeaExposure& Exposure) { Exposure.Distance = 200.0f; }) > Standing);

	const float Crouched = Rate([](FPangeaExposure& Exposure) { Exposure.bCrouched = true; });
	TestTrue(TEXT("Crouching helps"), Crouched > 0.0f && Crouched < Standing);
	TestEqual(TEXT("Lying down hides at this distance"),
		Rate([](FPangeaExposure& Exposure)
		{
			Exposure.bCrouched = true;
			Exposure.bProne = true;
		}),
		0.0f);

	TestEqual(TEXT("Nobody sees through walls"), Rate([](FPangeaExposure& Exposure) { Exposure.bClearView = false; }), 0.0f);
	TestEqual(TEXT("Nobody sees behind their back"), Rate([](FPangeaExposure& Exposure) { Exposure.Angle = 170.0f; }), 0.0f);
	TestEqual(TEXT("Nobody sees beyond their sight"), Rate([](FPangeaExposure& Exposure) { Exposure.Distance = 2500.0f; }), 0.0f);

	const auto Behind = [&Rate](const float Speed, const bool bCrouched)
	{
		return Rate([Speed, bCrouched](FPangeaExposure& Exposure)
			{
				Exposure.Angle = 180.0f;
				Exposure.Distance = 300.0f;
				Exposure.Speed = Speed;
				Exposure.bCrouched = bCrouched;
			});
	};
	TestTrue(TEXT("Running is heard from behind"), Behind(600.0f, false) > 0.0f);
	TestEqual(TEXT("Sneaking is not"), Behind(250.0f, true), 0.0f);
	TestEqual(TEXT("Neither is standing still"), Behind(0.0f, false), 0.0f);

	return true;
}

#endif
