// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "AMSAreaMarker.h"
#include "AMSMapMarkerComponent.h"
#include "Components/SphereComponent.h"

// Sets default values
AAMSAreaMarker::AAMSAreaMarker()
{
    PrimaryActorTick.bCanEverTick = false;
    AreaBounds = CreateDefaultSubobject<USphereComponent>(TEXT("Area Bounds"));
    SetRootComponent(AreaBounds);
    AreaBounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    MarkerComp = CreateDefaultSubobject<UAMSMapMarkerComponent>(TEXT("Marker Comp"));
    MarkerComp->SetupAttachment(AreaBounds);
    MarkerComp->SetMarkerShape(EAMSMarkerShape::EArea);

    UpdateAreaBounds();
}

// Called when the game starts or when spawned
void AAMSAreaMarker::BeginPlay()
{
    Super::BeginPlay();
    if (bStartActive) {
        // Unlike AAMSActorMarker, this one is not a player ping: it is placed in the level
        // and it is not tracked, so it only registers itself on the map.
        SetAreaActive(true);
    }
}

void AAMSAreaMarker::SetAreaActive(bool bInActive)
{
    if (!MarkerComp) {
        return;
    }
    // The quest marker manager adds and removes the marker component directly, so the
    // subsystem is the only place that knows whether the area is on the map.
    if (MarkerComp->IsMarked() == bInActive) {
        return;
    }
    if (bInActive) {
        MarkerComp->AddMarker();
    } else {
        MarkerComp->RemoveMarker();
    }
}

bool AAMSAreaMarker::IsAreaActive() const
{
    if (!MarkerComp) {
        return false;
    }
    return MarkerComp->IsMarked();
}

void AAMSAreaMarker::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    UpdateAreaBounds();
}

#if WITH_EDITOR
void AAMSAreaMarker::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);
    UpdateAreaBounds();
}
#endif

void AAMSAreaMarker::UpdateAreaBounds()
{
    if (AreaBounds && MarkerComp) {
        // The sphere is only the radius of the area made visible in the viewport, so it has to
        // follow the value the map paints the circle with.
        AreaBounds->SetSphereRadius(MarkerComp->GetAreaRadius(), false);
    }
}
