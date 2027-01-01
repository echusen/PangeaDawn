// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#include "Actors/PangeaBreedingStableActor.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "TimerManager.h"

#include "Actors/ACFCharacter.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/PangeaBreedingStableComponent.h"

// Sets default values
APangeaBreedingStableActor::APangeaBreedingStableActor()
{
	// The Blueprint keeps the sign up to date in its tick, so the gate has timers of its own.
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	BreedingZone = CreateDefaultSubobject<UBoxComponent>(TEXT("BreedingZone"));
	BreedingZone->SetupAttachment(Root);

	BreedingZone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BreedingZone->SetCollisionResponseToAllChannels(ECR_Ignore);
	BreedingZone->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	BreedingZone->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	BreedingZone->SetGenerateOverlapEvents(true);

	FencePath = CreateDefaultSubobject<USplineComponent>(TEXT("FencePath"));
	FencePath->SetupAttachment(Root);
	FencePath->SetClosedLoop(true);

	Posts = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Posts"));
	Rails = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Rails"));
	GatePosts = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("GatePosts"));
	LeftWing = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("LeftWing"));
	RightWing = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("RightWing"));
	for (UInstancedStaticMeshComponent* const Part : { Posts.Get(), Rails.Get(), GatePosts.Get(), LeftWing.Get(), RightWing.Get() })
	{
		Part->SetupAttachment(Root);
		Part->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		// The camera would jump forward each time a post or a rail passes behind the player.
		Part->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
		// Large creatures climb steps of more than two metres and would walk over the fence.
		Part->CanCharacterStepUpOn = ECB_No;
		Part->SetWalkableSlopeOverride(FWalkableSlopeOverride(WalkableSlope_Unwalkable, 0.0f));
		// ACF outlines the whole actor that the player can use, with a material that instances cannot show. Only the things at KeeperSpot need it.
		Part->SetOverlayMaterialMaxDrawDistance(1.0f);
	}

	// Creatures plan their way through the shut gate. It opens for those that may pass.
	LeftWing->SetCanEverAffectNavigation(false);
	RightWing->SetCanEverAffectNavigation(false);

	GateBeam = CreateDefaultSubobject<USceneComponent>(TEXT("GateBeam"));
	GateBeam->SetupAttachment(Root);

	KeeperSpot = CreateDefaultSubobject<USceneComponent>(TEXT("KeeperSpot"));
	KeeperSpot->SetupAttachment(Root);

	InteractionVolume = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionVolume"));
	InteractionVolume->SetupAttachment(KeeperSpot);
	InteractionVolume->InitSphereRadius(250.0f);
	InteractionVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	// GameTraceChannel16 is the project's "Interactable" object channel, which the player's interaction sphere overlaps.
	InteractionVolume->SetCollisionObjectType(ECC_GameTraceChannel16);
	InteractionVolume->SetCollisionResponseToAllChannels(ECR_Overlap);
	InteractionVolume->SetGenerateOverlapEvents(true);

	Nest = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Nest"));
	Nest->SetupAttachment(Root);
	Nest->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Nest->SetCanEverAffectNavigation(false);
	Nest->SetOverlayMaterialMaxDrawDistance(1.0f);

	// Keeps the old name: the Blueprint and the placed actor store their component data under it.
	StableLogic = CreateDefaultSubobject<UPangeaBreedingStableComponent>(TEXT("Pangea Breeding Farm Component"));
}

void APangeaBreedingStableActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	StableLogic->BreedingZone = BreedingZone;

	// A placed stable brings its finished fence along. In the game only a stable that was spawned there has to build one.
	const UWorld* const World = GetWorld();
	if (World != nullptr && (!World->IsGameWorld() || GatePosts->GetInstanceCount() == 0))
	{
		RebuildFence();
	}

	BuildGate();
}

