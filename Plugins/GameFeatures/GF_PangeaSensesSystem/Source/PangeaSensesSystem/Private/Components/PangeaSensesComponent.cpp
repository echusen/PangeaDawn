#include "Components/PangeaSensesComponent.h"

#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Sight.h"
#include "Perception/AISenseConfig.h"

#include "ACFAIController.h"
#include "ACFGASStatisticsComponent.h"
#include "Actors/ACFCharacter.h"
#include "Animation/PangeaHeadTurnInstance.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/ACFAIStateManagerComponent.h"
#include "Components/ACFGroupAIComponent.h"
#include "Components/ACFThreatManagerComponent.h"
#include "Components/PangeaEvidenceComponent.h"
#include "Components/PangeaProneComponent.h"
#include "Components/PangeaStealthComponent.h"
#include "AI/PangeaCreatureStates.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Definitions/PangeaSensesFragment.h"
#include "Game/ACFDamageType.h"
#include "Game/ACFFunctionLibrary.h"
#include "Interfaces/ACFEntityInterface.h"
#include "Interfaces/PDTameableInterface.h"
#include "Logic/PangeaSenseMath.h"
#include "Progression/PangeaStatLibrary.h"
#include "Senses/PangeaNoiseLibrary.h"
#include "Settings/PangeaSensesSettings.h"
#include "Settings/PangeaStealthSettings.h"
#include "Subsystems/PangeaSensesSubsystem.h"

namespace PangeaSenses
{
	static TAutoConsoleVariable<bool> CVarDebug(
		TEXT("Pangea.Senses.Debug"), false, TEXT("Shows what every wild creature believes, why, and where it thinks its targets are."), ECVF_Cheat);

	/** From here on a timid creature stops and stares, and the player sees its mark. */
	const float VisibleUnease = 0.1f;

	/** A rider is as fast, as loud and as visible as the mount. */
	const AActor& GetCarrier(const AActor& Target)
	{
		const AActor* const Carrier = Target.GetAttachParentActor();
		return Carrier != nullptr ? *Carrier : Target;
	}

	/** A creature of the stable behind its closed fence is no prey and no enemy. */
	bool IsSheltered(const AACFCharacter& Target)
	{
		const APDDinosaurBase* const Creature = Cast<APDDinosaurBase>(&Target);
		return Creature != nullptr && Creature->IsSheltered();
	}

	bool IsProne(const AACFCharacter& Target)
	{
		for (FConstPlayerControllerIterator Iterator = Target.GetWorld()->GetPlayerControllerIterator(); Iterator; ++Iterator)
		{
			const APlayerController* const Player = Iterator->Get();
			const UPangeaProneComponent* const Prone = Player != nullptr && Player->GetPawn() == &Target ? Player->FindComponentByClass<UPangeaProneComponent>() : nullptr;
			if (Prone != nullptr)
			{
				return Prone->IsProne();
			}
		}

		return false;
	}

#if ENABLE_DRAW_DEBUG
	/** Thick lines: this sense notices somebody right now. */
	float GetLineThickness(const bool bNotices)
	{
		return bNotices ? 12.0f : 4.0f;
	}

	void DrawLabel(AActor& Creature, const FVector& Location, const FString& Text, const FColor& Color)
	{
		// The creature owns its labels, because the HUD limits the number of texts for each actor.
		const float OneFrame = 0.001f;
		DrawDebugString(Creature.GetWorld(), Location - Creature.GetActorLocation(), Text, &Creature, Color, OneFrame, true);
	}

	void DrawRing(AActor& Creature, const float Radius, const FColor& Color, const bool bNotices, const TCHAR* const Label)
	{
		if (Radius <= 0.0f)
		{
			return;
		}

		const int32 Segments = 48;
		const FVector Center = Creature.GetActorLocation();
		DrawDebugCircle(Creature.GetWorld(), Center, Radius, Segments, Color, false, -1.0f, SDPG_Foreground, GetLineThickness(bNotices),
			FVector::ForwardVector, FVector::RightVector, false);
		DrawLabel(Creature, Center + Radius * FVector::ForwardVector, FString::Printf(TEXT("%s %.0f m"), Label, Radius / 100.0f), Color);
	}

	/** A slice of a circle around Middle, HalfAngle degrees to each side. */
	void DrawSlice(
		const UWorld& World, const FVector& Eyes, const FRotator& Middle, const float HalfAngle, const float Radius, const FColor& Color, const float Thickness)
	{
		const int32 Segments = 24;
		DrawDebugCircleArc(&World, Eyes, Radius, Middle.Quaternion(), FMath::DegreesToRadians(HalfAngle), Segments, Color, false, -1.0f, SDPG_Foreground, Thickness);
		for (const float Side : { -HalfAngle, HalfAngle })
		{
			const FVector Edge = Eyes + Radius * (Middle + FRotator(0.0, Side, 0.0)).Vector();
			DrawDebugLine(&World, Eyes, Edge, Color, false, -1.0f, SDPG_Foreground, Thickness);
		}
	}
#endif
} // namespace PangeaSenses

UPangeaSensesComponent::UPangeaSensesComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.1f;
}

void UPangeaSensesComponent::BeginPlay()
{
	Super::BeginPlay();

	APDDinosaurBase* const Creature = GetCreature();
	if (Creature == nullptr || !Creature->HasAuthority())
	{
		SetComponentTickEnabled(false);
		return;
	}

	Creature->OnDamageReceived.AddUniqueDynamic(this, &UPangeaSensesComponent::HandleDamageReceived);
	GetWorldSenses()->AddCreature(this);

	// Starting only what is new keeps the animation layers and montages that already run.
	if (UClass* const HeadTurn = GetDefault<UPangeaSensesSettings>()->HeadTurnAnimation.LoadSynchronous())
	{
		Creature->GetMesh()->SetOverridePostProcessAnimBP(HeadTurn, false);
		Creature->GetMesh()->InitializeAnimScriptInstance(false);
	}

	// Creatures that were loaded together must not all think in the same frame.
	SetComponentTickInterval(FMath::FRandRange(0.05f, 0.15f));
}

void UPangeaSensesComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (APDDinosaurBase* const Creature = GetCreature())
	{
		Creature->OnDamageReceived.RemoveDynamic(this, &UPangeaSensesComponent::HandleDamageReceived);
	}

	if (UPangeaSensesSubsystem* const World = GetWorldSenses())
	{
		World->RemoveCreature(this);
	}

	Super::EndPlay(EndPlayReason);
}

void UPangeaSensesComponent::TickComponent(const float FrameTime, const ELevelTick TickType, FActorComponentTickFunction* const ThisTickFunction)
{
	Super::TickComponent(FrameTime, TickType, ThisTickFunction);

	// Thinking a few times per second is enough, but a turn has to move with every frame.
	SecondsSinceThought += FrameTime;
	if (bTurning)
	{
		TurnCreature(FrameTime);
		if (SecondsSinceThought < SecondsBetweenThoughts)
		{
			return;
		}
	}

	const float DeltaTime = SecondsSinceThought;
	SecondsSinceThought = 0.0f;
	bTurning = false;
	UpdateTickInterval();
	if (!UpdateSensing())
	{
		return;
	}

	// Taming and other scenes hold the creature still. It neither notices nor forgets anything meanwhile.
	const UBrainComponent* const Brain = GetController()->GetBrainComponent();
	if (Brain == nullptr || !Brain->IsRunning() || Brain->IsPaused())
	{
		return;
	}

	SenseCharacters(DeltaTime);
	SenseEvidence(DeltaTime);

	// Listeners may tell the creature something or make it forget, so they hear about changes only after the loop.
	TArray<TPair<FPangeaBelief, EPangeaBeliefState>> Changes;
	for (FPangeaBelief& Belief : Beliefs)
	{
		const EPangeaBeliefState Previous = Belief.State;
		UpdateBelief(Belief, DeltaTime);
		if (Belief.State != Previous)
		{
			Changes.Emplace(Belief, Previous);
		}
	}

	for (const TPair<FPangeaBelief, EPangeaBeliefState>& Change : Changes)
	{
		OnBeliefChanged.Broadcast(this, Change.Key, Change.Value);
	}

	UpdateEmotions(DeltaTime);
	UpdateInstinct(DeltaTime);
	UpdateFights();
	ReportToPlayers();
	DrawDebug();

	if (UPangeaCreatureState* const State = GetCreatureState())
	{
		State->Think(*this, DeltaTime);
		bTurning = State->IsTurning();
		UpdateTickInterval();
	}
}

void UPangeaSensesComponent::TurnCreature(const float DeltaTime)
{
	UPangeaCreatureState* const State = GetCreatureState();
	const UBrainComponent* const Brain = SensingController.IsValid() ? SensingController->GetBrainComponent() : nullptr;
	bTurning = State != nullptr && SensingController->GetPawn() == GetOwner() && Brain != nullptr && Brain->IsRunning() && !Brain->IsPaused();
	if (bTurning)
	{
		// The first tick of a turn also counts the pause before it, which would show as a jump.
		State->Turn(FMath::Min(DeltaTime, GetWorld()->GetDeltaSeconds()));
		bTurning = State->IsTurning();
	}
}

UPangeaCreatureState* UPangeaSensesComponent::GetCreatureState() const
{
	return SensingController.IsValid() ? Cast<UPangeaCreatureState>(SensingController->GetStateManager()->GetCurrentAIStateObject()) : nullptr;
}

#pragma region Setup

APDDinosaurBase* UPangeaSensesComponent::GetCreature() const
{
	return Cast<APDDinosaurBase>(GetOwner());
}

AACFAIController* UPangeaSensesComponent::GetController() const
{
	return SensingController.Get();
}

