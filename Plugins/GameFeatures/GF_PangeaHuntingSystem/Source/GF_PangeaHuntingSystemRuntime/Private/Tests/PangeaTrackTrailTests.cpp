#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Engine/Engine.h"
#include "Engine/World.h"

#include "Actors/PangeaTrackTrail.h"
#include "Components/PangeaTrackEmitterComponent.h"
#include "Components/SplineComponent.h"
#include "Settings/PangeaHuntingSettings.h"
#include "Skill/PangeaTrackingLibrary.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaTrackTrailTest, "Pangea.ACF.Hunting.AuthoredTrail", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaTrackTrailTest::RunTest(const FString& Parameters)
{
	UWorld* const World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	APangeaTrackTrail* const Trail = World->SpawnActor<APangeaTrackTrail>();
	if (TestNotNull(TEXT("Trail"), Trail))
	{
		Trail->FindComponentByClass<USplineComponent>()->SetSplinePoints({ FVector::ZeroVector, FVector(3000.0, 0.0, 0.0) }, ESplineCoordinateSpace::World);
		Trail->BuildTracks();

		const UPangeaTrackEmitterComponent* const Emitter = Trail->GetTrackEmitter();
		TestTrue(TEXT("About one footprint per 150 cm"), FMath::IsWithinInclusive(Emitter->GetTrackPoints().Num(), 20, 21));
		TestFalse(TEXT("Authored trail records no movement"), Emitter->IsTrackEmissionEnabled());
		for (const FHuntTrackPoint& TrackPoint : Emitter->GetTrackPoints())
		{
			TestEqual(TEXT("Authored footprints never expire"), TrackPoint.Lifetime, 0.0f);
		}

		TestTrue(TEXT("Proficiency keeps the tracks visible longer"), Trail->GetRevealSeconds(2) > Trail->GetRevealSeconds(0));
		TestTrue(TEXT("Without proficiency the heap must be scanned"), Trail->NeedsHeapScan());
	}

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);

	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPangeaTrailPerimeterTest, "Pangea.Hunting.TrailPerimeters", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaTrailPerimeterTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("The story starts at the first perimeter"), APangeaTrackTrail::IsActivePerimeter(0, 0, 2));
	TestFalse(TEXT("The second one waits"), APangeaTrackTrail::IsActivePerimeter(0, 1, 2));
	TestTrue(TEXT("An escape opens the second one"), APangeaTrackTrail::IsActivePerimeter(1, 1, 2));
	TestTrue(TEXT("The next escape goes back to the first"), APangeaTrackTrail::IsActivePerimeter(2, 0, 2));
	TestTrue(TEXT("A single perimeter is always active"), APangeaTrackTrail::IsActivePerimeter(5, 0, 1));
	TestTrue(TEXT("Broken values fall back to the first"), APangeaTrackTrail::IsActivePerimeter(-1, 0, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPangeaTrackingSkillTest, "Pangea.Hunting.TrackingSkill", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPangeaTrackingSkillTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("A beginner has no skill"), UPangeaTrackingLibrary::GetSkillForDeeds(0), 0);
	TestEqual(TEXT("The first deed counts"), UPangeaTrackingLibrary::GetSkillForDeeds(1), 1);
	TestEqual(TEXT("Nearly there is not there"), UPangeaTrackingLibrary::GetSkillForDeeds(8), 2);
	TestEqual(TEXT("Nine deeds make three"), UPangeaTrackingLibrary::GetSkillForDeeds(9), 3);
	TestEqual(TEXT("The skill has an end"), UPangeaTrackingLibrary::GetSkillForDeeds(MAX_int32), GetDefault<UPangeaHuntingSettings>()->MaxSkill);
	TestTrue(TEXT("The skill key exists"), UPangeaTrackingLibrary::GetSkillKey().IsValid());
	return true;
}

#endif
