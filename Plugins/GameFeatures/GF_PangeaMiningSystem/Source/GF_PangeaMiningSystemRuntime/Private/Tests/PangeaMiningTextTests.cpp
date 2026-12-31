#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "UObject/UnrealType.h"

#include "Settings/PangeaMiningSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaMiningTextPlaceholdersTest, "Pangea.ACF.Mining.Settings.TextPlaceholders", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** A mistyped placeholder shows up in the game as "{Levle}". The tooltip of each text names the ones that the code fills in. */
bool FPangeaMiningTextPlaceholdersTest::RunTest(const FString& Parameters)
{
	int32 TextCount = 0;

	for (TFieldIterator<FTextProperty> It(UPangeaMiningSettings::StaticClass(), EFieldIterationFlags::None); It; ++It)
	{
		const FText& Text = It->GetPropertyValue_InContainer(GetDefault<UPangeaMiningSettings>());
		const FString ToolTip = It->GetMetaData(TEXT("ToolTip"));
		TArray<FString> Placeholders;
		FText::GetFormatPatternParameters(Text, Placeholders);
		++TextCount;

		TestFalse(FString::Printf(TEXT("%s is filled in"), *It->GetName()), Text.IsEmpty());

		for (const FString& Placeholder : Placeholders)
		{
			TestTrue(FString::Printf(TEXT("%s: {%s} is a known placeholder"), *It->GetName(), *Placeholder),
				ToolTip.Contains(FString::Printf(TEXT("{%s}"), *Placeholder)));
		}
	}

	return TestTrue(TEXT("The settings have texts"), TextCount > 0);
}

#endif