UPangeaSensesSubsystem* UPangeaSensesComponent::GetWorldSenses() const
{
	return GetWorld() != nullptr ? GetWorld()->GetSubsystem<UPangeaSensesSubsystem>() : nullptr;
}

bool UPangeaSensesComponent::UpdateSensing()
{
	const APDDinosaurBase* const Creature = GetCreature();
	AACFAIController* const Controller = Cast<AACFAIController>(Creature->GetController());
	const UPangeaCreatureDefinition* const Definition = IPDDefinitionProviderInterface::Execute_GetCreatureDefinition(Creature);
	Rules = Definition != nullptr ? Definition->GetFragment<UPangeaSensesFragment>() : nullptr;

	const bool bShouldSense = Rules != nullptr && Controller != nullptr && Creature->IsAlive() && !Creature->IsTamed() && !Creature->bDomestic;
	if (!bShouldSense || Controller != SensingController)
	{
		Stop();
	}

	if (!bShouldSense)
	{
		return false;
	}

	SensingController = Controller;
	bSensing = true;
	UpdateHead();
	SetEngineSenses(false);
	if (Rules->AIStates != nullptr && Controller->GetStateManager()->GetAIStatesConfig() != Rules->AIStates)
	{
		Controller->GetStateManager()->SetAIStatesConfig(Rules->AIStates);
	}

	// Never the other way round: a spawner may have its own reason to keep its group quiet.
	if (UACFGroupAIComponent* const Group = Controller->GetGroup(); Group != nullptr && !Rules->bAttacksAsGroup)
	{
		Group->SetAlertOtherTeamMembers(false);
	}

	return true;
}

void UPangeaSensesComponent::Stop()
{
	if (!bSensing)
	{
		return;
	}

	bSensing = false;
	Beliefs.Reset();
	Emotions = FPangeaEmotions();
	Instinct = EPangeaInstinct::None;
	FocusIndex = INDEX_NONE;
	if (SensingController.IsValid())
	{
		SetEngineSenses(true);
		if (SensingController->IsPawnAlive())
		{
			SensingController->GetStateManager()->EvaluateStateSelector();
		}
	}

	SensingController.Reset();
}

void UPangeaSensesComponent::SetEngineSenses(const bool bEnabled) const
{
	UAIPerceptionComponent* const Perception = SensingController->GetPerceptionComponent();
	if (Perception == nullptr)
	{
		return;
	}

	// Repeated on purpose: the engine switches them on again whenever the component registers again.
	for (auto Config = Perception->GetSensesConfigIterator(); Config; ++Config)
	{
		const TSubclassOf<UAISense> Sense = *Config != nullptr ? (*Config)->GetSenseImplementation() : nullptr;
		if (Sense != nullptr && Perception->IsSenseEnabled(Sense) != bEnabled)
		{
			Perception->SetSenseEnabled(Sense, bEnabled);
		}
	}
}

void UPangeaSensesComponent::UpdateTickInterval()
{
	double NearestSquared = TNumericLimits<double>::Max();
	for (FConstPlayerControllerIterator Iterator = GetWorld()->GetPlayerControllerIterator(); Iterator; ++Iterator)
	{
		const APawn* const Player = Iterator->IsValid() ? (*Iterator)->GetPawn() : nullptr;
		if (Player != nullptr)
		{
			NearestSquared = FMath::Min(NearestSquared, FVector::DistSquared(Player->GetActorLocation(), GetOwner()->GetActorLocation()));
		}
	}

	const double Near = 5000.0;
	const double Far = 12000.0;
	SecondsBetweenThoughts = NearestSquared < FMath::Square(Near) ? 0.1f : (NearestSquared < FMath::Square(Far) ? 0.3f : 1.0f);
	const float Interval = bTurning ? 0.0f : SecondsBetweenThoughts;
	if (GetComponentTickInterval() != Interval)
	{
		SetComponentTickInterval(Interval);
	}
}

#pragma endregion

#pragma region Sensing

EPangeaRelation UPangeaSensesComponent::GetRelation(const AACFCharacter& Other) const
{
	if (PangeaSenses::IsSheltered(Other))
	{
		return EPangeaRelation::Neutral;
	}

	const FGameplayTag OwnTeam = IACFEntityInterface::Execute_GetEntityCombatTeam(GetOwner());
	const FGameplayTag OtherTeam = IACFEntityInterface::Execute_GetEntityCombatTeam(&Other);
	if (UACFFunctionLibrary::AreEnemyTeams(GetWorld(), OwnTeam, OtherTeam))
	{
		return IsAggressive() || IsFightingWith(Other) ? EPangeaRelation::Enemy : EPangeaRelation::Neutral;
	}

	return OwnTeam == OtherTeam ? EPangeaRelation::Friend : EPangeaRelation::Neutral;
}

bool UPangeaSensesComponent::IsAggressive() const
{
	// ACF offers no getter for this one.
	static const FBoolProperty* const Aggressive = FindFProperty<FBoolProperty>(AACFAIController::StaticClass(), TEXT("bIsAggressive"));
	return Aggressive == nullptr || Aggressive->GetPropertyValue_InContainer(GetController());
}

bool UPangeaSensesComponent::IsFightingWith(const AActor& Target) const
{
	// ACF takes a plain pointer but only looks it up.
	return GetController()->GetTarget() == &Target || GetController()->GetThreatManager()->IsThreatening(const_cast<AActor*>(&Target));
}

float UPangeaSensesComponent::GetHealthShare() const
{
	const UACFGASStatisticsComponent* const Statistics = GetCreature()->GetStatisticsComponent();
	return Statistics != nullptr ? Statistics->GetNormalizedValueForStatitstic(UACFFunctionLibrary::GetHealthTag()) : 1.0f;
}

FPangeaBelief& UPangeaSensesComponent::FindOrAddBelief(AActor& Target, const EPangeaRelation Relation)
{
	FPangeaBelief* const Known = Beliefs.FindByPredicate([&Target](const FPangeaBelief& Belief) { return Belief.Target == &Target; });
	FPangeaBelief& Belief = Known != nullptr ? *Known : Beliefs.AddDefaulted_GetRef();
	Belief.Target = &Target;
	Belief.Relation = Relation;
	return Belief;
}

void UPangeaSensesComponent::RemoveBeliefs(const TFunctionRef<bool(const FPangeaBelief&)> ShouldRemove)
{
	for (int32 Index = Beliefs.Num() - 1; Index >= 0; --Index)
	{
		if (!ShouldRemove(Beliefs[Index]))
		{
			continue;
		}

		Beliefs.RemoveAt(Index);
		if (Index == FocusIndex)
		{
			FocusIndex = INDEX_NONE;
		}
		else if (Index < FocusIndex)
		{
			--FocusIndex;
		}
	}
}

bool UPangeaSensesComponent::GetBelief(const AActor* const Target, FPangeaBelief& OutBelief) const
{
	const FPangeaBelief* const Known = Beliefs.FindByPredicate([Target](const FPangeaBelief& Belief) { return Belief.Target == Target; });
	if (Target == nullptr || Known == nullptr)
	{
		return false;
	}

	OutBelief = *Known;
	return true;
}

void UPangeaSensesComponent::SenseCharacters(const float DeltaTime)
{
	// Beliefs about someone who died, vanished or became a friend end here. Nothing else shortens the list during a step.
	RemoveBeliefs([this](const FPangeaBelief& Belief)
	{
		if (Belief.Relation == EPangeaRelation::Evidence)
		{
			return Belief.IsEmpty();
		}

		const AACFCharacter* const Target = Cast<AACFCharacter>(Belief.Target.Get());
		const bool bForgotten = Belief.State == EPangeaBeliefState::Remembered ? Belief.SecondsInState > Rules->MemorySeconds
																			   : Belief.State == EPangeaBeliefState::Unaware && Belief.IsEmpty() && !Belief.bShaken;
		return Target == nullptr || !Target->IsAlive() || bForgotten;
	});

	const double ScentReach = Rules->Nose > 0.0f ? GetWorldSenses()->GetScentReach() : 0.0;
	const bool bMindsStrangers = Rules->bTimid || Rules->ScentReaction != EPangeaScentReaction::Ignore;
	for (const TWeakObjectPtr<AACFCharacter>& Character : GetWorldSenses()->GetCharacters())
	{
		AACFCharacter* const Target = Character.Get();
		if (Target == nullptr || Target == GetOwner() || !Target->IsAlive())
		{
			continue;
		}

		if (PangeaSenses::IsSheltered(*Target))
		{
			Forget(Target); // Also ends a fight through the fence.
			continue;
		}

		const EPangeaRelation Relation = GetRelation(*Target);
		const bool bStranger = Relation == EPangeaRelation::Neutral && bMindsStrangers && GetWorldSenses()->IsHero(*Target);
		if (Relation != EPangeaRelation::Enemy && !bStranger)
		{
			RemoveBeliefs([Target](const FPangeaBelief& Belief) { return Belief.Target == Target; });
			continue;
		}

		// Farther away nobody is noticed, but an old belief still has to fade.
		const double SenseRange = 1.5 * FMath::Max(Rules->SightRange, GetDefault<UPangeaStealthSettings>()->SprintingNoise * Rules->Hearing);
		const bool bKnown = Beliefs.ContainsByPredicate([Target](const FPangeaBelief& Belief) { return Belief.Target == Target; });
		if (bKnown || FVector::DistSquared(Target->GetActorLocation(), GetOwner()->GetActorLocation()) < FMath::Square(FMath::Max(SenseRange, ScentReach)))
		{
			SenseTarget(*Target, FindOrAddBelief(*Target, Relation), DeltaTime);
		}
	}
}