void APangeaBreedingStableActor::BeginPlay()
{
	Super::BeginPlay();

	// A stable that was placed in the level does not run its construction again.
	BuildGate();

	const float GateSeconds = 0.2f;
	GetWorldTimerManager().SetTimer(GateTimer, this, &APangeaBreedingStableActor::UpdateGate, GateSeconds, true);
}

void APangeaBreedingStableActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(GateTimer);
	GetWorldTimerManager().ClearTimer(SwingTimer);
	Super::EndPlay(EndPlayReason);
}

void APangeaBreedingStableActor::SwingGate()
{
	const float Step = SwingStepSeconds / FMath::Max(0.1f, GateSwingSeconds);
	GateSwing = FMath::Clamp(GateSwing + (bGateOpening ? Step : -Step), 0.0f, 1.0f);
	if (GateSwing <= 0.0f && IsDoorwayBlocked())
	{
		// Someone stepped in at the last moment.
		bGateOpening = true;
		GateSwing = UE_KINDA_SMALL_NUMBER;
	}

	PlaceWings();
	if (bGateOpening ? GateSwing >= 1.0f : GateSwing <= 0.0f)
	{
		GetWorldTimerManager().ClearTimer(SwingTimer);
	}
}

void APangeaBreedingStableActor::UpdateGate()
{
	bool bShouldOpen = GateSwing > 0.0f && IsDoorwayBlocked();
	for (TActorIterator<APawn> Pawn(GetWorld()); Pawn && !bShouldOpen; ++Pawn)
	{
		bShouldOpen = OpensGate(**Pawn);
	}

	if (bShouldOpen != bGateOpening)
	{
		bGateOpening = bShouldOpen;
		PlaceWings();
		GetWorldTimerManager().SetTimer(SwingTimer, this, &APangeaBreedingStableActor::SwingGate, SwingStepSeconds, true);
	}
}

FVector APangeaBreedingStableActor::ToGate(const FVector& Location) const
{
	return GateBeam->GetComponentTransform().InverseTransformPositionNoScale(Location);
}

bool APangeaBreedingStableActor::OpensGate(const APawn& Pawn) const
{
	const FVector Place = ToGate(Pawn.GetActorLocation());
	const float BesideGate = 50.0f;
	if (FMath::Abs(Place.X) > GateOpenDistance || FMath::Abs(Place.Y) > 0.5f * GateWidth + BesideGate)
	{
		return false;
	}

	if (Pawn.IsPlayerControlled())
	{
		return true;
	}

	const float StandingSpeed = 20.0f;
	const APDDinosaurBase* const Creature = Cast<APDDinosaurBase>(&Pawn);
	if (Creature == nullptr || !Creature->IsAlive() || Creature->GetVelocity().SizeSquared2D() < FMath::Square(StandingSpeed))
	{
		return false;
	}

	const bool bInYard = StableLogic->IsInYard(Creature->GetActorLocation());
	if (!Creature->IsTamed())
	{
		return bInYard; // One that slipped in may leave again.
	}

	// A walk through the yard or a fight at the fence is no reason to open.
	return !Creature->IsFighting() && !(Creature->IsAtStable() && bInYard);
}

bool APangeaBreedingStableActor::IsDoorwayBlocked() const
{
	const float Room = 40.0f;
	for (const ACharacter* const Character : TActorRange<ACharacter>(GetWorld()))
	{
		const FVector Place = ToGate(Character->GetActorLocation());
		const float Radius = Character->GetSimpleCollisionRadius();
		if (Character->GetActorEnableCollision() && FMath::Abs(Place.X) < Radius + Room && FMath::Abs(Place.Y) < 0.5f * GateWidth + Radius)
		{
			const AACFCharacter* const Fighter = Cast<AACFCharacter>(Character);
			if (Fighter == nullptr || Fighter->IsAlive())
			{
				return true;
			}
		}
	}

	return false;
}

