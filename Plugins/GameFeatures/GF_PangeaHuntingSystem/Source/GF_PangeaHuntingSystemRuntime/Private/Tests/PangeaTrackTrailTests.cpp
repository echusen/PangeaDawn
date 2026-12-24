#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Engine/Engine.h"
#include "Engine/World.h"

#include "Actors/PangeaTrackTrail.h"
#include "Components/PangeaTrackEmitterComponent.h"
#include "Components/SplineComponent.h"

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
#endif