void UPangeaSensesComponent::SenseTarget(AACFCharacter& Target, FPangeaBelief& Belief, const float DeltaTime)
{
	const AActor& Carrier = PangeaSenses::GetCarrier(Target);
	const AACFCharacter& Creature = *GetCreature();
	const FPangeaPlace Place = GetWorldSenses()->GetPlace(Target);
	const FVector Location = Target.GetActorLocation();
	const FVector ToTarget = Location - Creature.GetActorLocation();
	const float Distance = static_cast<float>(ToTarget.Size());
	const float Speed = static_cast<float>(Carrier.GetVelocity().Size());
	const bool bOnFoot = &Carrier == &Target;
	const bool bCrouched = bOnFoot && Target.IsCrouched();
	const bool bFighting = IsFightingWith(Target);

	// Whoever hurt the creature before is recognized sooner. In a fight it hardly notices anyone else.
	const FPangeaMemory* const Memory = FindMemory(&Target);
	const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
	const float Familiar = Memory != nullptr ? Settings->RecognitionBonus + FMath::Min(1.0f, Memory->DamageTaken) : 1.0f;
	const float Wary = 1.0f + Settings->AlertBonus * Emotions.Alertness;
	const float Distracted = GetController()->HasTarget() && !bFighting ? Settings->DistractedAttention : 1.0f;
	const float Attention = Familiar * Wary * Distracted * DeltaTime;

	const float NoticeScale = UPangeaStatLibrary::GetNoticeScale(&Target);
	const float SightRate = GetSightRate(Target, Place, Belief, DeltaTime) * NoticeScale;
	if (SightRate > 0.0f)
	{
		AddSign(Belief, EPangeaSense::Sight, SightRate * Attention, Location, 0.0f);
	}

	const float StepNoise = PangeaSenseMath::GetStepNoise(Speed, bCrouched, bOnFoot && PangeaSenses::IsProne(Target)) * Rules->Hearing * Place.HearingScale;
	if (Distance < StepNoise)
	{
		const float Muffling = SightRate <= 0.0f && IsMuffled(Location, &Carrier) ? 1.0f - Rules->WallMuffling : 1.0f;
		const float HearingRate = PangeaSenseMath::GetHearingRate(Distance, StepNoise * Muffling) * NoticeScale;
		if (HearingRate > 0.0f)
		{
			const float HearingError = 0.15f;
			AddSign(Belief, EPangeaSense::Hearing, HearingRate * Attention, Location, Distance * HearingError);
		}
	}

	FVector ScentOrigin;
	const float SmellRate = PangeaSenseMath::GetSmellRate(GetWorldSenses()->SmellAt(Target, Creature.GetActorLocation(), ScentOrigin), Rules->Nose);
	if (SmellRate > 0.0f)
	{
		// It knows where the scent came from, which is where the target was a while ago.
		const float ScentError = 80.0f;
		AddSign(Belief, EPangeaSense::Smell, SmellRate * Attention, ScentOrigin, ScentError);
	}

	float CarrierRadius;
	float CarrierHalfHeight;
	Carrier.GetSimpleCollisionCylinder(CarrierRadius, CarrierHalfHeight);
	const float VibrationRange = PangeaSenseMath::GetVibrationRange(Rules->VibrationRange, CarrierRadius);
	if (Speed > GetDefault<UPangeaSensesSettings>()->VibrationSpeed && Distance < VibrationRange)
	{
		const float VibrationRate = 0.8f;
		const float VibrationError = 0.25f;
		AddSign(Belief, EPangeaSense::Vibration, VibrationRate * (1.0f - Distance / VibrationRange) * Attention, Location, Distance * VibrationError);
	}

	// Someone it fights with cannot vanish at arm's length just by stepping behind it.
	const float Gap = Distance - CarrierRadius - Creature.GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float TouchGap = bFighting ? 350.0f : 25.0f;
	if (Gap < TouchGap)
	{
		const float TouchRate = 3.0f;
		AddSign(Belief, EPangeaSense::Touch, TouchRate * DeltaTime, Location, 0.0f);
	}

	// A provocation, the group or a quest set ACF on this target: the creature knows about it, however that happened.
	// A target it tracks already, ACF has from this component; one it lost stays lost until a sense finds it.
	const bool bNews = Belief.State != EPangeaBeliefState::Tracked && Belief.State != EPangeaBeliefState::Lost;
	if (bFighting && !Belief.bFighting && bNews)
	{
		AddSign(Belief, EPangeaSense::Told, 1.0f, Location, 0.0f);
	}

	Belief.bFighting = bFighting;
	const float Approach = static_cast<float>(-(Carrier.GetVelocity() | ToTarget.GetSafeNormal()));
	Belief.Threat = PangeaSenseMath::GetThreat(Belief, Memory != nullptr ? Memory->DamageTaken : 0.0f, Approach);
}

float UPangeaSensesComponent::GetSightRate(const AACFCharacter& Target, const FPangeaPlace& Place, FPangeaBelief& Belief, const float DeltaTime)
{
	const AActor& Carrier = PangeaSenses::GetCarrier(Target);
	FVector Eyes;
	FVector View;
	GetView(Eyes, View);
	const FVector ToTarget = Target.GetActorLocation() - Eyes;

	FPangeaSightInput Input;
	Input.Distance = static_cast<float>(ToTarget.Size());
	// Eyes that already follow someone lose them later than they would find them.
	const float FollowingRange = GetDefault<UPangeaSensesSettings>()->FollowingRange;
	Input.SightRange = Rules->SightRange * Place.SightScale * (Belief.State == EPangeaBeliefState::Tracked ? FollowingRange : 1.0f);
	Input.Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(View | ToTarget.GetSafeNormal()), -1.0f, 1.0f)));
	Input.FocalHalfAngle = Rules->FocalHalfAngle;
	Input.PeripheralHalfAngle = Rules->PeripheralHalfAngle;
	Input.Light = FMath::Lerp(Rules->SightInDarkness, 1.0f, Place.Light);
	Input.Speed = static_cast<float>(Carrier.GetVelocity().Size());
	Input.bCrouched = &Carrier == &Target && Target.IsCrouched();
	Input.bProne = &Carrier == &Target && PangeaSenses::IsProne(Target);
	Input.bExpected = Belief.IsExpected(Rules->SuspectAt);

	// Traces only when everything else lets the creature see.
	if (PangeaSenseMath::GetSightRate(Input) <= 0.0f)
	{
		const bool bInRange = Input.Distance < PangeaSenseMath::GetVisibleRange(Input);
		Belief.SightProblem = bInRange ? EPangeaLossReason::OutOfView : EPangeaLossReason::OutOfRange;
		Belief.SecondsInView = FMath::Max(0.0f, Belief.SecondsInView - DeltaTime);
		return 0.0f;
	}

	const float Share = GetVisibleShare(Target);
	Input.VisibleShare = Share >= 0.0f ? Share : Belief.LastVisibleShare;
	Belief.LastVisibleShare = Input.VisibleShare;
	if (Input.VisibleShare <= 0.0f)
	{
		// A leaf or a post in between must not start the reaction time again.
		Belief.SightProblem = EPangeaLossReason::ViewBlocked;
		Belief.SecondsInView = FMath::Max(0.0f, Belief.SecondsInView - DeltaTime);
		return 0.0f;
	}

	Belief.SecondsInView = FMath::Min(Rules->ReactionSeconds, Belief.SecondsInView + DeltaTime);
	const bool bRecognized = Belief.SecondsInView >= Rules->ReactionSeconds || Belief.State == EPangeaBeliefState::Tracked || Input.bExpected;
	return bRecognized ? PangeaSenseMath::GetSightRate(Input) : 0.0f;
}

float UPangeaSensesComponent::GetVisibleShare(const AACFCharacter& Target) const
{
	const int32 SampleCount = 5;
	if (!GetWorldSenses()->UseTraces(SampleCount + 1))
	{
		return -1.0f;
	}

	const APawn* const Body = GetController()->GetPawn();
	FVector Eyes;
	FVector View;
	GetView(Eyes, View);

	FCollisionQueryParams Query(SCENE_QUERY_STAT(PangeaSight), true, Body);
	Query.AddIgnoredActor(&Target);
	Query.AddIgnoredActor(&PangeaSenses::GetCarrier(Target));

	// A long neck reaches through walls, because only the body collides. The eyes must not see from the other side.
	const FVector BodyEyes = Body->GetPawnViewLocation();
	if (GetWorld()->LineTraceTestByChannel(BodyEyes, Eyes, ECC_Visibility, Query))
	{
		Eyes = BodyEyes;
	}

	const FVector Middle = Target.GetActorLocation();
	const float HalfHeight = Target.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Radius = Target.GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Up(0.0, 0.0, HalfHeight);
	const FVector Side = FVector::CrossProduct(FVector::UpVector, (Middle - Eyes).GetSafeNormal2D()) * 0.8 * Radius;
	const FVector Samples[SampleCount] = { Middle + 0.8 * Up, Middle + 0.35 * Up + Side, Middle + 0.35 * Up - Side, Middle, Middle - 0.6 * Up };

	int32 Visible = 0;
	for (const FVector& Sample : Samples)
	{
		Visible += GetWorld()->LineTraceTestByChannel(Eyes, Sample, ECC_Visibility, Query) ? 0 : 1;
	}

	return static_cast<float>(Visible) / SampleCount;
}

bool UPangeaSensesComponent::IsMuffled(const FVector& Source, const AActor* const Ignored) const
{
	if (!GetWorldSenses()->UseTraces(1))
	{
		return false;
	}

	FCollisionQueryParams Query(SCENE_QUERY_STAT(PangeaHearing), false, GetOwner());
	Query.AddIgnoredActor(Ignored);
	return GetWorld()->LineTraceTestByChannel(GetCreature()->GetPawnViewLocation(), Source, ECC_Visibility, Query);
}

