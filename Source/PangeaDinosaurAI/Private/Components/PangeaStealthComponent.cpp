#include "Components/PangeaStealthComponent.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AIPerceptionSystem.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISenseConfig_Sight.h"

#include "ACFAIController.h"
#include "Actors/ACFCharacter.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/ACFThreatManagerComponent.h"
#include "Components/PangeaProneComponent.h"
#include "Game/ACFFunctionLibrary.h"
#include "Interfaces/ACFEntityInterface.h"
#include "Progression/PangeaStatLibrary.h"
#include "Settings/PangeaStealthSettings.h"

UPangeaStealthComponent::UPangeaStealthComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
}

APlayerController* UPangeaStealthComponent::GetPlayer() const
{
	return Cast<APlayerController>(GetOwner());
}

float UPangeaStealthComponent::GetHighestAwareness() const
{
	float Highest = 0.0f;
	for (const FWatcher& Watcher : Watchers)
	{
		const bool bHarmless = Watcher.Notice == EPangeaNotice::CalmScent || Watcher.Notice == EPangeaNotice::Shy;
		Highest = FMath::Max(Highest, bHarmless ? 0.0f : Watcher.Awareness);
	}

	return Highest;
}

float UPangeaStealthComponent::GetAwarenessRate(const FPangeaExposure& Exposure)
{
	const UPangeaStealthSettings* const Settings = GetDefault<UPangeaStealthSettings>();

	float Rate = 0.0f;
	const float Range = FMath::Max(1.0f, Exposure.SightRadius * Settings->GetSightRangeShare(Exposure.bCrouched, Exposure.bProne));
	if (Exposure.bClearView && Exposure.Distance < Range && Exposure.Angle < Exposure.HalfFieldOfView)
	{
		Rate = Settings->GetNoticeRate(1.0f - Exposure.Distance / Range, Exposure.Speed, Exposure.bCrouched, Exposure.bProne);

		// Enemies see best in front of them.
		const FVector2f FullViewToEdge(60.0f, FMath::Max(61.0f, Exposure.HalfFieldOfView));
		Rate *= FMath::GetMappedRangeValueClamped(FullViewToEdge, FVector2f(1.0f, 0.3f), Exposure.Angle);
	}

	// Steps are heard through walls and from behind.
	return Rate + Settings->GetHearingRate(Exposure.Distance, Settings->GetStepNoise(Exposure.Speed, Exposure.bCrouched, Exposure.bProne));
}

void UPangeaStealthComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* const ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdateHero();
	if (!Hero.IsValid() || !Hero->IsAlive() || !GetOwner()->HasAuthority())
	{
		Watchers.Reset();
		return;
	}

	for (AACFAIController* const Controller : TActorRange<AACFAIController>(GetWorld()))
	{
		const bool bKnown = Watchers.ContainsByPredicate([Controller](const FWatcher& Watcher) { return Watcher.Controller == Controller; });
		if (!bKnown && IsEnemy(*Controller))
		{
			Watchers.AddDefaulted_GetRef().Controller = Controller;
		}
	}

	for (FWatcher& Watcher : Watchers)
	{
		UpdateWatcher(Watcher, DeltaTime);
	}

	Watchers.RemoveAll([this](const FWatcher& Watcher)
	{
		const float ReportTimeout = 1.5f;
		return !Watcher.Controller.IsValid() || (Watcher.bReports ? Watcher.SecondsSinceReport > ReportTimeout : !IsEnemy(*Watcher.Controller));
	});
}

void UPangeaStealthComponent::UpdateHero()
{
	const APlayerController* const Player = GetPlayer();
	AACFCharacter* const Pawn = Player != nullptr ? Cast<AACFCharacter>(Player->GetPawn()) : nullptr;
	if (Pawn != nullptr && !Pawn->IsA<APDDinosaurBase>())
	{
		Hero = Pawn;
	}

	UAIPerceptionSystem* const Perception = UAIPerceptionSystem::GetCurrent(GetWorld());
	if (Hero.IsValid() && Perception != nullptr)
	{
		// Repeated on purpose: the character registers itself again after a load or a respawn. Costs one map lookup.
		Perception->UnregisterSource(*Hero, UAISense_Sight::StaticClass());
	}
}

void UPangeaStealthComponent::ReportAwareness(AACFAIController& Controller, const float Awareness, const bool bAlert, const EPangeaNotice Notice)
{
	FWatcher* const Known = Watchers.FindByPredicate([&Controller](const FWatcher& Watcher) { return Watcher.Controller == &Controller; });
	FWatcher& Watcher = Known != nullptr ? *Known : Watchers.AddDefaulted_GetRef();
	Watcher.Controller = &Controller;
	Watcher.bReports = true;
	Watcher.SecondsSinceReport = 0.0f;
	Watcher.Notice = Notice;
	Watcher.Awareness = Awareness;
	Watcher.SecondsAlert = bAlert ? FMath::Max(0.0f, Watcher.SecondsAlert) : -1.0f;
}

