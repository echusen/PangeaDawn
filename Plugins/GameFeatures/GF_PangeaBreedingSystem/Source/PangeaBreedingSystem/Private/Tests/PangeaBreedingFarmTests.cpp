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

#include "Actors/PangeaBreedingFarmActor.h"
#include "Components/PangeaBreedableComponent.h"
#include "Components/PangeaBreedingFarmComponent.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FPangeaBreedingFarmFenceTest, "Pangea.Breeding.Farm.FenceFollowsTheSize", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPangeaBreedingFarmFenceTest::RunTest(const FString& Parameters)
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

	const FVector FarmLocation(1000.0, -500.0, 200.0);

	// The farm keeps its old fence where it finds no ground, so it needs a floor.
	AStaticMeshActor* const Floor = World->SpawnActor<AStaticMeshActor>(FarmLocation - FVector(0.0, 0.0, 150.0), FRotator::ZeroRotator);
	Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
	Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Floor->GetStaticMeshComponent()->SetCollisionObjectType(ECC_WorldStatic);
	Floor->SetActorScale3D(FVector(100.0, 100.0, 1.0));

	APangeaBreedingFarmActor* const Farm = World->SpawnActor<APangeaBreedingFarmActor>(FarmLocation, FRotator(0.0, 30.0, 0.0));
	if (!TestNotNull(TEXT("Farm"), Farm))
	{
		return false;
	}

	for (const UInstancedStaticMeshComponent* const Part : { Farm->Posts.Get(), Farm->Rails.Get(), Farm->GatePosts.Get() })
	{
		TestTrue(TEXT("A creature with a large step height cannot step on the fence"), Part->CanCharacterStepUpOn == ECB_No);
		TestTrue(TEXT("The top of the fence is no floor"), Part->GetWalkableSlopeOverride().GetWalkableSlopeBehavior() == WalkableSlope_Unwalkable);
	}

	for (const FVector2D& Size : { FVector2D(1000.0, 1000.0), FVector2D(1750.0, 2250.0), FVector2D(5000.0, 2000.0) })
	{
		for (const float GatePosition : { 0.0f, 0.4f, 0.95f })
		{
			Farm->FarmSize = Size;
			Farm->GatePosition = GatePosition;
			Farm->RebuildFence();

			TestTrue(TEXT("The zone has the size of the farm"), FVector2D(Farm->BreedingZone->GetUnscaledBoxExtent()).Equals(0.5 * Size, 0.1));

			const double Straight = 2.0 * (Size.X + Size.Y);
			TestTrue(TEXT("The corners are round, not looped"),
				Farm->FencePath->GetSplineLength() < Straight && Farm->FencePath->GetSplineLength() > Straight - 8.0 * Farm->CornerRadius);

			const FVector GateLocation = Farm->GateBeam->GetComponentLocation();
			TestTrue(TEXT("The gate opens outwards"), FVector::DotProduct(Farm->GateBeam->GetForwardVector(), GateLocation - FarmLocation) > 0.0);
			TestTrue(TEXT("The keeper stands outside of the gate"),
				FVector::DotProduct(Farm->GateBeam->GetForwardVector(), Farm->KeeperSpot->GetComponentLocation() - GateLocation) > 0.0);
			for (const UInstancedStaticMeshComponent* const Wing : { Farm->LeftWing.Get(), Farm->RightWing.Get() })
			{
				TestTrue(TEXT("The wing has bars"), Wing->GetInstanceCount() > 0);
				const FVector Hinge = Wing->GetComponentLocation();
				TestTrue(TEXT("A shut wing points at the middle of the gate"),
					FVector::DotProduct(Wing->GetForwardVector(), (GateLocation - Hinge).GetSafeNormal2D()) > 0.99);
			}

			TestEqual(TEXT("Two gate posts"), Farm->GatePosts->GetInstanceCount(), 2);
			TestEqual(TEXT("Every section has all its rails, and the gate has a beam"),
				Farm->Rails->GetInstanceCount(),
				(Farm->Posts->GetInstanceCount() + 1) * Farm->RailHeights.Num() + 1);

			for (int32 Index = 0; Index < Farm->Posts->GetInstanceCount(); ++Index)
			{
				FTransform Post;
				Farm->Posts->GetInstanceTransform(Index, Post, true);
				TestEqual(TEXT("Every post stands on the ground"), Post.GetLocation().Z, 100.0, 0.5);
				TestTrue(TEXT("No post stands in the gate"), FVector::Dist2D(Post.GetLocation(), GateLocation) > 0.45 * Farm->GateWidth);

				const FVector Local = Farm->GetActorTransform().InverseTransformPosition(Post.GetLocation());
				TestTrue(TEXT("No post stands outside the farm"), FMath::Abs(Local.X) <= 0.5 * Size.X + 5.0 && FMath::Abs(Local.Y) <= 0.5 * Size.Y + 5.0);
			}
		}
	}

	TestTrue(TEXT("The sign can keep itself up to date"), Farm->PrimaryActorTick.bCanEverTick && Farm->PrimaryActorTick.bStartWithTickEnabled);
	TestTrue(TEXT("A shut gate blocks creatures"),
		!Farm->IsGateOpen() && Farm->LeftWing->GetCollisionEnabled() == ECollisionEnabled::QueryAndPhysics
			&& Farm->RightWing->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
	TestTrue(TEXT("The middle of the farm is in the yard"), Farm->FarmLogic->IsInYard(FarmLocation));
	TestFalse(TEXT("The keeper does not stand in the yard"), Farm->FarmLogic->IsInYard(Farm->KeeperSpot->GetComponentLocation()));

	AActor* const Stray = World->SpawnActor<AActor>();
	UPangeaBreedableComponent* const Breedable = NewObject<UPangeaBreedableComponent>(Stray);
	Stray->AddInstanceComponent(Breedable);
	TestFalse(TEXT("A creature that is not tame does not breed"), UPangeaBreedingFarmComponent::IsReadyToBreed(Breedable));
	TestFalse(TEXT("Nor does one that does not live here"), Farm->FarmLogic->CanBreedHere(Breedable));

	return !HasAnyErrors();
}
#endif