void UPangeaSensesComponent::SenseEvidence(const float DeltaTime)
{
	if (!Rules->bHunts)
	{
		return;
	}

	const FVector Here = GetOwner()->GetActorLocation();
	const auto Notice = [this](AActor& Thing, const EPangeaSense Sense)
	{
		SeenEvidence.Add(&Thing);
		const float Interest = 0.4f;
		AddSign(FindOrAddBelief(Thing, EPangeaRelation::Evidence), Sense, Interest, Thing.GetActorLocation(), 0.0f);
	};
	FVector Eyes;
	FVector View;
	GetView(Eyes, View);
	const auto Sees = [this, Eyes, View](const AActor& Thing, const double Range)
	{
		const FVector ToThing = Thing.GetActorLocation() - Eyes;
		const double Cosine = FMath::Cos(FMath::DegreesToRadians(Rules->FocalHalfAngle));
		return ToThing.SizeSquared() < FMath::Square(Range) && (View | ToThing.GetSafeNormal()) > Cosine
			&& !IsMuffled(Thing.GetActorLocation(), &Thing);
	};

	for (const TWeakObjectPtr<UPangeaEvidenceComponent>& Evidence : GetWorldSenses()->GetEvidence())
	{
		AActor* const Thing = Evidence.IsValid() ? Evidence->GetOwner() : nullptr;
		if (Thing == nullptr || SeenEvidence.Contains(Thing))
		{
			continue;
		}

		if (Evidence->bSmells && FVector::DistSquared(Thing->GetActorLocation(), Here) < FMath::Square(Evidence->Range))
		{
			Notice(*Thing, EPangeaSense::Smell);
		}
		else if (Sees(*Thing, Evidence->Range))
		{
			Notice(*Thing, EPangeaSense::Sight);
		}
	}

	// A dead one of its own kind.
	const float BodyRange = GetDefault<UPangeaSensesSettings>()->DeadFriendRange;
	for (const TWeakObjectPtr<AACFCharacter>& Character : GetWorldSenses()->GetCharacters())
	{
		if (Character.IsValid() && !Character->IsAlive() && !SeenEvidence.Contains(Character.Get()) && GetRelation(*Character) == EPangeaRelation::Friend
			&& Sees(*Character, BodyRange * Rules->SightRange))
		{
			Notice(*Character, EPangeaSense::Sight);
			Emotions.Alertness = 1.0f;
		}
	}
}

void UPangeaSensesComponent::HearNoise(AActor* const Source, const FVector& Location, const float Range)
{
	if (!bSensing || Source == GetOwner() || Rules == nullptr || !SensingController.IsValid())
	{
		return;
	}

	const float Distance = static_cast<float>(FVector::Dist(Location, GetOwner()->GetActorLocation()));
	float HeardRange = Range * Rules->Hearing;
	if (Distance < HeardRange && IsMuffled(Location, Source))
	{
		HeardRange *= 1.0f - Rules->WallMuffling;
	}

	const AACFCharacter* const Maker = Cast<AACFCharacter>(Source);
	const EPangeaRelation Relation = Maker != nullptr ? GetRelation(*Maker) : EPangeaRelation::Evidence;
	if (Distance >= HeardRange || Relation == EPangeaRelation::Friend)
	{
		return;
	}

	const float Loudness = 0.25f + 0.4f * (1.0f - Distance / HeardRange);
	const float Error = 0.15f * Distance;
	if (Relation == EPangeaRelation::Enemy)
	{
		AddSign(FindOrAddBelief(*Source, Relation), EPangeaSense::Hearing, Loudness, Location, Error);
		return;
	}

	// The creature does not know who that was. A hunter goes to see what goes on there, a calm one only looks up.
	const double SameNoiseDistance = 800.0;
	FPangeaBelief* const Known = Beliefs.FindByPredicate([&Location, SameNoiseDistance](const FPangeaBelief& Belief)
	{
		return Belief.Relation == EPangeaRelation::Evidence && FVector::DistSquared(Belief.LastKnownLocation, Location) < FMath::Square(SameNoiseDistance);
	});
	FPangeaBelief& Noise = Known != nullptr ? *Known : Beliefs.AddDefaulted_GetRef();
	Noise.Relation = EPangeaRelation::Evidence;
	AddSign(Noise, EPangeaSense::Hearing, Loudness, Location, Error);
}

void UPangeaSensesComponent::HandleDamageReceived(const FACFDamageEvent& DamageEvent)
{
	AACFCharacter* const Dealer = Cast<AACFCharacter>(DamageEvent.DamageDealer);
	if (Dealer == nullptr || Dealer == GetOwner())
	{
		return;
	}

	UPangeaNoiseLibrary::MakeNoise(this, Dealer, GetOwner()->GetActorLocation(), GetDefault<UPangeaStealthSettings>()->FightNoise);
	if (!bSensing || !SensingController.IsValid() || Rules == nullptr || GetRelation(*Dealer) == EPangeaRelation::Friend)
	{
		return;
	}

	const UACFGASStatisticsComponent* const Statistics = GetCreature()->GetStatisticsComponent();
	const float MaxHealth = Statistics != nullptr ? Statistics->GetMaxValueForStatitstic(UACFFunctionLibrary::GetHealthTag()) : 0.0f;
	Remember(*Dealer, TEXT("HurtMe"), Dealer->GetActorLocation()).DamageTaken += MaxHealth > 0.0f ? DamageEvent.FinalDamage / MaxHealth : 0.0f;
	AddSign(FindOrAddBelief(*Dealer, GetRelation(*Dealer)), EPangeaSense::Pain, 1.0f, Dealer->GetActorLocation(), 0.0f);
}

void UPangeaSensesComponent::Tell(AActor* const Target, const FVector Location, const float Certainty)
{
	const AACFCharacter* const Character = Cast<AACFCharacter>(Target);
	if (!bSensing || !SensingController.IsValid() || Character == nullptr || Character == GetOwner())
	{
		return;
	}

	const EPangeaRelation Relation = GetRelation(*Character);
	if (Relation != EPangeaRelation::Friend)
	{
		FPangeaBelief& Belief = FindOrAddBelief(*Target, Relation);
		const float Known = Belief.SenseConfidence[static_cast<int32>(EPangeaSense::Told)];
		AddSign(Belief, EPangeaSense::Told, FMath::Max(0.0f, Certainty - Known), Location, (1.0f - Certainty) * GetDefault<UPangeaSensesSettings>()->RumorError);
	}
}

#pragma endregion

#pragma region Beliefs and memory

void UPangeaSensesComponent::AddSign(FPangeaBelief& Belief, const EPangeaSense Sense, const float Gain, const FVector& Location, const float Error) const
{
	const int32 Index = static_cast<int32>(Sense);
	float& Confidence = Belief.SenseConfidence[Index];
	Confidence = FMath::Max(Confidence, FMath::Min(PangeaSenseMath::GetSenseLimit(Sense), Confidence + Gain));
	Belief.SecondsSinceSense[Index] = 0.0f;

	if (Error <= 0.0f)
	{
		Belief.LastKnownLocation = Location;
		Belief.LastKnownVelocity = Belief.Target.IsValid() ? PangeaSenses::GetCarrier(*Belief.Target).GetVelocity() : FVector::ZeroVector;
		Belief.Uncertainty = 0.0f;
		Belief.SecondsSinceExact = 0.0f;
		Belief.SecondsSinceMoved = 0.0f;
		return;
	}

	// A guess must not blur what the eyes just saw, and it must not jump around either.
	const float SecondsBetweenGuesses = 1.5f;
	if (Belief.SecondsSinceExact > SecondsBetweenGuesses && Belief.SecondsSinceMoved > SecondsBetweenGuesses)
	{
		const FVector2D Offset = FMath::RandPointInCircle(Error);
		Belief.LastKnownLocation = Location + FVector(Offset, 0.0);
		Belief.LastKnownVelocity = FVector::ZeroVector;
		Belief.Uncertainty = Error;
		Belief.SecondsSinceMoved = 0.0f;
	}
}

