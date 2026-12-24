#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UI/PangeaNotificationListWidget.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaNotificationReadingTimeTest, "Pangea.UI.NotificationReadingTime", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaNotificationReadingTimeTest::RunTest(const FString& Parameters)
{
	const FText Short = FText::FromString(TEXT("+2 stone"));
	const FText Long = FText::FromString(FString::ChrN(150, TEXT('a')));
	const FText Endless = FText::FromString(FString::ChrN(2000, TEXT('a')));
	TestEqual(TEXT("Short text keeps the requested time"), UPangeaNotificationListWidget::GetReadingSeconds(Short, 3.0f), 3.0f);
	TestTrue(TEXT("Long text stays longer than requested"), UPangeaNotificationListWidget::GetReadingSeconds(Long, 3.0f) > 10.0f);
	TestTrue(TEXT("No card stays forever"), UPangeaNotificationListWidget::GetReadingSeconds(Endless, 60.0f) < 15.0f);
	return true;
}

#endif
