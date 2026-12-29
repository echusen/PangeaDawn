#include "SearchAreas/PangeaSearchArea.h"

#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

#include "AMSMapMarkerComponent.h"
#include "AQSQuestFunctionLibrary.h"
#include "AQSQuestManagerComponent.h"
#include "AQSQuestTargetComponent.h"
#include "SearchAreas/PangeaSearchAreaSubsystem.h"

APangeaSearchArea::APangeaSearchArea()
{
	PrimaryActorTick.bCanEverTick = false;

	SearchVolume = CreateDefaultSubobject<USphereComponent>(TEXT("SearchVolume"));
	SearchVolume->InitSphereRadius(600.0f);
	SearchVolume->SetCollisionProfileName(TEXT("Trigger"));
	SetRootComponent(SearchVolume);

	QuestTarget = CreateDefaultSubobject<UAQSQuestTargetComponent>(TEXT("QuestTarget"));

	QuestMarker = CreateDefaultSubobject<UAMSMapMarkerComponent>(TEXT("QuestMarker"));
	QuestMarker->SetupAttachment(SearchVolume);
}

FGameplayTag APangeaSearchArea::GetSearchGroup() const
{
	return SearchGroup;
}

bool APangeaSearchArea::IsSearched() const
{
	return bSearched;
}

void APangeaSearchArea::MarkSearched()
{
	if (bSearched)
	{
		return;
	}

	bSearched = true;
	UnregisterQuestTarget();
	OnSearched.Broadcast(this);

	if (UPangeaSearchAreaSubsystem* const Subsystem = UWorld::GetSubsystem<UPangeaSearchAreaSubsystem>(GetWorld()))
	{
		Subsystem->NotifyAreaSearched(*this);
	}
}

bool APangeaSearchArea::IsPreferredArea() const
{
	return bPreferredArea;
}

bool APangeaSearchArea::IsExcluded() const
{
	return bExcluded;
}

void APangeaSearchArea::Exclude()
{
	if (bExcluded || bSearched)
	{
		return;
	}

	bExcluded = true;
	UnregisterQuestTarget();
}

void APangeaSearchArea::SearchIfPlayerInside()
{
	TArray<AActor*> OverlappingPawns;
	SearchVolume->GetOverlappingActors(OverlappingPawns, APawn::StaticClass());

	for (const AActor* const Pawn : OverlappingPawns)
	{
		if (CanBeSearchedBy(Pawn))
		{
			MarkSearched();
			return;
		}
	}
}

void APangeaSearchArea::OnLoaded_Implementation()
{
	if (bSearched || bExcluded)
	{
		UnregisterQuestTarget();
	}
}

void APangeaSearchArea::BeginPlay()
{
	Super::BeginPlay();

	SearchVolume->OnComponentBeginOverlap.AddUniqueDynamic(this, &APangeaSearchArea::HandleBeginOverlap);

	if (UPangeaSearchAreaSubsystem* const Subsystem = UWorld::GetSubsystem<UPangeaSearchAreaSubsystem>(GetWorld()))
	{
		Subsystem->RegisterArea(*this);
	}
}

void APangeaSearchArea::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UPangeaSearchAreaSubsystem* const Subsystem = UWorld::GetSubsystem<UPangeaSearchAreaSubsystem>(GetWorld()))
	{
		Subsystem->UnregisterArea(*this);
	}

	Super::EndPlay(EndPlayReason);
}

void APangeaSearchArea::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComponent,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (CanBeSearchedBy(OtherActor))
	{
		MarkSearched();
	}
}

bool APangeaSearchArea::CanBeSearchedBy(const AActor* Actor) const
{
	const APawn* const Pawn = Cast<APawn>(Actor);
	if (bSearched || bExcluded || !IsValid(Pawn) || !Pawn->IsPlayerControlled() || !HasAuthority())
	{
		return false;
	}

	// Only a running search spends the area; walking through it beforehand does not.
	const UPangeaSearchAreaSubsystem* const Subsystem = UWorld::GetSubsystem<UPangeaSearchAreaSubsystem>(GetWorld());
	return Subsystem != nullptr && Subsystem->IsSearchGroupActive(SearchGroup);
}

void APangeaSearchArea::UnregisterQuestTarget()
{
	// The area leaves the quest target registry, so later objectives skip it and get no marker for it. The component
	// itself stays alive: ACF's quest marker manager may still hold it for the objective that just ended.
	if (UAQSQuestManagerComponent* const QuestManager = UAQSQuestFunctionLibrary::GetQuestManager(this); QuestManager != nullptr && IsValid(QuestTarget))
	{
		QuestManager->UnregisterTarget(QuestTarget);
	}

	// The running objective still lists this area, so ACF's marker manager would pin it again on its next refresh.
	// Without a marker component it has nothing to pin; EndPlay of the component removes the current pin.
	if (IsValid(QuestMarker))
	{
		QuestMarker->DestroyComponent();
		QuestMarker = nullptr;
	}
}