void UPangeaSensesComponent::UpdateBelief(FPangeaBelief& Belief, const float DeltaTime)
{
	// The creature does not forget what it is looking for right now; the search itself ends that.
	const bool bOnItsMind = GetFocus() == &Belief && (Instinct == EPangeaInstinct::Investigate || Instinct == EPangeaInstinct::Search);
	const float EvidencePatience = GetDefault<UPangeaSensesSettings>()->EvidencePatience;
	const float ForgetSeconds = Rules->ForgetSeconds * (Belief.Relation == EPangeaRelation::Evidence ? EvidencePatience : 1.0f);

	float Strongest = 0.0f;
	for (int32 Index = 0; Index < FPangeaBelief::SenseCount; ++Index)
	{
		const EPangeaSense Sense = static_cast<EPangeaSense>(Index);
		if (!Belief.IsActive(Sense) && !bOnItsMind)
		{
			Belief.SenseConfidence[Index] = FMath::Max(0.0f, Belief.SenseConfidence[Index] - DeltaTime / ForgetSeconds);
		}

		if (Belief.SenseConfidence[Index] > Strongest)
		{
			Strongest = Belief.SenseConfidence[Index];
			Belief.StrongestSense = Sense;
		}

		Belief.SecondsSinceSense[Index] += DeltaTime;
	}

	// It knows now what smells like that, and that it is harmless.
	if (Belief.Relation == EPangeaRelation::Neutral && Belief.State == EPangeaBeliefState::Tracked && !Belief.IsOnlySmelled())
	{
		Belief.bScentSettled = true;
	}

	if (Belief.SecondsSinceSense[static_cast<int32>(EPangeaSense::Smell)] > GetDefault<UPangeaSensesSettings>()->UnknownScentSeconds)
	{
		Belief.bScentSettled = false;
	}

	Belief.Confidence = PangeaSenseMath::Fuse(Belief);
	Belief.SecondsInState += DeltaTime;
	Belief.SecondsSinceExact += DeltaTime;
	Belief.SecondsSinceMoved += DeltaTime;
	if (Belief.State == EPangeaBeliefState::Lost)
	{
		const float DriftPerSecond = 100.0f;
		Belief.Uncertainty = FMath::Min(Rules->SearchRadius, Belief.Uncertainty + DriftPerSecond * DeltaTime);
	}

	const FPangeaThresholds Thresholds{ Rules->SuspectAt, Rules->DetectAt, Rules->TrackAt };
	const EPangeaBeliefState Next = PangeaSenseMath::GetNextState(Belief.State, Belief.Confidence, Belief.HasContact(), Thresholds);
	// A place is only ever worth a look. Nobody is there to detect or to lose.
	const bool bPlace = Belief.Relation == EPangeaRelation::Evidence;
	if (Next == EPangeaBeliefState::Lost && Belief.State != Next)
	{
		for (float& Confidence : Belief.SenseConfidence)
		{
			Confidence = PangeaSenseMath::GetLostConfidence(Confidence, Thresholds);
		}
	}

	SetState(Belief, bPlace && Next != EPangeaBeliefState::Unaware ? EPangeaBeliefState::Suspected : Next);
	UpdateUnease(Belief, DeltaTime);

	// Whoever sees the enemy keeps the others up to date, so that nobody searches where it no longer is.
	const float InViewSeconds = 1.0f;
	Belief.SecondsSinceTold += DeltaTime;
	if (Belief.State == EPangeaBeliefState::Tracked && Belief.SecondsSinceExact < InViewSeconds && Belief.SecondsSinceTold > Rules->PackReportSeconds)
	{
		Belief.SecondsSinceTold = 0.0f;
		TellPack(Belief);
	}
}

void UPangeaSensesComponent::UpdateUnease(FPangeaBelief& Belief, const float DeltaTime) const
{
	const AACFCharacter* const Target = Cast<AACFCharacter>(Belief.Target.Get());
	const float InViewSeconds = 0.5f;
	const bool bSeen = (Belief.State == EPangeaBeliefState::Detected || Belief.State == EPangeaBeliefState::Tracked)
		&& Belief.SecondsSinceSense[static_cast<int32>(EPangeaSense::Sight)] < InViewSeconds;
	float Rate = 0.0f;

	// Other peaceful animals may graze next to it.
	const bool bFrightening = Target != nullptr
		&& (Belief.Relation == EPangeaRelation::Enemy || (Belief.Relation == EPangeaRelation::Neutral && !Target->IsA<APDDinosaurBase>()));
	if (Rules->bTimid && bSeen && bFrightening && !Belief.bFighting)
	{
		const float Distance = static_cast<float>(FVector::Dist(Target->GetActorLocation(), GetOwner()->GetActorLocation()));
		Rate = Trusts(*Target) ? 0.0f : PangeaSenseMath::GetUneaseRate(Distance, Rules->TimidDistance, Target->IsCrouched() ? Rules->NerveCrouched : Rules->NerveUpright);
	}

	// It does not walk back to somebody it has just run from. It turns its back while it runs, so sight must not decide that.
	const bool bKeepsAway = Belief.bShaken && bFrightening && !Trusts(*Target);
	const float ShortestCalm = 0.1f;
	const float CalmPerSecond = 1.0f / FMath::Max(ShortestCalm, bKeepsAway ? Rules->KeepAwaySeconds : Rules->CalmDownSeconds);
	Belief.Unease = FMath::Clamp(Belief.Unease + (Rate > 0.0f ? Rate : -CalmPerSecond) * DeltaTime, 0.0f, 1.0f);
	Belief.bShaken &= Belief.Unease > PangeaSenses::VisibleUnease;
}

bool UPangeaSensesComponent::Trusts(const AACFCharacter& Target) const
{
	const IPDTameableInterface* const Tameable = Cast<IPDTameableInterface>(GetOwner()->FindComponentByInterface(UPDTameableInterface::StaticClass()));
	return Rules->bTrustsWhoFedIt && Target.IsCrouched() && Tameable != nullptr && Tameable->KnowsFood();
}

void UPangeaSensesComponent::SetState(FPangeaBelief& Belief, const EPangeaBeliefState NewState)
{
	const EPangeaBeliefState Previous = Belief.State;
	if (Previous == NewState)
	{
		return;
	}

	// Somebody who only went behind a tree is not worth another look.
	const float NewAgainSeconds = 30.0f;
	if (NewState == EPangeaBeliefState::Unaware || (Previous == EPangeaBeliefState::Remembered && Belief.SecondsInState > NewAgainSeconds))
	{
		Belief.GlancedFrom = 0.0f;
		Belief.GlancedSeconds = 0.0f;
	}

	Belief.State = NewState;
	Belief.SecondsInState = 0.0f;
	if (NewState == EPangeaBeliefState::Lost)
	{
		const float EverSeen = 900.0f;
		Belief.LossReason = Belief.SecondsSinceExact < EverSeen ? Belief.SightProblem : EPangeaLossReason::WentQuiet;
	}
	else if (NewState == EPangeaBeliefState::Unaware || NewState == EPangeaBeliefState::Remembered)
	{
		// The next hunt starts from the beginning.
		Belief.bStalkOver = false;
		Belief.StalkSeconds = 0.0f;
	}

	if (AActor* const Target = Belief.Target.Get(); Target != nullptr && Belief.Relation != EPangeaRelation::Evidence)
	{
		if (NewState == EPangeaBeliefState::Tracked)
		{
			++Remember(*Target, TEXT("Noticed"), Belief.LastKnownLocation).TimesNoticed;
		}
		else if (NewState == EPangeaBeliefState::Lost)
		{
			Remember(*Target, TEXT("Lost"), Belief.LastKnownLocation);
		}

		if (NewState == EPangeaBeliefState::Tracked || (NewState == EPangeaBeliefState::Detected && Previous != EPangeaBeliefState::Tracked))
		{
			TellPack(Belief);
		}
	}
}

void UPangeaSensesComponent::TellPack(const FPangeaBelief& Belief) const
{
	// Only what it found out by itself, or a rumor would run in circles.
	const UPangeaCreatureDefinition* const Definition = IPDDefinitionProviderInterface::Execute_GetCreatureDefinition(GetCreature());
	if (Rules->PackRange <= 0.0f || Belief.StrongestSense == EPangeaSense::Told || Belief.Relation != EPangeaRelation::Enemy || Definition == nullptr)
	{
		return;
	}

	for (const TWeakObjectPtr<UPangeaSensesComponent>& Other : GetWorldSenses()->GetCreatures())
	{
		if (!Other.IsValid() || Other == this || !Other->IsSensing()
			|| FVector::DistSquared(Other->GetOwner()->GetActorLocation(), GetOwner()->GetActorLocation()) > FMath::Square(Rules->PackRange))
		{
			continue;
		}

		const UPangeaCreatureDefinition* const OtherDefinition = IPDDefinitionProviderInterface::Execute_GetCreatureDefinition(Other->GetCreature());
		if (OtherDefinition != nullptr && OtherDefinition->SpeciesId == Definition->SpeciesId)
		{
			Other->Tell(Belief.Target.Get(), Belief.LastKnownLocation, FMath::Min(Rules->PackTrust, Belief.Confidence));
		}
	}
}

float UPangeaSensesComponent::GetFlank() const
{
	const AActor* const Target = Beliefs.IsValidIndex(FocusIndex) ? Beliefs[FocusIndex].Target.Get() : nullptr;
	int32 Hunters = 0;
	int32 Place = 0;
	for (const TWeakObjectPtr<UPangeaSensesComponent>& Other : GetWorldSenses()->GetCreatures())
	{
		if (Other == this)
		{
			Place = Hunters++;
		}
		else if (Target != nullptr && Other.IsValid() && Other->Beliefs.IsValidIndex(Other->FocusIndex) && Other->Beliefs[Other->FocusIndex].Target == Target)
		{
			++Hunters;
		}
	}

	return Hunters > 1 ? 2.0f * Place / (Hunters - 1) - 1.0f : 0.0f;
}

bool UPangeaSensesComponent::GetLookTarget(FVector& OutLocation) const
{
	const AACFAIController* const Controller = GetController();
	const UBrainComponent* const Brain = Controller != nullptr ? Controller->GetBrainComponent() : nullptr;
	if (!bSensing || !IsComponentTickEnabled() || !GetCreature()->IsAlive() || Brain == nullptr || !Brain->IsRunning() || Brain->IsPaused())
	{
		return false;
	}

	// Without a focus, as in a fight or after a glance, the head stays on the most dangerous one it still senses.
	const FPangeaBelief* Best = Beliefs.IsValidIndex(FocusIndex) ? &Beliefs[FocusIndex] : nullptr;
	if (Best == nullptr)
	{
		for (const FPangeaBelief& Belief : Beliefs)
		{
			const bool bNoticed = Belief.State == EPangeaBeliefState::Suspected || Belief.State == EPangeaBeliefState::Detected
				|| Belief.State == EPangeaBeliefState::Tracked;
			const bool bIgnored = Belief.bScentSettled && Belief.IsOnlySmelled();
			if (bNoticed && !bIgnored && Belief.HasContact() && (Best == nullptr || Belief.Threat > Best->Threat))
			{
				Best = &Belief;
			}
		}
	}

	if (Best == nullptr)
	{
		return false;
	}

	const APawn* const Seen = Best->IsActive(EPangeaSense::Sight) ? Cast<APawn>(Best->Target.Get()) : nullptr;
	OutLocation = Seen != nullptr ? Seen->GetPawnViewLocation() : Best->LastKnownLocation;
	return true;
}