bool UPangeaStealthComponent::IsEnemy(const AACFAIController& Controller) const
{
	const AACFCharacter* const Body = Cast<AACFCharacter>(Controller.GetPawn());
	if (Body == nullptr || !Body->IsAlive() || !Hero.IsValid())
	{
		return false;
	}

	// ACF offers no getter for this one.
	static const FBoolProperty* const Aggressive = FindFProperty<FBoolProperty>(AACFAIController::StaticClass(), TEXT("bIsAggressive"));
	if (Aggressive != nullptr && !Aggressive->GetPropertyValue_InContainer(&Controller) && !Controller.GetThreatManager()->IsThreatening(Hero.Get()))
	{
		return false;
	}

	return UACFFunctionLibrary::AreEnemyTeams(
		GetWorld(), IACFEntityInterface::Execute_GetEntityCombatTeam(Body), IACFEntityInterface::Execute_GetEntityCombatTeam(Hero.Get()));
}

FPangeaExposure UPangeaStealthComponent::GetExposure(const AACFAIController& Controller) const
{
	const APawn* const Body = Controller.GetPawn();
	FVector Eyes;
	FRotator View;
	Body->GetActorEyesViewPoint(Eyes, View);

	FPangeaExposure Exposure;
	const FVector ToHero = Hero->GetActorLocation() - Body->GetActorLocation();
	Exposure.Distance = ToHero.Size();
	Exposure.Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Body->GetActorForwardVector() | ToHero.GetSafeNormal(), -1.0, 1.0)));

	const UAIPerceptionComponent* const Senses = Controller.FindComponentByClass<UAIPerceptionComponent>();
	if (const UAISenseConfig_Sight* const Sight = Senses != nullptr ? Senses->GetSenseConfig<UAISenseConfig_Sight>() : nullptr)
	{
		Exposure.SightRadius = Sight->SightRadius;
		Exposure.HalfFieldOfView = Sight->PeripheralVisionAngleDegrees;
	}

	// A rider moves with the mount and is as loud and visible as it is.
	const AActor* const Carrier = Hero->GetAttachParentActor();
	Exposure.Speed = (Carrier != nullptr ? Carrier : Hero.Get())->GetVelocity().Size();
	Exposure.bCrouched = Carrier == nullptr && Hero->IsCrouched();
	const UPangeaProneComponent* const Prone = GetOwner()->FindComponentByClass<UPangeaProneComponent>();
	Exposure.bProne = Prone != nullptr && Prone->IsProne();

	if (Exposure.Distance < Exposure.SightRadius && Exposure.Angle < Exposure.HalfFieldOfView)
	{
		FCollisionQueryParams Query(SCENE_QUERY_STAT(PangeaStealthSight), true, Body);
		Query.AddIgnoredActor(Hero.Get());
		Query.AddIgnoredActor(Carrier);
		const FVector Head = Hero->GetActorLocation() + FVector(0.0, 0.0, 0.8 * Hero->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		Exposure.bClearView = !GetWorld()->LineTraceTestByChannel(Eyes, Head, ECC_Visibility, Query);
	}

	return Exposure;
}

void UPangeaStealthComponent::UpdateWatcher(FWatcher& Watcher, const float DeltaTime)
{
	AACFAIController* const Controller = Watcher.Controller.Get();
	if (Controller == nullptr || Controller->GetPawn() == nullptr)
	{
		return;
	}

	if (Watcher.bReports)
	{
		Watcher.SecondsSinceReport += DeltaTime;
		Watcher.SecondsAlert += Watcher.SecondsAlert >= 0.0f ? DeltaTime : 0.0f;
		return;
	}

	const UACFThreatManagerComponent* const Threats = Controller->GetThreatManager();
	if (Threats->IsThreatening(Hero.Get()))
	{
		// It fights the player, however that began.
		Watcher.Awareness = 1.0f;
		Watcher.SecondsAlert = FMath::Max(0.0f, Watcher.SecondsAlert + DeltaTime);
		return;
	}

	if (Watcher.SecondsAlert >= 0.0f)
	{
		// The enemy has given up. It stays suspicious, but has to find the player again.
		Watcher.Awareness = GetDefault<UPangeaStealthSettings>()->SuspicionAfterFight;
		Watcher.SecondsAlert = -1.0f;
	}

	const float Rate = GetAwarenessRate(GetExposure(*Controller)) * UPangeaStatLibrary::GetNoticeScale(Hero.Get());
	if (Rate > 0.0f)
	{
		Watcher.SecondsUnseen = 0.0f;
		Watcher.Awareness = FMath::Min(1.0f, Watcher.Awareness + Rate * DeltaTime);
	}
	else
	{
		Watcher.SecondsUnseen += DeltaTime;
		if (Watcher.SecondsUnseen > GetDefault<UPangeaStealthSettings>()->SecondsBeforeForgetting)
		{
			Watcher.Awareness = FMath::Max(0.0f, Watcher.Awareness - DeltaTime / SecondsToForget);
		}
	}

	UAIPerceptionComponent* const Senses = Controller->FindComponentByClass<UAIPerceptionComponent>();
	if (Rate > 0.0f && Watcher.Awareness >= 1.0f && Senses != nullptr)
	{
		// The event ACF would have got from the engine's sight sense; ACF decides about team, home area and group itself.
		const float Strength = 1.0f;
		const FAIStimulus Sighting(*GetDefault<UAISense_Sight>(), Strength, Hero->GetActorLocation(), Controller->GetPawn()->GetPawnViewLocation());
		Senses->OnTargetPerceptionUpdated.Broadcast(Hero.Get(), Sighting);
	}
}