void APangeaBreedingStableActor::BuildGate()
{
	FTransform PostA;
	FTransform PostB;
	if (!GatePosts->GetInstanceTransform(0, PostA, true) || !GatePosts->GetInstanceTransform(1, PostB, true))
	{
		return;
	}

	// Each wing is built along X from its hinge, reaches almost to the middle and has the height of the fence.
	const double PostGap = 28.0;
	const double MiddleGap = 22.0;
	const double Reach = 0.5 * FVector::Dist2D(PostA.GetLocation(), PostB.GetLocation()) - MiddleGap;
	const double Bottom = 40.0;
	const double Top = FMath::Max(100.0, (RailHeights.IsEmpty() ? 0.0 : FMath::Max(RailHeights)) + 20.0);
	const double Middle = 0.5 * (Bottom + Top);
	const float Thickness = 0.85f;
	const TArray<FTransform> Bars = {
		MakeRail(FVector(PostGap, 0.0, Bottom), FVector(Reach, 0.0, Bottom), Thickness),
		MakeRail(FVector(PostGap, 0.0, Middle), FVector(Reach, 0.0, Middle), Thickness),
		MakeRail(FVector(PostGap, 0.0, Top), FVector(Reach, 0.0, Top), Thickness),
		MakeRail(FVector(PostGap, 0.0, Bottom), FVector(PostGap, 0.0, Top), Thickness),
		MakeRail(FVector(Reach, 0.0, Bottom), FVector(Reach, 0.0, Top), Thickness),
		MakeRail(FVector(PostGap, 0.0, Bottom), FVector(Reach, 0.0, Top), Thickness),
	};

	for (UInstancedStaticMeshComponent* const Wing : { LeftWing.Get(), RightWing.Get() })
	{
		Wing->SetStaticMesh(Rails->GetStaticMesh());
		Wing->ClearInstances();
		Wing->AddInstances(Bars, false);
	}

	PlaceWings();
}

void APangeaBreedingStableActor::PlaceWings()
{
	FTransform PostA;
	FTransform PostB;
	if (!GatePosts->GetInstanceTransform(0, PostA, true) || !GatePosts->GetInstanceTransform(1, PostB, true))
	{
		return;
	}

	const FVector A = PostA.GetLocation();
	const FVector B = PostB.GetLocation();
	const double Ground = FMath::Max(A.Z, B.Z);
	const FVector Along = (B - A).GetSafeNormal2D();
	const double WidestAngle = 95.0;
	const double Angle = WidestAngle * FMath::SmoothStep(0.0f, 1.0f, GateSwing);

	// The sign turns both wings into the yard.
	const double Inwards = FVector::CrossProduct(Along, -GateBeam->GetForwardVector()).Z > 0.0 ? 1.0 : -1.0;
	LeftWing->SetWorldLocationAndRotation(FVector(A.X, A.Y, Ground), FRotator(0.0, Along.Rotation().Yaw + Inwards * Angle, 0.0));
	RightWing->SetWorldLocationAndRotation(FVector(B.X, B.Y, Ground), FRotator(0.0, (-Along).Rotation().Yaw - Inwards * Angle, 0.0));

	// Moving wings would push whoever walks through.
	const ECollisionEnabled::Type Collision = IsGateOpen() ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics;
	LeftWing->SetCollisionEnabled(Collision);
	RightWing->SetCollisionEnabled(Collision);
}

#if WITH_EDITOR
void APangeaBreedingStableActor::EditorApplyScale(
	const FVector& DeltaScale, const FVector* PivotLocation, const bool bAltDown, const bool bShiftDown, const bool bCtrlDown)
{
	const double SmallestSize = 800.0;
	StableSize.X = FMath::Max(SmallestSize, StableSize.X * (1.0 + DeltaScale.X));
	StableSize.Y = FMath::Max(SmallestSize, StableSize.Y * (1.0 + DeltaScale.Y));
}
#endif