FPangeaBelief* UPangeaSensesComponent::GetFocus()
{
	return Beliefs.IsValidIndex(FocusIndex) ? &Beliefs[FocusIndex] : nullptr;
}

FVector UPangeaSensesComponent::Predict(const FPangeaBelief& Belief) const
{
	const float PredictSeconds = 1.5f;
	return Belief.LastKnownLocation + FVector(Belief.LastKnownVelocity.X, Belief.LastKnownVelocity.Y, 0.0) * PredictSeconds;
}

void UPangeaSensesComponent::GiveUp(FPangeaBelief& Belief)
{
	for (float& Confidence : Belief.SenseConfidence)
	{
		Confidence = 0.0f;
	}

	// A stranger's scent is interesting once. An enemy's scent always is.
	Belief.bScentSettled = Belief.Relation == EPangeaRelation::Neutral;

	if (AActor* const Target = Belief.Target.Get(); Target != nullptr && Belief.Relation != EPangeaRelation::Evidence)
	{
		Remember(*Target, TEXT("GaveUp"), Belief.LastKnownLocation);
	}
}

void UPangeaSensesComponent::Frighten(AActor* const Target)
{
	// Without the AI states of this plugin it cannot run.
	if (!bSensing || !SensingController.IsValid() || Rules == nullptr || Rules->AIStates == nullptr || Target == nullptr)
	{
		return;
	}

	Tell(Target, Target->GetActorLocation(), 1.0f);
	const int32 Index = Beliefs.IndexOfByPredicate([Target](const FPangeaBelief& Belief) { return Belief.Target == Target; });
	if (Index == INDEX_NONE)
	{
		return;
	}

	Beliefs[Index].Unease = 1.0f;
	Beliefs[Index].bShaken = true;
	FocusIndex = Index;
	SecondsFleeing = 0.0f;
	if (Instinct != EPangeaInstinct::Flee)
	{
		SetInstinct(EPangeaInstinct::Flee);
	}
}

void UPangeaSensesComponent::Forget(AActor* const Target)
{
	const TWeakObjectPtr<AActor> Forgotten = Target;
	RemoveBeliefs([Forgotten](const FPangeaBelief& Belief) { return Belief.Target == Forgotten; });
	Memories.RemoveAll([Forgotten](const FPangeaMemory& Memory) { return Memory.Target == Forgotten; });
	if (Target != nullptr && SensingController.IsValid() && IsFightingWith(*Target))
	{
		SensingController->GetThreatManager()->RemoveThreatening(Target);
		SensingController->SetTarget(nullptr);
	}
}

FPangeaMemory& UPangeaSensesComponent::Remember(AActor& Target, const FName Event, const FVector& Location)
{
	const float Now = static_cast<float>(GetWorld()->GetTimeSeconds());
	const float MemorySeconds = Rules->MemorySeconds;
	Memories.RemoveAll([Now, MemorySeconds](const FPangeaMemory& Memory) { return !Memory.Target.IsValid() || Now - Memory.LastTime > MemorySeconds; });

	FPangeaMemory* const Known = Memories.FindByPredicate([&Target](const FPangeaMemory& Memory) { return Memory.Target == &Target; });
	FPangeaMemory& Memory = Known != nullptr ? *Known : Memories.AddDefaulted_GetRef();
	Memory.Target = &Target;
	Memory.LastTime = Now;
	Memory.Episodes.Add({ Event, Location, Now });
	const int32 MaxEpisodes = 5;
	if (Memory.Episodes.Num() > MaxEpisodes)
	{
		Memory.Episodes.RemoveAt(0);
	}

	return Memory;
}

const FPangeaMemory* UPangeaSensesComponent::FindMemory(const AActor* const Target) const
{
	return Memories.FindByPredicate([Target](const FPangeaMemory& Memory) { return Memory.Target == Target; });
}

#pragma endregion

#pragma region Behavior

void UPangeaSensesComponent::UpdateEmotions(const float DeltaTime)
{
	const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
	const float Weakness = 1.0f - GetHealthShare();
	int32 Enemies = 0;
	float Danger = 0.0f;
	float FearScale = 0.0f;
	float Doubt = 0.0f;
	float Certainty = 0.0f;
	for (const FPangeaBelief& Belief : Beliefs)
	{
		const bool bPresent = Belief.State == EPangeaBeliefState::Detected || Belief.State == EPangeaBeliefState::Tracked;
		Certainty = FMath::Max(Certainty, Belief.Confidence);
		if (Belief.State == EPangeaBeliefState::Suspected || Belief.State == EPangeaBeliefState::Lost)
		{
			Doubt = FMath::Max(Doubt, Belief.Confidence);
		}

		if (bPresent && Belief.Relation == EPangeaRelation::Enemy)
		{
			++Enemies;
			Danger = FMath::Max(Danger, Belief.Threat);
			FearScale = FMath::Max(FearScale, UPangeaStatLibrary::GetFearScale(Belief.Target.Get()));
		}
	}

	const float NormalFear = Danger * Weakness * Settings->FearFromDanger + Settings->FearPerEnemy * FMath::Max(0, Enemies - 1);
	const float Fear = Danger > 0.0f ? FMath::Min(1.0f, NormalFear * FearScale) : 0.0f;
	const auto Move = [DeltaTime, Settings](float& Feeling, const float Goal)
	{
		Feeling = FMath::FInterpConstantTo(Feeling, Goal, DeltaTime, Goal > Feeling ? Settings->FeelingRise : Settings->FeelingFall);
	};
	Move(Emotions.Fear, Fear);
	Move(Emotions.Aggression, Danger * (1.0f - 0.5f * Fear));
	Move(Emotions.Curiosity, Doubt);
	Move(Emotions.Alertness, Certainty);
}

EPangeaMood UPangeaSensesComponent::GetMood() const
{
	int32 Enemies = 0;
	for (const FPangeaBelief& Belief : Beliefs)
	{
		Enemies += Belief.Relation == EPangeaRelation::Enemy && Belief.State == EPangeaBeliefState::Tracked ? 1 : 0;
	}

	return Emotions.GetMood(Enemies);
}

bool UPangeaSensesComponent::ShouldFlee(int32& OutFocus) const
{
	if (Rules->AIStates == nullptr)
	{
		return false;
	}

	const FVector Here = GetOwner()->GetActorLocation();
	if (Instinct == EPangeaInstinct::Flee && Beliefs.IsValidIndex(FocusIndex))
	{
		const bool bFarEnough = FVector::DistSquared(Beliefs[FocusIndex].LastKnownLocation, Here) > FMath::Square(Rules->FleeDistance);
		if (SecondsFleeing < GetDefault<UPangeaSensesSettings>()->ShortestFlight || (!bFarEnough && SecondsFleeing < Rules->MaxFleeSeconds))
		{
			OutFocus = FocusIndex;
			return true;
		}
	}

	const bool bPanicked = GetMood() == EPangeaMood::Panicked;
	for (int32 Index = 0; Index < Beliefs.Num(); ++Index)
	{
		const FPangeaBelief& Belief = Beliefs[Index];
		const AACFCharacter* const Target = Cast<AACFCharacter>(Belief.Target.Get());
		if (Target == nullptr || Belief.Relation == EPangeaRelation::Evidence)
		{
			continue;
		}

		const double DistanceSquared = FVector::DistSquared(Target->GetActorLocation(), Here);
		const bool bTracked = Belief.State == EPangeaBeliefState::Tracked;
		const bool bLosing = Rules->FleeBelowHealth > 0.0f
			&& (bPanicked || GetHealthShare() < Rules->FleeBelowHealth * UPangeaStatLibrary::GetFearScale(Target));
		const bool bBeaten = bLosing && bTracked && Belief.Relation == EPangeaRelation::Enemy && DistanceSquared < FMath::Square(Rules->FleeDistance);
		const bool bRushed = Rules->bTimid && (bTracked || Belief.State == EPangeaBeliefState::Detected) && !Belief.bFighting && !Target->IsCrouched()
			&& PangeaSenses::GetCarrier(*Target).GetVelocity().Size() > GetDefault<UPangeaSensesSettings>()->VibrationSpeed && DistanceSquared < FMath::Square(Rules->TimidDistance);
		// Also when it sees who smells: that is no reason to stay.
		const float SureOfScent = 0.3f;
		const bool bUnsure = Belief.State == EPangeaBeliefState::Suspected || Belief.State == EPangeaBeliefState::Detected;
		const bool bSmells = Belief.IsActive(EPangeaSense::Smell) && Belief.SenseConfidence[static_cast<int32>(EPangeaSense::Smell)] > SureOfScent;
		const bool bScared = Rules->ScentReaction == EPangeaScentReaction::Flee && bUnsure && bSmells && !Belief.bScentSettled && !Trusts(*Target);
		const bool bSpooked = Belief.Unease >= 1.0f;
		if (bBeaten || bRushed || bScared || bSpooked)
		{
			OutFocus = Index;
			return true;
		}
	}

	return false;
}

bool UPangeaSensesComponent::ShouldStalk(const FPangeaBelief& Belief) const
{
	return Rules->bStalks && Rules->AIStates != nullptr && !Belief.bStalkOver && !Belief.bFighting && Belief.Target.IsValid()
		&& FVector::DistSquared(Belief.Target->GetActorLocation(), GetOwner()->GetActorLocation()) > FMath::Square(Rules->AmbushDistance);
}

