#include "Abilities/PangeaChargeAbility.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

#include "Actors/ACFCharacter.h"
#include "Characters/PDDinosaurBase.h"
#include "Game/ACFDamageType.h"
#include "Game/ACFFunctionLibrary.h"
#include "Interfaces/ACFEntityInterface.h"
#include "Senses/PangeaNoiseLibrary.h"
#include "Settings/PangeaStealthSettings.h"
#include "Types/PangeaChargeDamageType.h"

UPangeaChargeAbility::UPangeaChargeAbility()
{
	CreatureDamageType = UMeleeDamageType::StaticClass();

	// ACF would end the ability at once, because there is no montage to play.
	ActionConfig.bAutoExecute = false;
	ActionConfig.CoolDownTime = 4.0f;
	ActionConfig.PerformableInMovementModes = { MOVE_Walking, MOVE_NavWalking };
}

APlayerController* UPangeaChargeAbility::GetRidingPlayer() const
{
	APlayerController* const Player = CharacterOwner != nullptr ? Cast<APlayerController>(CharacterOwner->GetController()) : nullptr;
	return Player != nullptr && Player->IsLocalController() ? Player : nullptr;
}

void UPangeaChargeAbility::OnActionStarted_Implementation()
{
	Super::OnActionStarted_Implementation();

	// ACF still reports a start when the cost could not be paid and the ability has already ended.
	if (!IsActive() || CharacterOwner == nullptr)
	{
		return;
	}

	bRecovering = false;
	AlreadyHit.Reset();
	Direction = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
	StartSeconds = GetWorld()->GetTimeSeconds();
	LastStepSeconds = StartSeconds;
	Speed = CharacterOwner->GetVelocity().Size2D();
	WalkSpeedBefore = CharacterOwner->GetCharacterMovement()->MaxWalkSpeed;
	if (const APlayerController* const Player = GetRidingPlayer())
	{
		FieldOfViewBefore = Player->PlayerCameraManager->GetFOVAngle();
	}

	ScheduleNextStep();
}

void UPangeaChargeAbility::ScheduleNextStep()
{
	StepTimer = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &UPangeaChargeAbility::Step);
}

void UPangeaChargeAbility::Step()
{
	if (!IsActive() || CharacterOwner == nullptr)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const float DeltaSeconds = Now - LastStepSeconds;
	LastStepSeconds = Now;
	if (bRecovering)
	{
		StepRecovery(Now);
		return;
	}

	// The rider steers a little: the charge bends towards the view, but never turns on the spot.
	if (const APlayerController* const Player = GetRidingPlayer())
	{
		const FRotator Wanted(0.0, Player->GetControlRotation().Yaw, 0.0);
		Direction = FMath::RInterpConstantTo(Direction.Rotation(), Wanted, DeltaSeconds, TurnSpeed).Vector();
	}

	Speed = FMath::Min(ChargeSpeed, Speed + ChargeSpeed / BuildUpSeconds * DeltaSeconds);
	UCharacterMovementComponent* const Movement = CharacterOwner->GetCharacterMovement();
	const bool bTimeIsUp = Now - StartSeconds >= MaxSeconds;
	if (bTimeIsUp || !Movement->IsMovingOnGround() || !HitWhatIsAhead())
	{
		BeginRecovery();
		return;
	}

	// ACF's locomotion states set this too, so it has to be claimed again every frame.
	Movement->MaxWalkSpeed = Speed;
	Movement->Velocity = Direction * Speed;
	CharacterOwner->AddMovementInput(Direction, 1.0f, true);
	CharacterOwner->SetActorRotation(Direction.Rotation());
	SetFieldOfView(ExtraFieldOfView * Speed / ChargeSpeed);

	ScheduleNextStep();
}

void UPangeaChargeAbility::BeginRecovery()
{
	bRecovering = true;
	RecoverySeconds = GetWorld()->GetTimeSeconds();
	RecoverySpeed = Speed;
	ScheduleNextStep();
}

void UPangeaChargeAbility::StepRecovery(const double Now)
{
	const float Remaining = 1.0f - (Now - RecoverySeconds) / RecoverSeconds;
	if (Remaining <= 0.0f)
	{
		ExitAction(false);
		return;
	}

	// Brakes to the speed it had before, and the view narrows at the same pace.
	CharacterOwner->GetCharacterMovement()->MaxWalkSpeed = FMath::Lerp(FMath::Min(WalkSpeedBefore, RecoverySpeed), RecoverySpeed, Remaining);
	SetFieldOfView(ExtraFieldOfView * RecoverySpeed / ChargeSpeed * Remaining);
	ScheduleNextStep();
}