void APangeaBreedingStableActor::UpdateFencePath()
{
	const FVector2D Half = 0.5 * StableSize;
	const double Radius = FMath::Clamp<double>(CornerRadius, 1.0, FMath::Min(Half.X, Half.Y) - 1.0);

	// Length of the tangent that makes a cubic curve follow a quarter of a circle.
	const double ArcTangent = 1.6568 * Radius;

	// The first point is the middle of a side. A corner is two points: where the arc starts and where it ends.
	TArray<FVector> Points = { FVector(Half.X, 0.0, 0.0) };
	TArray<FVector> Directions = { FVector::YAxisVector };
	const FVector2D Corners[] = { FVector2D(1.0, 1.0), FVector2D(-1.0, 1.0), FVector2D(-1.0, -1.0), FVector2D(1.0, -1.0) };
	for (const FVector2D& Corner : Corners)
	{
		const FVector Tip(Half * Corner, 0.0);
		const FVector DirectionIn = Directions.Last();
		const FVector DirectionOut = FVector::CrossProduct(FVector::ZAxisVector, DirectionIn);
		Points.Add(Tip - DirectionIn * Radius);
		Directions.Add(DirectionIn);
		Points.Add(Tip + DirectionOut * Radius);
		Directions.Add(DirectionOut);
	}

	FencePath->SetSplinePoints(Points, ESplineCoordinateSpace::Local, false);
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		// Odd points start an arc; every other point starts a straight side.
		const int32 Next = (Index + 1) % Points.Num();
		const int32 Previous = (Index + Points.Num() - 1) % Points.Num();
		const double Leave = Index % 2 == 1 ? ArcTangent : FVector::Dist(Points[Index], Points[Next]);
		const double Arrive = Index % 2 == 0 && Index > 0 ? ArcTangent : FVector::Dist(Points[Previous], Points[Index]);
		FencePath->SetTangentsAtSplinePoint(Index, Directions[Index] * Arrive, Directions[Index] * Leave, ESplineCoordinateSpace::Local, false);
	}
	FencePath->UpdateSpline();
}

bool APangeaBreedingStableActor::FindGround(const FVector& Location, FVector& OutGround) const
{
	const double Reach = 2000.0;
	const FVector Up(0.0, 0.0, Reach);

	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(PangeaStableGround), false, this);
	// Overlaps, so that the trace goes on below the foliage it touches.
	FCollisionResponseParams Responses(ECR_Overlap);
	GetWorld()->LineTraceMultiByChannel(Hits, Location + Up, Location - Up, ECC_WorldStatic, Params, Responses);

	for (const FHitResult& Hit : Hits)
	{
		const UPrimitiveComponent* const Component = Hit.GetComponent();
		if (Component != nullptr && Component->GetCollisionObjectType() == ECC_WorldStatic && !Component->IsA<UInstancedStaticMeshComponent>()
			&& Component->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
		{
			OutGround = Hit.ImpactPoint;
			return true;
		}
	}

	return false;
}

FTransform APangeaBreedingStableActor::MakeRail(const FVector& Start, const FVector& End, const float Thickness) const
{
	const UStaticMesh* const Mesh = Rails->GetStaticMesh();
	const double MeshLength = Mesh != nullptr ? FMath::Max(1.0, Mesh->GetBoundingBox().GetSize().X) : 100.0;
	const double Overlap = 30.0;
	const double Length = FVector::Dist(Start, End) + Overlap;

	return FTransform((End - Start).Rotation(), 0.5 * (Start + End), FVector(Length / MeshLength, Thickness, Thickness));
}