bool UPangeaSensesComponent::ShouldGlance(const FPangeaBelief& Belief) const
{
	const bool bNoticed =
		Belief.State == EPangeaBeliefState::Suspected || Belief.State == EPangeaBeliefState::Detected || Belief.State == EPangeaBeliefState::Tracked;
	const float Distance = static_cast<float>(FVector::Dist(Belief.LastKnownLocation, GetOwner()->GetActorLocation()));
	return bNoticed && Rules->AIStates != nullptr && Rules->GlanceSeconds > 0.0f && PangeaSenseMath::IsWorthAGlance(Belief.GlancedFrom, Distance);
}

EPangeaInstinct UPangeaSensesComponent::ChooseInstinct(int32& OutFocus) const
{
	OutFocus = INDEX_NONE;
	if (ShouldFlee(OutFocus))
	{
		return EPangeaInstinct::Flee;
	}

	// The most dangerous enemy it is sure of comes first, then one that got away, then anything suspicious.
	EPangeaInstinct Best = EPangeaInstinct::None;
	int32 BestRank = 0;
	float BestThreat = -1.0f;
	for (int32 Index = 0; Index < Beliefs.Num(); ++Index)
	{
		const FPangeaBelief& Belief = Beliefs[Index];
		EPangeaInstinct Wish = EPangeaInstinct::None;
		int32 Rank = 0;
		if (Belief.Relation == EPangeaRelation::Enemy && Belief.State == EPangeaBeliefState::Tracked)
		{
			Wish = ShouldStalk(Belief) ? EPangeaInstinct::Stalk : EPangeaInstinct::None;
			Rank = Wish == EPangeaInstinct::Stalk ? 3 : 4;
		}
		else if (Belief.Unease > PangeaSenses::VisibleUnease && Rules->AIStates != nullptr)
		{
			Wish = EPangeaInstinct::Watch;
			Rank = 2;
		}
		else if (Belief.IsOnlySmelled())
		{
			const bool bFollows = Rules->ScentReaction == EPangeaScentReaction::Follow;
			if (Rules->AIStates == nullptr || Belief.bScentSettled || (!bFollows && Rules->ScentReaction != EPangeaScentReaction::Watch))
			{
				continue;
			}

			// Curiosity does not lead a peaceful animal far from home, for example into a camp.
			const FVector Home = GetController()->GetHomeLocation();
			const double Farthest = FMath::Max(
				FVector::DistSquared2D(Belief.LastKnownLocation, Home), FVector::DistSquared2D(GetOwner()->GetActorLocation(), Home));
			const bool bNearHome = Belief.Relation == EPangeaRelation::Enemy || Farthest < FMath::Square(Rules->CuriousRange);
			Wish = bFollows && bNearHome ? EPangeaInstinct::Investigate : EPangeaInstinct::Watch;
			Rank = 1;
		}
		else if (!Rules->bHunts || Rules->AIStates == nullptr || Belief.Relation == EPangeaRelation::Neutral || Belief.Relation == EPangeaRelation::Friend)
		{
			if (!ShouldGlance(Belief))
			{
				continue;
			}

			Wish = EPangeaInstinct::Watch;
			Rank = 1;
		}
		else if (Belief.State == EPangeaBeliefState::Lost)
		{
			Wish = EPangeaInstinct::Search;
			Rank = 2;
		}
		else if (Belief.State == EPangeaBeliefState::Suspected || Belief.State == EPangeaBeliefState::Detected)
		{
			Wish = EPangeaInstinct::Investigate;
			Rank = 1;
		}

		if (Rank > BestRank || (Rank == BestRank && Rank > 0 && Belief.Threat > BestThreat))
		{
			Best = Wish;
			BestRank = Rank;
			BestThreat = Belief.Threat;
			OutFocus = Index;
		}
	}

	return Best;
}

void UPangeaSensesComponent::UpdateInstinct(const float DeltaTime)
{
	SecondsFleeing = Instinct == EPangeaInstinct::Flee ? SecondsFleeing + DeltaTime : 0.0f;
	int32 NewFocus;
	const EPangeaInstinct Wish = ChooseInstinct(NewFocus);
	FocusIndex = NewFocus;
	if (Wish != Instinct)
	{
		SetInstinct(Wish);
	}
}

void UPangeaSensesComponent::SetInstinct(const EPangeaInstinct NewInstinct)
{
	Instinct = NewInstinct;
	if (Instinct == EPangeaInstinct::Flee && Rules->bTimid && !Beliefs[FocusIndex].IsOnlySmelled())
	{
		Beliefs[FocusIndex].bShaken = true;
		Beliefs[FocusIndex].Unease = 1.0f;
	}

	if (Instinct == EPangeaInstinct::Flee && GetController()->GetTarget() != nullptr)
	{
		GetController()->SetTarget(nullptr);
	}

	OnInstinctChanged.Broadcast(this, Instinct);
}

void UPangeaSensesComponent::UpdateFights()
{
	AACFAIController& Controller = *GetController();
	for (FPangeaBelief& Belief : Beliefs)
	{
		AActor* const Target = Belief.Target.Get();
		if (Target == nullptr || Belief.Relation != EPangeaRelation::Enemy)
		{
			continue;
		}

		const bool bFighting = IsFightingWith(*Target);
		if (Belief.State == EPangeaBeliefState::Tracked && Instinct != EPangeaInstinct::Flee)
		{
			Belief.bStalkOver |= bFighting;
			UAIPerceptionComponent* const Perception = Controller.GetPerceptionComponent();
			if (!bFighting && Perception != nullptr && !ShouldStalk(Belief))
			{
				// The event ACF would have got from the engine's sight sense; ACF decides about team, home area and group itself.
				const float Strength = 1.0f;
				const FAIStimulus Sighting(*GetDefault<UAISense_Sight>(), Strength, Belief.LastKnownLocation, GetCreature()->GetPawnViewLocation());
				Perception->OnTargetPerceptionUpdated.Broadcast(Target, Sighting);
			}
		}
		else if (bFighting && Belief.State == EPangeaBeliefState::Lost)
		{
			// Not RequestAnotherTarget: a group would hand out the same target again.
			Controller.GetThreatManager()->RemoveThreatening(Target);
			if (Controller.GetTarget() == Target)
			{
				Controller.SetTarget(Controller.GetThreatManager()->GetActorWithHigherThreat());
			}
		}

		Belief.bFighting = IsFightingWith(*Target);
	}

	// ACF looks only once a second.
	Controller.GetStateManager()->EvaluateStateSelector();
}

void UPangeaSensesComponent::ReportToPlayers() const
{
	for (FConstPlayerControllerIterator Iterator = GetWorld()->GetPlayerControllerIterator(); Iterator; ++Iterator)
	{
		UPangeaStealthComponent* const Stealth = Iterator->IsValid() ? (*Iterator)->FindComponentByClass<UPangeaStealthComponent>() : nullptr;
		const AACFCharacter* const Hero = Stealth != nullptr ? Stealth->GetHero() : nullptr;
		if (Hero == nullptr)
		{
			continue;
		}

		FPangeaBelief Belief;
		const bool bKnown = GetBelief(Hero, Belief);
		const EPangeaRelation Relation = GetRelation(*Hero);
		float Heard = Belief.GetHeardUnseen();
		if (Relation == EPangeaRelation::Neutral)
		{
			// A calm creature does not know who chops or mines there. The player does.
			const double OwnNoiseDistance = 800.0;
			for (const FPangeaBelief& Noise : Beliefs)
			{
				const bool bOwnNoise = Noise.Relation == EPangeaRelation::Evidence
					&& FVector::DistSquared(Noise.LastKnownLocation, Hero->GetActorLocation()) < FMath::Square(OwnNoiseDistance);
				Heard = FMath::Max(Heard, bOwnNoise ? Noise.GetHeardUnseen() : 0.0f);
			}
		}

		// Before the scent: it hangs around the player all the time, while a noise is news.
		const bool bHeard = Heard >= Rules->SuspectAt;
		if (Relation == EPangeaRelation::Enemy)
		{
			EPangeaNotice Notice = EPangeaNotice::Senses;
			if (bKnown && Belief.State == EPangeaBeliefState::Lost)
			{
				Notice = EPangeaNotice::Searching;
			}
			else if (bHeard)
			{
				Notice = EPangeaNotice::Sound;
			}
			else if (bKnown && Belief.IsOnlySmelled())
			{
				Notice = EPangeaNotice::Scent;
			}

			// While it searches it is not sure of anything, but still as dangerous.
			const float Searching = bKnown && Belief.State == EPangeaBeliefState::Lost ? 0.75f : 0.0f;
			Stealth->ReportAwareness(*GetController(), bKnown ? FMath::Max(Belief.Confidence, Searching) : 0.0f, bKnown && Belief.bFighting, Notice);
		}
		else if (bKnown && Belief.Unease > PangeaSenses::VisibleUnease)
		{
			Stealth->ReportAwareness(*GetController(), Belief.Unease, false, EPangeaNotice::Shy);
		}
		else if (bHeard)
		{
			const float Share = Heard / PangeaSenseMath::GetSenseLimit(EPangeaSense::Hearing);
			Stealth->ReportAwareness(*GetController(), FMath::Min(1.0f, Share), false, EPangeaNotice::CalmSound);
		}
		else if (bKnown && Belief.IsOnlySmelled() && !Belief.bScentSettled)
		{
			const float Share = Belief.Confidence / PangeaSenseMath::GetSenseLimit(EPangeaSense::Smell);
			Stealth->ReportAwareness(*GetController(), FMath::Min(1.0f, Share), false, EPangeaNotice::CalmScent);
		}
	}
}

#pragma endregion

#pragma region Debugging