bool UPangeaChargeAbility::HitWhatIsAhead()
{
	const UCapsuleComponent* const Capsule = CharacterOwner->GetCapsuleComponent();
	// Above the ground, so slopes and small stones do not count as walls.
	const float Radius = Capsule->GetScaledCapsuleRadius() * 0.8f;
	const FVector Start = CharacterOwner->GetActorLocation() + FVector(0.0, 0.0, Radius * 0.5);
	const FVector End = Start + Direction * (Capsule->GetScaledCapsuleRadius() + Reach);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(PangeaCharge), false, CharacterOwner);
	TArray<AActor*> Carried;
	CharacterOwner->GetAttachedActors(Carried, true, true);
	Params.AddIgnoredActors(Carried);

	TArray<FHitResult> Hits;
	const FCollisionShape Shape = FCollisionShape::MakeSphere(Radius);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, Objects, Shape, Params);

	for (const FHitResult& Hit : Hits)
	{
		AActor* const Other = Hit.GetActor();
		const UPrimitiveComponent* const Component = Hit.GetComponent();
		if (Other == nullptr || Component == nullptr || AlreadyHit.Contains(Other) || Component->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block)
		{
			continue;
		}

		if (AACFCharacter* const Victim = Cast<AACFCharacter>(Other))
		{
			AlreadyHit.Add(Victim);
			HitCharacter(*Victim, Hit);
			continue;
		}

		// The returned damage says nothing: every plain actor returns what it was given. What counts is whether it still blocks.
		UGameplayStatics::ApplyPointDamage(
			Other, Damage, Direction, Hit, CharacterOwner->GetController(), CharacterOwner, UPangeaChargeDamageType::StaticClass());
		if (!IsValid(Other) || !Component->IsQueryCollisionEnabled())
		{
			// It gave way. The slam ends the charge, so the rider sees the pieces fly instead of running past them.
			Speed *= SpeedKeptAfterSmash;
			CharacterOwner->GetCharacterMovement()->Velocity = Direction * Speed;
			PlayImpact(Hit.ImpactPoint);
			return false;
		}

		const float WallNormalZ = 0.5f;
		if (FMath::Abs(Hit.ImpactNormal.Z) < WallNormalZ && (Hit.ImpactNormal | Direction) < -0.5)
		{
			const float HardImpactShare = 0.5f;
			if (Speed > ChargeSpeed * HardImpactShare)
			{
				PlayImpact(Hit.ImpactPoint);
			}

			CharacterOwner->GetCharacterMovement()->StopMovementImmediately();
			return false;
		}
	}

	return true;
}

void UPangeaChargeAbility::HitCharacter(AACFCharacter& Victim, const FHitResult& Hit)
{
	const APDDinosaurBase* const Creature = Cast<APDDinosaurBase>(&Victim);
	const bool bWildCreature = Creature != nullptr && !Creature->IsTamed();
	const bool bEnemy = UACFFunctionLibrary::AreEnemyTeams(
		this, IACFEntityInterface::Execute_GetEntityCombatTeam(CharacterOwner), IACFEntityInterface::Execute_GetEntityCombatTeam(&Victim));
	if (!Victim.IsAlive() || (!bWildCreature && !bEnemy))
	{
		return;
	}

	const float Share = Speed / ChargeSpeed;
	UGameplayStatics::ApplyPointDamage(&Victim, Damage * Share, Direction, Hit, CharacterOwner->GetController(), CharacterOwner, CreatureDamageType);
	Victim.LaunchCharacter((Direction + FVector::UpVector * KnockbackLift) * KnockbackSpeed * Share, true, true);
	PlayImpact(Hit.ImpactPoint);
}

void UPangeaChargeAbility::PlayImpact(const FVector& Location)
{
	if (ImpactSound != nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ImpactSound, Location);
	}

	UPangeaNoiseLibrary::MakeNoise(CharacterOwner, CharacterOwner, Location, GetDefault<UPangeaStealthSettings>()->ChargeNoise);

	APlayerController* const Player = GetRidingPlayer();
	if (Player == nullptr)
	{
		return;
	}

	if (ImpactShake != nullptr)
	{
		Player->ClientStartCameraShake(ImpactShake);
	}

	SetHitStop(true);
}

void UPangeaChargeAbility::SetFieldOfView(const float Extra)
{
	if (const APlayerController* const Player = GetRidingPlayer())
	{
		Player->PlayerCameraManager->SetFOV(FieldOfViewBefore + Extra);
	}
}

void UPangeaChargeAbility::SetHitStop(const bool bActive)
{
	UWorld* const World = GetWorld();
	if (World == nullptr || bHitStop == bActive || (bActive && (World->GetNetMode() != NM_Standalone || HitStopSeconds <= 0.0f)))
	{
		return;
	}

	bHitStop = bActive;
	const float SlowTime = 0.05f;
	UGameplayStatics::SetGlobalTimeDilation(this, bActive ? SlowTime : 1.0f);
	if (bActive)
	{
		// Timers run on game time, which is slowed down as well.
		const FTimerDelegate Resume = FTimerDelegate::CreateUObject(this, &UPangeaChargeAbility::SetHitStop, false);
		World->GetTimerManager().SetTimer(HitStopTimer, Resume, HitStopSeconds * SlowTime, false);
	}
}

void UPangeaChargeAbility::OnActionEnded_Implementation()
{
	Super::OnActionEnded_Implementation();

	if (CharacterOwner == nullptr || WalkSpeedBefore <= 0.0f)
	{
		return; // It never started.
	}

	GetWorld()->GetTimerManager().ClearTimer(StepTimer);
	GetWorld()->GetTimerManager().ClearTimer(HitStopTimer);
	SetHitStop(false);
	CharacterOwner->GetCharacterMovement()->MaxWalkSpeed = WalkSpeedBefore;
	WalkSpeedBefore = 0.0f;

	if (const APlayerController* const Player = GetRidingPlayer())
	{
		Player->PlayerCameraManager->UnlockFOV();
	}
}