void APangeaBreedingStableActor::RebuildFence()
{
	const float ZoneHalfHeight = 500.0f;
	BreedingZone->SetBoxExtent(FVector(0.5 * StableSize, ZoneHalfHeight));

	if (GetWorld() == nullptr)
	{
		return;
	}

	UpdateFencePath();

	const float PathLength = FencePath->GetSplineLength();
	const float Opening = FMath::Min(GateWidth, 0.5f * PathLength);
	const float FenceLength = PathLength - Opening;
	const int32 SectionCount = FMath::Max(1, FMath::RoundToInt32(FenceLength / FMath::Max(1.0f, PostSpacing)));
	const float FirstPost = GatePosition * PathLength + 0.5f * Opening;

	TArray<FVector> Feet;
	Feet.Reserve(SectionCount + 1);
	for (int32 Index = 0; Index <= SectionCount; ++Index)
	{
		const float Distance = FMath::Fmod(FirstPost + FenceLength * Index / SectionCount, PathLength);
		const FVector Place = FencePath->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
		FVector Ground = Place;
		if (!FindGround(Place, Ground) && GatePosts->GetInstanceCount() > 0)
		{
			// The ground below a loaded stable may still be missing. Its saved fence is right, so keep that one.
			return;
		}

		Feet.Add(Ground);
	}

	TArray<FTransform> PostTransforms;
	TArray<FTransform> RailTransforms;
	for (int32 Index = 0; Index <= SectionCount; ++Index)
	{
		// Always the same for the same post, so the fence does not change its look when it is built again.
		const FRandomStream Random(Index);
		if (Index > 0 && Index < SectionCount)
		{
			const FRotator Lean(Random.FRandRange(-2.5f, 2.5f), Random.FRandRange(0.0f, 360.0f), Random.FRandRange(-2.5f, 2.5f));
			PostTransforms.Emplace(Lean, Feet[Index], FVector(1.0, 1.0, Random.FRandRange(0.94f, 1.08f)));
		}

		if (Index < SectionCount)
		{
			for (const float Height : RailHeights)
			{
				const FVector Start = Feet[Index] + FVector(0.0, 0.0, Height + Random.FRandRange(-4.0f, 4.0f));
				const FVector End = Feet[Index + 1] + FVector(0.0, 0.0, Height + Random.FRandRange(-4.0f, 4.0f));
				RailTransforms.Add(MakeRail(Start, End, 1.0f));
			}
		}
	}

	// The gate stands on the higher of its two posts, so that its beam is level.
	const FVector GateMiddle = 0.5 * (Feet[0] + Feet.Last());
	const FVector Across = (Feet[0] - Feet.Last()).GetSafeNormal2D();
	const FRotator Outward = FVector::CrossProduct(Across, FVector::ZAxisVector).Rotation();
	const FVector Beam(0.0, 0.0, FMath::Max(Feet[0].Z, Feet.Last().Z) + GateHeight);
	const FVector BeamOverhang = 50.0 * Across;
	const float BeamThickness = 2.2f;
	RailTransforms.Add(
		MakeRail(FVector(Feet.Last().X, Feet.Last().Y, Beam.Z) - BeamOverhang, FVector(Feet[0].X, Feet[0].Y, Beam.Z) + BeamOverhang, BeamThickness));

	GateBeam->SetWorldLocationAndRotation(FVector(GateMiddle.X, GateMiddle.Y, Beam.Z), Outward);

	FVector KeeperGround = Feet[0] + 130.0 * Across + 90.0 * Outward.Vector();
	FindGround(KeeperGround, KeeperGround);
	KeeperSpot->SetWorldLocationAndRotation(KeeperGround, Outward);

	FVector NestGround = GetActorLocation();
	FindGround(GetActorLocation(), NestGround);
	Nest->SetWorldLocation(NestGround);

	const bool bWorldSpace = true;
	const bool bReturnIndices = false;
	Posts->ClearInstances();
	Posts->AddInstances(PostTransforms, bReturnIndices, bWorldSpace);
	Rails->ClearInstances();
	Rails->AddInstances(RailTransforms, bReturnIndices, bWorldSpace);
	GatePosts->ClearInstances();
	GatePosts->AddInstances({ FTransform(Outward, Feet[0]), FTransform(Outward, Feet.Last()) }, bReturnIndices, bWorldSpace);
	BuildGate();
}