FString UPangeaSensesComponent::Explain() const
{
	FString Text = FString::Printf(TEXT("%s: %s, %s"),
		*GetNameSafe(GetOwner()),
		bSensing ? *UEnum::GetDisplayValueAsText(Instinct).ToString() : TEXT("not sensing"),
		*UEnum::GetDisplayValueAsText(GetMood()).ToString());
	for (const FPangeaBelief& Belief : Beliefs)
	{
		Text += FString::Printf(TEXT("\n%s %s %.2f by %s, threat %.2f, within %.0f cm"),
			Belief.Target.IsValid() ? *Belief.Target->GetName() : TEXT("Noise"),
			*UEnum::GetDisplayValueAsText(Belief.State).ToString(),
			Belief.Confidence,
			*UEnum::GetDisplayValueAsText(Belief.StrongestSense).ToString(),
			Belief.Threat,
			Belief.Uncertainty);
		if (Belief.State == EPangeaBeliefState::Lost)
		{
			Text += FString::Printf(TEXT(", lost: %s"), *UEnum::GetDisplayValueAsText(Belief.LossReason).ToString());
		}
	}

	return Text;
}

void UPangeaSensesComponent::UpdateHead()
{
	const ACharacter* const Creature = GetCreature();
	const USkeletalMesh* const Mesh = Creature->GetMesh()->GetSkeletalMeshAsset();
	if (HeadMesh == Mesh)
	{
		return;
	}

	HeadMesh = Mesh;
	HeadBone = NAME_None;
	const int32 Bone = Mesh != nullptr ? PangeaSenseMath::FindHeadBone(Mesh->GetRefSkeleton()) : INDEX_NONE;
	if (Bone != INDEX_NONE)
	{
		HeadBone = Mesh->GetRefSkeleton().GetBoneName(Bone);
		HeadForward = PangeaSenseMath::GetHeadForward(*Mesh, Bone, Creature->GetBaseRotationOffset());
	}
}

void UPangeaSensesComponent::GetView(FVector& OutEyes, FVector& OutDirection) const
{
	const APDDinosaurBase* const Creature = GetCreature();
	if (Creature == nullptr)
	{
		OutEyes = FVector::ZeroVector;
		OutDirection = FVector::ForwardVector;
		return;
	}

	OutEyes = Creature->GetPawnViewLocation();
	OutDirection = Creature->GetActorForwardVector();

	const USkeletalMeshComponent* const Mesh = Creature->GetMesh();
	const bool bHeadMoves = Mesh->WasRecentlyRendered() || Mesh->VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	if (HeadBone.IsNone() || !bHeadMoves)
	{
		return;
	}

	OutEyes = Mesh->GetSocketLocation(HeadBone);
	const FVector Direction = Mesh->GetSocketQuaternion(HeadBone).RotateVector(HeadForward);

	// A head that hangs straight down points nowhere.
	const double SmallestLevelShare = 0.3;
	if (Direction.SizeSquared2D() > FMath::Square(SmallestLevelShare))
	{
		OutDirection = Direction.GetSafeNormal2D();
	}
}

void UPangeaSensesComponent::DrawLook() const
{
#if ENABLE_DRAW_DEBUG
	FVector Target;
	if (!GetLookTarget(Target))
	{
		return;
	}

	FVector Eyes;
	FVector View;
	GetView(Eyes, View);
	const float TargetRadius = 15.0f;
	const int32 Segments = 8;
	const float Thickness = 3.0f;
	DrawDebugLine(GetWorld(), Eyes, Target, FColor::Yellow, false, -1.0f, SDPG_Foreground, Thickness);
	DrawDebugSphere(GetWorld(), Target, TargetRadius, Segments, FColor::Yellow, false, -1.0f, SDPG_Foreground, Thickness);
#endif
}

void UPangeaSensesComponent::DrawRanges(const AACFCharacter* const Hero) const
{
#if ENABLE_DRAW_DEBUG
	APDDinosaurBase* const Creature = GetCreature();
	if (Creature == nullptr || Rules == nullptr || !bSensing || !IsComponentTickEnabled())
	{
		return;
	}

	const auto Notices = [this](const EPangeaSense Sense)
	{
		return Beliefs.ContainsByPredicate([Sense](const FPangeaBelief& Belief) { return Belief.IsActive(Sense); });
	};

	// The same numbers SenseTarget uses for the hero. Without a hero: somebody who stands upright in the open.
	FPangeaPlace Place;
	FPangeaSightInput Input;
	Input.SightRange = Rules->SightRange;
	Input.FocalHalfAngle = Rules->FocalHalfAngle;
	float StepNoise = 0.0f;
	float CarrierRadius = 0.0f;
	if (Hero != nullptr)
	{
		const AActor& Carrier = PangeaSenses::GetCarrier(*Hero);
		const bool bOnFoot = &Carrier == Hero;
		float CarrierHalfHeight;
		Carrier.GetSimpleCollisionCylinder(CarrierRadius, CarrierHalfHeight);
		Place = GetWorldSenses()->GetPlace(*Hero);
		Input.bCrouched = bOnFoot && Hero->IsCrouched();
		Input.bProne = bOnFoot && PangeaSenses::IsProne(*Hero);
		StepNoise = PangeaSenseMath::GetStepNoise(static_cast<float>(Carrier.GetVelocity().Size()), Input.bCrouched, Input.bProne);

		FPangeaBelief Belief;
		const bool bFollows = GetBelief(Hero, Belief) && Belief.State == EPangeaBeliefState::Tracked;
		Input.SightRange *= Place.SightScale * (bFollows ? GetDefault<UPangeaSensesSettings>()->FollowingRange : 1.0f);
	}

	FVector Eyes;
	FVector View;
	GetView(Eyes, View);
	const UWorld& World = *GetWorld();
	const FRotator Middle = View.Rotation();
	const FColor SightColor = FColor::Green;
	const FColor SideColor(0, 120, 0);
	const float SightThickness = PangeaSenses::GetLineThickness(Notices(EPangeaSense::Sight));
	const float FocalRange = PangeaSenseMath::GetVisibleRange(Input);
	PangeaSenses::DrawSlice(World, Eyes, Middle, Rules->FocalHalfAngle, FocalRange, SightColor, SightThickness);
	PangeaSenses::DrawLabel(*Creature, Eyes + FocalRange * View, FString::Printf(TEXT("sees %.0f m"), FocalRange / 100.0f), SightColor);
	if (Rules->PeripheralHalfAngle > Rules->FocalHalfAngle)
	{
		Input.Angle = Rules->PeripheralHalfAngle;
		const float SideRange = PangeaSenseMath::GetVisibleRange(Input);
		const float SideHalfAngle = 0.5f * (Rules->PeripheralHalfAngle - Rules->FocalHalfAngle);
		for (const float Side : { -1.0f, 1.0f })
		{
			const FRotator SideMiddle = Middle + FRotator(0.0, Side * (Rules->FocalHalfAngle + SideHalfAngle), 0.0);
			PangeaSenses::DrawSlice(World, Eyes, SideMiddle, SideHalfAngle, SideRange, SideColor, SightThickness);
		}
	}

	// Somebody who stands still makes no noise, so a dark ring shows how far a sprint is heard.
	const float Hearing = Rules->Hearing * Place.HearingScale;
	PangeaSenses::DrawRing(*Creature, GetDefault<UPangeaStealthSettings>()->SprintingNoise * Hearing, FColor(0, 120, 200), false, TEXT("hears a sprint"));
	PangeaSenses::DrawRing(*Creature, StepNoise * Hearing, FColor::Cyan, Notices(EPangeaSense::Hearing), TEXT("hears you"));
	PangeaSenses::DrawRing(*Creature, PangeaSenseMath::GetVibrationRange(Rules->VibrationRange, CarrierRadius), FColor::Orange,
		Notices(EPangeaSense::Vibration), TEXT("feels running steps"));
	if (Notices(EPangeaSense::Smell))
	{
		const float AroundTheBody = 1.5f * Creature->GetCapsuleComponent()->GetScaledCapsuleRadius();
		PangeaSenses::DrawRing(*Creature, AroundTheBody, FColor::Purple, true, TEXT("smells somebody,"));
	}

	PangeaSenses::DrawRing(*Creature, Rules->bTimid ? Rules->TimidDistance : 0.0f, FColor::Yellow, false, TEXT("gets nervous"));
	PangeaSenses::DrawRing(*Creature, Rules->bStalks ? Rules->AmbushDistance : 0.0f, FColor::Red, false, TEXT("attacks from ambush"));
	PangeaSenses::DrawRing(*Creature, Rules->PackRange, FColor::White, false, TEXT("calls its pack"));
#endif
}

void UPangeaSensesComponent::DrawDebug() const
{
#if ENABLE_DRAW_DEBUG
	if (!PangeaSenses::CVarDebug.GetValueOnGameThread())
	{
		return;
	}

	const float Seconds = SecondsBetweenThoughts + 0.05f;
	const FVector Head = GetCreature()->GetPawnViewLocation() + FVector(0.0, 0.0, 80.0);
	DrawDebugString(GetWorld(), Head, Explain(), nullptr, FColor::White, Seconds, true);
	for (const FPangeaBelief& Belief : Beliefs)
	{
		const FColor Color = Belief.State == EPangeaBeliefState::Tracked ? FColor::Red : (Belief.State == EPangeaBeliefState::Lost ? FColor::Orange : FColor::Yellow);
		DrawDebugLine(GetWorld(), Head, Belief.LastKnownLocation, Color, false, Seconds);
		DrawDebugSphere(GetWorld(), Belief.LastKnownLocation, FMath::Max(30.0f, Belief.Uncertainty), 12, Color, false, Seconds);
	}
#endif
}

#pragma endregion
