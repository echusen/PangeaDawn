// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved. 


#include "CCMCameraSplineComponent.h"
#include "CCMLookAtPointComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include <GameFramework/Actor.h>


AActor* UCCMCameraSplineComponent::GetSequenceLookAtPointLocation() const
{
	return GetLookAtPointLocationByName(SequenceSettings.LookAtPoint);
}

AActor* UCCMCameraSplineComponent::GetLookAtPointLocationByName(const FName& lookAtPointName) const
{
	TArray< UCCMLookAtPointComponent*> lookAtPoints;
	GetOwner()->GetComponents<UCCMLookAtPointComponent>(lookAtPoints, true);

	for (auto point : lookAtPoints) {
		if (point->GetPointName() == lookAtPointName) {
			return (AActor*)(point->GetTargetPoint());
		}
	}

	return GetOwner();
}

bool UCCMCameraSplineComponent::IsSequencePathClear() const
{
	if (!bCheckPathCollisions) {
		return true;
	}

	const UWorld* world = GetWorld();
	const float splineLength = GetSplineLength();
	if (!world || splineLength <= 0.f) {
		return true;
	}

	FCollisionQueryParams queryParams(SCENE_QUERY_STAT(CCMSequencePath), false);
	if (const AActor* owner = GetOwner()) {
		queryParams.AddIgnoredActor(owner);
	}
	if (const AActor* lookAtActor = GetSequenceLookAtPointLocation()) {
		queryParams.AddIgnoredActor(lookAtActor);
	}

	const FCollisionShape probe = FCollisionShape::MakeSphere(PathProbeRadius);
	FVector sampleStart = GetLocationAtDistanceAlongSpline(0.f, ESplineCoordinateSpace::World);

	// The camera is mounted on the first point: if that is already inside something the shot is lost before it starts
	if (world->OverlapBlockingTestByChannel(sampleStart, FQuat::Identity, PathProbeChannel, probe, queryParams)) {
		return false;
	}

	for (float distance = PathProbeStep; distance < splineLength; distance += PathProbeStep) {
		const FVector sampleEnd = GetLocationAtDistanceAlongSpline(distance, ESplineCoordinateSpace::World);
		if (world->SweepTestByChannel(sampleStart, sampleEnd, FQuat::Identity, PathProbeChannel, probe, queryParams)) {
			return false;
		}
		sampleStart = sampleEnd;
	}

	const FVector splineEnd = GetLocationAtDistanceAlongSpline(splineLength, ESplineCoordinateSpace::World);
	return !world->SweepTestByChannel(sampleStart, splineEnd, FQuat::Identity, PathProbeChannel, probe, queryParams);
}
