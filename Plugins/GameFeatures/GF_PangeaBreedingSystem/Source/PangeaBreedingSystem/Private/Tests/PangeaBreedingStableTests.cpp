#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"

#include "Actors/PangeaBreedingStableActor.h"
#include "Components/PangeaBreedableComponent.h"
#include "Components/PangeaBreedingStableComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaBreedingStableFenceTest, "Pangea.Breeding.Stable.FenceFollowsTheSize", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaBreedingStableFenceTest::RunTest(const FString& Parameters)
{
	UWorld* const World = UWorld::CreateWorld(EWorldType::Game, false);
	if (!TestNotNull(TEXT("Test world"), World))
	{
		return false;
	}

	ON_SCOPE_EXIT
	{
		World->DestroyWorld(false);
	};

	const FVector StableLocation(1000.0, -500.0, 200.0);

	// The stable keeps its old fence where it finds no ground, so it needs a floor.
	AStaticMeshActor* const Floor = World->SpawnActor<AStaticMeshActor>(StableLocation - FVector(0.0, 0.0, 150.0), FRotator::ZeroRotator);
	Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Floor->GetStaticMeshComponent()->SetCollisionObjectType(ECC_WorldStatic);
	Floor->SetActorScale3D(FVector(100.0, 100.0, 1.0));

	APangeaBreedingStableActor* const Stable = World->SpawnActor<APangeaBreedingStableActor>(StableLocation, FRotator(0.0, 30.0, 0.0));
	if (!TestNotNull(TEXT("Stable"), Stable))
	{
		return false;
	}

	for (const UInstancedStaticMeshComponent* const Part : { Stable->Posts.Get(), Stable->Rails.Get(), Stable->GatePosts.Get() })
	{
		TestTrue(TEXT("A creature with a large step height cannot step on the fence"), Part->CanCharacterStepUpOn == ECB_No);
		TestTrue(TEXT("The top of the fence is no floor"), Part->GetWalkableSlopeOverride().GetWalkableSlopeBehavior() == WalkableSlope_Unwalkable);
	}

	for (const FVector2D& Size : { FVector2D(1000.0, 1000.0), FVector2D(1750.0, 2250.0), FVector2D(5000.0, 2000.0) })
	{
		for (const float GatePosition : { 0.0f, 0.4f, 0.95f })
		{
			Stable->StableSize = Size;
			Stable->GatePosition = GatePosition;
			Stable->RebuildFence();

			TestTrue(TEXT("The zone has the size of the stable"), FVector2D(Stable->BreedingZone->GetUnscaledBoxExtent()).Equals(0.5 * Size, 0.1));

			const double Straight = 2.0 * (Size.X + Size.Y);
			TestTrue(TEXT("The corners are round, not looped"),
				Stable->FencePath->GetSplineLength() < Straight && Stable->FencePath->GetSplineLength() > Straight - 8.0 * Stable->CornerRadius);

			const FVector GateLocation = Stable->GateBeam->GetComponentLocation();
			TestTrue(TEXT("The gate opens outwards"), FVector::DotProduct(Stable->GateBeam->GetForwardVector(), GateLocation - StableLocation) > 0.0);
			TestTrue(TEXT("The keeper stands outside of the gate"),
				FVector::DotProduct(Stable->GateBeam->GetForwardVector(), Stable->KeeperSpot->GetComponentLocation() - GateLocation) > 0.0);
			for (const UInstancedStaticMeshComponent* const Wing : { Stable->LeftWing.Get(), Stable->RightWing.Get() })
			{
				TestTrue(TEXT("The wing has bars"), Wing->GetInstanceCount() > 0);
				const FVector Hinge = Wing->GetComponentLocation();
				TestTrue(TEXT("A shut wing points at the middle of the gate"),
					FVector::DotProduct(Wing->GetForwardVector(), (GateLocation - Hinge).GetSafeNormal2D()) > 0.99);
			}

			TestEqual(TEXT("Two gate posts"), Stable->GatePosts->GetInstanceCount(), 2);
			TestEqual(TEXT("Every section has all its rails, and the gate has a beam"),
				Stable->Rails->GetInstanceCount(),
				(Stable->Posts->GetInstanceCount() + 1) * Stable->RailHeights.Num() + 1);

			for (int32 Index = 0; Index < Stable->Posts->GetInstanceCount(); ++Index)
			{
				FTransform Post;
				Stable->Posts->GetInstanceTransform(Index, Post, true);
				TestEqual(TEXT("Every post stands on the ground"), Post.GetLocation().Z, 100.0, 0.5);
				TestTrue(TEXT("No post stands in the gate"), FVector::Dist2D(Post.GetLocation(), GateLocation) > 0.45 * Stable->GateWidth);

				const FVector Local = Stable->GetActorTransform().InverseTransformPosition(Post.GetLocation());
				TestTrue(TEXT("No post stands outside the stable"), FMath::Abs(Local.X) <= 0.5 * Size.X + 5.0 && FMath::Abs(Local.Y) <= 0.5 * Size.Y + 5.0);
			}
		}
	}

	TestTrue(TEXT("The sign can keep itself up to date"), Stable->PrimaryActorTick.bCanEverTick && Stable->PrimaryActorTick.bStartWithTickEnabled);
	TestTrue(TEXT("A shut gate blocks creatures"),
		!Stable->IsGateOpen() && Stable->LeftWing->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics
			&& Stable->RightWing->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
	TestTrue(TEXT("The middle of the stable is in the yard"), Stable->StableLogic->IsInYard(StableLocation));
	TestFalse(TEXT("The keeper does not stand in the yard"), Stable->StableLogic->IsInYard(Stable->KeeperSpot->GetComponentLocation()));

	AActor* const Stray = World->SpawnActor<AActor>();
	UPangeaBreedableComponent* const Breedable = NewObject<UPangeaBreedableComponent>(Stray);
	Stray->AddInstanceComponent(Breedable);
	TestFalse(TEXT("A creature that is not tame does not breed"), UPangeaBreedingStableComponent::IsReadyToBreed(Breedable));
	TestFalse(TEXT("Nor does one that does not live here"), Stable->StableLogic->CanBreedHere(Breedable));

	return !HasAnyErrors();
}
#endif
