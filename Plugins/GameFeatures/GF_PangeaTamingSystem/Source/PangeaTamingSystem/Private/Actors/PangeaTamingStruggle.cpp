#include "Actors/PangeaTamingStruggle.h"

#include "AIController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

#include "Actors/ACFCharacter.h"
#include "Animation/ACFAnimInstance.h"
#include "Components/ACFAbilitySystemComponent.h"
#include "Components/ACFCharacterMovementComponent.h"
#include "Components/ACFInteractionComponent.h"
#include "Game/ACFDamageType.h"
#include "Game/ACFPlayerController.h"

namespace
{
	/** Blend back to normal movement at the end of the scene. Every clip of the tamer ends standing. */
	const float FadeOutSeconds = 0.35f;

	/** The camera swings this far to both sides. */
	const float CameraSway = 12.0f;
}

APangeaTamingStruggle::APangeaTamingStruggle()
{
	PrimaryActorTick.bCanEverTick = true;

	// After the animations: the creature follows the hands of this frame, not of the last one.
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	GetCameraComponent()->bConstrainAspectRatio = false;

	Food = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Food"));
	Food->SetupAttachment(RootComponent);
	Food->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Food->SetHiddenInGame(true);
}

bool APangeaTamingStruggle::Begin(AACFCharacter* InTamer, AACFCharacter* InCreature)
{
	if (Phase != EPhase::None || InTamer == nullptr || InCreature == nullptr || !InTamer->IsAlive() || !InCreature->IsAlive())
	{
		return false;
	}

	AACFPlayerController* const Player = Cast<AACFPlayerController>(InTamer->GetController());
	if (Player == nullptr)
	{
		return false;
	}

	const FVector ToCreature = (InCreature->GetActorLocation() - InTamer->GetActorLocation()).GetSafeNormal2D();
	Facing = ToCreature.IsNearlyZero() ? FRotator(0.0f, InTamer->GetActorRotation().Yaw, 0.0f) : ToCreature.Rotation();
	CreatureSpot = InCreature->GetActorLocation();
	TamerSpot = CreatureSpot - Facing.Vector() * HoldDistance;

	// The tamer lunges in a straight line, so nothing solid may stand between the two.
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PangeaTamingStruggle), false, InTamer);
	Query.AddIgnoredActor(InCreature);
	if (GetWorld()->LineTraceTestByChannel(InTamer->GetActorLocation(), CreatureSpot, ECC_Pawn, Query))
	{
		return false;
	}

	Tamer = InTamer;
	Creature = InCreature;
	const float Turn = FRotator::NormalizeAxis(InCreature->GetActorRotation().Yaw - Facing.Yaw);
	SidewaysYaw = Turn < 0.0f ? -90.0f : 90.0f;

	for (AACFCharacter* const Character : { InTamer, InCreature })
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
		Character->OnDamageReceived.AddUniqueDynamic(this, &APangeaTamingStruggle::HandleDamage);
	}
	InCreature->GetCharacterMovement()->DisableMovement();

	// Every clip is made for a standing capsule. This also ends a crawl, which would otherwise leave the tamer in the air.
	InTamer->UnCrouch();
	InTamer->GetCharacterMovement()->UnCrouch(false);
	InTamer->MoveIgnoreActorAdd(InCreature);
	InCreature->MoveIgnoreActorAdd(InTamer);
	bTamerFrozen = true;
	bCreatureFrozen = true;

	LockedPlayer = Player;
	Player->SetIgnoreMoveInput(true);
	Player->SetIgnoreLookInput(true);
	if (UACFAbilitySystemComponent* const Actions = InTamer->FindComponentByClass<UACFAbilitySystemComponent>())
	{
		Actions->LockActionsTrigger();
	}

	// Hides the prompt and the outline of the creature.
	if (UACFInteractionComponent* const Interaction = InTamer->FindComponentByClass<UACFInteractionComponent>())
	{
		Interaction->EnableDetection(false);
	}

	PickCameraSide();
	UpdateCamera(0.0f);
	const float BlendSeconds = 0.6f;
	Player->SetCameraTargetOverride(this, BlendSeconds);
	SetPhase(EPhase::Approach);

	return true;
}

void APangeaTamingStruggle::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Restore();
	Super::EndPlay(EndPlayReason);
}

void APangeaTamingStruggle::Tick(const float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (Phase == EPhase::None || Phase == EPhase::Done)
	{
		return;
	}

	if (!CanContinue())
	{
		bSucceeded = false;
		Finish();
		return;
	}

	PhaseSeconds += DeltaSeconds;
	UpdateTamer(DeltaSeconds);
	UpdateCreature(DeltaSeconds);
	UpdateCamera(DeltaSeconds);

	const float ClipEnd = 0.02f;
	const bool bClipDone = TamerClip.IsValid() ? GetClipTime() >= TamerClip->GetPlayLength() - ClipEnd : PhaseSeconds > 1.0f;
	switch (Phase)
	{
		case EPhase::Approach:
		{
			// Long enough to stand up, short enough not to run after something it cannot reach.
			const float StandUpSeconds = 0.3f;
			const float LongestApproach = 2.0f;
			const float LungeReach = HoldDistance + GetTravel(GrabAnimation, GrabAnimation != nullptr ? GrabAnimation->GetPlayLength() : 0.0).Size2D() + 15.0f;
			const bool bClose = FVector::Dist2D(Tamer->GetActorLocation(), CreatureSpot) <= LungeReach;
			if ((bClose && PhaseSeconds >= StandUpSeconds) || PhaseSeconds >= LongestApproach)
			{
				SetPhase(EPhase::Grab);
			}
			break;
		}
		case EPhase::Grab:
			if (bClipDone)
			{
				SetPhase(EPhase::Hold);
				OnHeld.Broadcast();
			}
			break;
		case EPhase::Feed:
		case EPhase::ThrownOff:
			if (bClipDone)
			{
				Finish();
			}
			break;
		default:
			break;
	}
}

bool APangeaTamingStruggle::CanContinue() const
{
	return Tamer.IsValid() && Creature.IsValid() && Tamer->IsAlive() && Creature->IsAlive() && Tamer->IsPlayerControlled();
}

void APangeaTamingStruggle::SetPhase(const EPhase NewPhase)
{
	Phase = NewPhase;
	PhaseSeconds = 0.0f;
	TamerStart = Tamer->GetActorTransform();
	CreatureStart = Creature->GetActorTransform();

	switch (Phase)
	{
		case EPhase::Grab:
			Tamer->GetCharacterMovement()->StopMovementImmediately();
			Tamer->GetCharacterMovement()->DisableMovement();

			// Foot placement knows only standing poses and would fold the kneeling legs.
			if (UACFAnimInstance* const Legs = Cast<UACFAnimInstance>(GetAnimInstance(*Tamer)))
			{
				Legs->SetEnableFootIK(false);
			}
			PlayTamer(GrabAnimation, 0.25f);
			break;
		case EPhase::Hold:
			PlayTamer(HoldAnimation, 0.15f, true);
			break;
		case EPhase::Feed:
			HoldYaw = Facing.Yaw;
			FeedYaw = FindFeedingYaw();
			PlayTamer(FeedAnimation, 0.25f);
			if (FoodMesh != nullptr)
			{
				Food->SetStaticMesh(FoodMesh);
				Food->AttachToComponent(Tamer->GetMesh(), FAttachmentTransformRules::SnapToTargetIncludingScale, FoodBone);
				Food->SetRelativeTransform(FoodOffset);
			}
			break;
		case EPhase::ThrownOff:
			PlayTamer(ThrownOffAnimation, 0.12f);
			Jolt(1.0f);
			LetCreatureRun();
			break;
		default:
			break;
	}
}

void APangeaTamingStruggle::ShowRound(const FPangeaStruggleRound& Round)
{
	if (Phase != EPhase::Hold)
	{
		return;
	}

	FVector2D KeyDirection = FVector2D::ZeroVector;
	switch (Round.GetKey())
	{
		case EPangeaStruggleKey::Left:
			KeyDirection = FVector2D(0.0, -1.0);
			break;
		case EPangeaStruggleKey::Right:
			KeyDirection = FVector2D(0.0, 1.0);
			break;
		case EPangeaStruggleKey::Forward:
			KeyDirection = FVector2D(1.0, 0.0);
			break;
		case EPangeaStruggleKey::Back:
			KeyDirection = FVector2D(-1.0, 0.0);
			break;
		default:
			break;
	}

	// The creature pulls away from the key that stops it, harder the longer the tamer waits.
	WantedPull = Round.IsPulling() ? -KeyDirection * (1.6 - Round.GetTimeLeft()) : FVector2D::ZeroVector;

	if (Round.IsPulling() && !bWasPulling)
	{
		PlayTamer(GetPullAnimation(-KeyDirection), 0.15f);
		Jolt(0.35f);
		if (DustEffect != nullptr)
		{
			const FVector Feet = Creature->GetActorLocation() - FVector(0.0, 0.0, Creature->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, DustEffect, Feet);
		}
	}
	bWasPulling = Round.IsPulling();
	if (UAnimInstance* const Legs = GetAnimInstance(*Creature); Legs != nullptr && CreatureMontage.IsValid())
	{
		const float PullRate = 1.35f;
		const float RestRate = 0.8f;
		Legs->Montage_SetPlayRate(CreatureMontage.Get(), bWasPulling ? PullRate : RestRate);
	}

	if (Round.GetHits() > SeenHits)
	{
		// Wrestled back: a push the other way that the spring swings out.
		PullSpeed += KeyDirection * 9.0;
		PlayTamer(HoldAnimation, 0.3f, true);
		Jolt(0.25f);
	}
	else if (Round.GetMisses() > SeenMisses)
	{
		PullSpeed -= KeyDirection * 14.0;
		Jolt(0.8f);
		PlayTamer(FlinchAnimation, 0.1f);

		// The tamer is on the right of a creature that shows its right side.
		CreatureMontage = Play(*Creature, SidewaysYaw > 0.0f ? SnapRightAnimation : SnapLeftAnimation, 0.1f);
	}
	SeenHits = Round.GetHits();
	SeenMisses = Round.GetMisses();
}

void APangeaTamingStruggle::Release(const bool bSuccess)
{
	if (Phase == EPhase::Hold)
	{
		bSucceeded = bSuccess;
		WantedPull = FVector2D::ZeroVector;
		SetPhase(bSuccess ? EPhase::Feed : EPhase::ThrownOff);
	}
}

void APangeaTamingStruggle::UpdateTamer(const float DeltaSeconds)
{
	switch (Phase)
	{
		case EPhase::Approach:
		{
			// Walks with its own animations. The input of the player is locked, hence the force.
			const FVector Ahead = CreatureSpot - Tamer->GetActorLocation();
			const float LungeReach = HoldDistance + GetTravel(GrabAnimation, GrabAnimation != nullptr ? GrabAnimation->GetPlayLength() : 0.0).Size2D();
			if (Ahead.Size2D() > LungeReach)
			{
				Tamer->AddMovementInput(Ahead.GetSafeNormal2D(), 1.0f, true);
			}

			const float TurnSpeed = 10.0f;
			Tamer->SetActorRotation(FMath::RInterpTo(Tamer->GetActorRotation(), Facing, DeltaSeconds, TurnSpeed));
			break;
		}

		case EPhase::Grab:
		{
			// The clip brings its own step. What the approach left over is spread over the time until the hands arrive.
			const float Time = GetClipTime();
			const float Share = FMath::SmoothStep(0.0f, GrabContact, Time);
			const FVector Rest = TamerSpot - TamerStart.GetLocation() - GetTravel(GrabAnimation, GrabAnimation != nullptr ? GrabAnimation->GetPlayLength() : 0.0);
			Place(*Tamer, TamerStart.GetLocation() + GetTravel(GrabAnimation, Time) + Rest * Share, FQuat::Slerp(TamerStart.GetRotation(), Facing.Quaternion(), Share).Rotator());
			break;
		}

		case EPhase::Hold:
		{
			// A flinch is over: hold on again.
			if (TamerClip == FlinchAnimation && GetClipTime() >= FlinchAnimation->GetPlayLength() - 0.1f)
			{
				PlayTamer(HoldAnimation, 0.15f, true);
			}
			Place(*Tamer, TamerSpot, Facing);
			break;
		}

		case EPhase::Feed:
		{
			const float TurnSeconds = 1.2f;
			Facing.Yaw = HoldYaw + FMath::FindDeltaAngleDegrees(HoldYaw, FeedYaw) * FMath::SmoothStep(0.0f, TurnSeconds, PhaseSeconds);
			Place(*Tamer, TamerSpot, Facing);
			Food->SetHiddenInGame(FoodMesh == nullptr || GetClipTime() < FoodShown || GetClipTime() > FoodEaten);
			break;
		}

		case EPhase::ThrownOff:
			Place(*Tamer, TamerStart.GetLocation() + GetTravel(ThrownOffAnimation, GetClipTime()), Facing);
			break;

		default:
			break;
	}
}

void APangeaTamingStruggle::UpdateCreature(const float DeltaSeconds)
{
	switch (Phase)
	{
		case EPhase::Grab:
		{
			const float Time = GetClipTime();
			if (Time < GrabContact)
			{
				break;
			}

			if (!bGrabbed)
			{
				bGrabbed = true;
				CreatureMontage = Play(*Creature, ThrashAnimation, 0.12f, true);
				Jolt(0.7f);
			}

			// Wrenched around into the grip.
			const float WrenchSeconds = 0.3f;
			const float Share = FMath::SmoothStep(GrabContact, GrabContact + WrenchSeconds, Time);
			FTransform Held;
			Held.Blend(CreatureStart, GetHeldTransform(), Share);
			Creature->SetActorLocationAndRotation(Held.GetLocation(), Held.GetRotation());
			break;
		}

		case EPhase::Hold:
		{
			// A soft spring with little damping: it overshoots and swings, which reads as a fight.
			const double Stiffness = 90.0;
			const double Damping = 9.0;
			const float Step = FMath::Min(DeltaSeconds, 0.05f);
			PullSpeed += ((WantedPull - Pull) * Stiffness - PullSpeed * Damping) * Step;
			Pull += PullSpeed * Step;
			Pull = Pull.ClampAxes(-2.0, 2.0);

			const FTransform Held = GetHeldTransform();
			Creature->SetActorLocationAndRotation(Held.GetLocation(), Held.GetRotation());

			// A snap is over: fight on.
			const UAnimInstance* const Anims = GetAnimInstance(*Creature);
			const UAnimSequence* const Snap = SidewaysYaw > 0.0f ? SnapRightAnimation : SnapLeftAnimation;
			if (Anims != nullptr && Snap != nullptr && CreatureMontage.IsValid() && CreatureMontage->GetFirstAnimReference() == Snap
				&& Anims->Montage_GetPosition(CreatureMontage.Get()) >= Snap->GetPlayLength() - 0.1f)
			{
				CreatureMontage = Play(*Creature, ThrashAnimation, 0.1f, true);
			}
			break;
		}

		case EPhase::Feed:
			UpdateFeeding();
			break;

		default:
			break;
	}
}

FTransform APangeaTamingStruggle::GetHeldTransform() const
{
	const USkeletalMeshComponent* const Mesh = Tamer->GetMesh();
	const FVector LeftHand = Mesh->GetSocketLocation(TEXT("hand_l"));
	const FVector RightHand = Mesh->GetSocketLocation(TEXT("hand_r"));

	// From the wrists to the palms.
	const double PalmReach = 8.0;
	FVector Grip = (LeftHand + RightHand) * 0.5 + Facing.Vector() * PalmReach;
	const double Feet = Tamer->GetActorLocation().Z - Tamer->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const double Lift = FMath::Max(0.0, Grip.Z - Feet - GripHeight);

	// The hands turn it, the spring tilts it.
	const FVector Across = (RightHand - LeftHand).GetSafeNormal2D();
	const double HandYaw = Across.IsNearlyZero() ? Facing.Yaw : Across.Rotation().Yaw - 90.0;
	const FRotator Tilt(-Pull.Y * 5.0 * FMath::Sign(SidewaysYaw), HandYaw + SidewaysYaw + Pull.Y * 6.0, -Pull.X * 9.0 * FMath::Sign(SidewaysYaw));

	double Ground = Feet;
	FindGround(Grip, Ground);
	const double HalfHeight = Creature->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	Grip.Z = Ground + GripHeight;

	// Tilts around the grip, so the hands stay on the same spot of its back.
	const FVector GripToMiddle(0.0, 0.0, HalfHeight - GripHeight);

	return FTransform(Tilt, Grip + Tilt.RotateVector(GripToMiddle) + FVector(0.0, 0.0, Lift));
}

void APangeaTamingStruggle::UpdateFeeding()
{
	// Shakes itself loose, steps around and comes to the hand.
	const float LooseSeconds = 0.25f;
	const float ArriveSeconds = 1.7f;
	if (PhaseSeconds < LooseSeconds)
	{
		return;
	}

	if (!bBefriending && CreatureMontage.IsValid() && CreatureMontage->GetFirstAnimReference() != TurnAnimation)
	{
		CreatureMontage = Play(*Creature, TurnAnimation, 0.25f, true);
	}

	const float Share = FMath::SmoothStep(LooseSeconds, ArriveSeconds, PhaseSeconds);
	if (Share >= 1.0f && !bBefriending)
	{
		bBefriending = true;
		CreatureMontage = Play(*Creature, BefriendAnimation, 0.35f, false, BefriendStart);
	}

	// Walks around the tamer and backs off a little, because the straight way would lead through the tamer.
	const FVector Start = CreatureStart.GetLocation() - TamerSpot;
	const double StartYaw = Start.Rotation().Yaw;
	const double Bulge = 35.0 * FMath::Sin(Share * UE_DOUBLE_PI);
	const double Distance = FMath::Lerp(Start.Size2D(), static_cast<double>(FeedDistance), Share) + Bulge;
	const FRotator Direction(0.0, StartYaw + FMath::FindDeltaAngleDegrees(StartYaw, static_cast<double>(FeedYaw)) * Share, 0.0);
	const FVector Spot = TamerSpot + Direction.Vector() * Distance + FVector(0.0, 0.0, Start.Z * (1.0 - Share));
	const FQuat EatRotation = FRotator(0.0f, FeedYaw + 180.0f, 0.0f).Quaternion();
	Place(*Creature, Spot, FQuat::Slerp(CreatureStart.GetRotation(), EatRotation, Share).Rotator());
}

bool APangeaTamingStruggle::FindGround(const FVector& Spot, double& OutHeight) const
{
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PangeaTamingStruggleGround), false, Tamer.Get());
	Query.AddIgnoredActor(Creature.Get());
	const FVector Above(0.0, 0.0, 30.0);
	const FVector Below(0.0, 0.0, 150.0);
	FHitResult Ground;
	do
	{
		if (!GetWorld()->LineTraceSingleByChannel(Ground, Spot + Above, Spot - Below, ECC_Pawn, Query))
		{
			return false;
		}

		// A companion that stands here is not the ground, and neither is a log or a wall that the trace starts in.
		Query.AddIgnoredActor(Ground.GetActor());
	}
	while (Ground.GetActor() != nullptr && (Ground.bStartPenetrating || Cast<APawn>(Ground.GetActor()) != nullptr));

	OutHeight = Ground.ImpactPoint.Z;
	return true;
}

void APangeaTamingStruggle::Place(AACFCharacter& Character, const FVector& Spot, const FRotator& Rotation) const
{
	FVector Location = Spot;
	if (FindGround(Spot, Location.Z))
	{
		// Characters float this far above the ground while they walk.
		const float FloorGap = 2.0f;
		Location.Z += Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + FloorGap;
	}

	Character.SetActorLocationAndRotation(Location, Rotation);
}

UAnimInstance* APangeaTamingStruggle::GetAnimInstance(const AACFCharacter& Character)
{
	return Character.GetMesh() != nullptr ? Character.GetMesh()->GetAnimInstance() : nullptr;
}

UAnimMontage* APangeaTamingStruggle::Play(const AACFCharacter& Character, UAnimSequence* const Animation, const float Blend, const bool bLoop, const float Start) const
{
	UAnimInstance* const AnimInstance = GetAnimInstance(Character);
	if (AnimInstance == nullptr || Animation == nullptr)
	{
		return nullptr;
	}

	const int32 LoopCount = bLoop ? 1000 : 1;
	UAnimMontage* const Montage = AnimInstance->PlaySlotAnimationAsDynamicMontage(Animation, AnimationSlot, Blend, FadeOutSeconds, 1.0f, LoopCount, -1.0f, Start);
	if (FAnimMontageInstance* const Instance = AnimInstance->GetActiveInstanceForMontage(Montage))
	{
		// Without this the clip fades to the standing pose just before the next one begins.
		Instance->bEnableAutoBlendOut = false;
	}

	return Montage;
}

void APangeaTamingStruggle::PlayTamer(UAnimSequence* const Animation, const float Blend, const bool bLoop)
{
	if (Animation != nullptr && (TamerClip != Animation || !bLoop))
	{
		TamerClip = Animation;
		TamerMontage = Play(*Tamer, Animation, Blend, bLoop);
	}
}

float APangeaTamingStruggle::GetClipTime() const
{
	const UAnimInstance* const AnimInstance = GetAnimInstance(*Tamer);
	const UAnimMontage* const Montage = TamerMontage.Get();

	// Something else took the slot: go on by the clock.
	return AnimInstance != nullptr && Montage != nullptr && AnimInstance->Montage_IsActive(Montage) ? AnimInstance->Montage_GetPosition(Montage) : PhaseSeconds;
}

FVector APangeaTamingStruggle::GetTravel(const UAnimSequence* const Animation, const double Time) const
{
	if (Animation == nullptr)
	{
		return FVector::ZeroVector;
	}

	const FVector Travel = Animation->ExtractRootTrackTransform(FAnimExtractContext(Time), nullptr).GetLocation();

	return Facing.RotateVector(Tamer->GetBaseRotationOffset().RotateVector(FVector(Travel.X, Travel.Y, 0.0)));
}

UAnimSequence* APangeaTamingStruggle::GetPullAnimation(const FVector2D& Direction) const
{
	if (FMath::Abs(Direction.X) > FMath::Abs(Direction.Y))
	{
		return Direction.X > 0.0 ? PullForwardAnimation : PullBackAnimation;
	}

	return Direction.Y > 0.0 ? PullRightAnimation : PullLeftAnimation;
}

void APangeaTamingStruggle::LetCreatureRun()
{
	RestoreCreature();
	Creature->StopAnimMontage();
	if (UACFCharacterMovementComponent* const Movement = Creature->GetACFCharacterMovementComponent())
	{
		Movement->SetLocomotionState(ELocomotionState::ESprint);
	}

	AAIController* const Brain = Cast<AAIController>(Creature->GetController());
	UNavigationSystemV1* const Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (Brain == nullptr || Navigation == nullptr)
	{
		return;
	}

	// Away from the tamer if the ground allows it, otherwise to the side.
	const FVector Away = (Creature->GetActorLocation() - Tamer->GetActorLocation()).GetSafeNormal2D();
	for (const float Angle : { 0.0f, 45.0f, -45.0f, 90.0f, -90.0f })
	{
		const FVector Target = Creature->GetActorLocation() + Away.RotateAngleAxis(Angle, FVector::UpVector) * EscapeDistance;
		FNavLocation Reachable;
		const FVector SearchExtent(200.0, 200.0, 500.0);
		if (Navigation->ProjectPointToNavigation(Target, Reachable, SearchExtent)
			&& Brain->MoveToLocation(Reachable.Location) == EPathFollowingRequestResult::RequestSuccessful)
		{
			return;
		}
	}
}

void APangeaTamingStruggle::HandleDamage(const FACFDamageEvent& DamageEvent)
{
	bSucceeded = false;
	Finish();
}

void APangeaTamingStruggle::Finish()
{
	if (Phase == EPhase::Done)
	{
		return;
	}

	Phase = EPhase::Done;
	Food->SetHiddenInGame(true);
	Restore();

	// The camera blends back from this actor, so it has to outlive the scene for a moment.
	const float BlendOutSeconds = 1.0f;
	SetLifeSpan(BlendOutSeconds);
	OnFinished.Broadcast(bSucceeded);
}

void APangeaTamingStruggle::RestoreCreature()
{
	AACFCharacter* const Body = Creature.Get();
	if (Body == nullptr || !bCreatureFrozen)
	{
		return;
	}

	bCreatureFrozen = false;
	Body->SetActorRotation(FRotator(0.0f, Body->GetActorRotation().Yaw, 0.0f));
	if (Body->IsAlive())
	{
		Body->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
}

void APangeaTamingStruggle::Restore()
{
	RestoreCreature();

	if (AACFCharacter* const Body = Creature.Get())
	{
		Body->OnDamageReceived.RemoveDynamic(this, &APangeaTamingStruggle::HandleDamage);
		Body->MoveIgnoreActorRemove(Tamer.Get());
		if (Body->IsAlive() && bTamerFrozen)
		{
			Body->StopAnimMontage();
		}
	}

	// Kept apart from the body: a player whose character is gone needs the controls back too.
	if (AACFPlayerController* const Player = LockedPlayer.Get())
	{
		LockedPlayer = nullptr;
		Player->SetIgnoreMoveInput(false);
		Player->SetIgnoreLookInput(false);
		const float BlendSeconds = 0.7f;
		Player->ClearCameraTargetOverride(BlendSeconds);
	}

	AACFCharacter* const Body = Tamer.Get();
	if (Body == nullptr || !bTamerFrozen)
	{
		return;
	}

	bTamerFrozen = false;
	Body->OnDamageReceived.RemoveDynamic(this, &APangeaTamingStruggle::HandleDamage);
	Body->MoveIgnoreActorRemove(Creature.Get());
	Body->SetActorRotation(FRotator(0.0f, Body->GetActorRotation().Yaw, 0.0f));
	if (UACFAbilitySystemComponent* const Actions = Body->FindComponentByClass<UACFAbilitySystemComponent>())
	{
		Actions->UnlockActionsTrigger();
	}

	if (UACFInteractionComponent* const Interaction = Body->FindComponentByClass<UACFInteractionComponent>())
	{
		Interaction->EnableDetection(true);
	}

	if (UACFAnimInstance* const Legs = Cast<UACFAnimInstance>(GetAnimInstance(*Body)))
	{
		Legs->SetEnableFootIK(true);
	}

	if (Body->IsAlive())
	{
		Body->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		Body->StopAnimMontage();
	}
}

float APangeaTamingStruggle::FindFeedingYaw() const
{
	double Level = 0.0;
	if (!FindGround(TamerSpot, Level))
	{
		return Facing.Yaw;
	}

	FCollisionQueryParams Query(SCENE_QUERY_STAT(PangeaTamingStruggleFeeding), false, Tamer.Get());
	Query.AddIgnoredActor(Creature.Get());
	for (const float Angle : { 0.0f, 35.0f, -35.0f, 70.0f, -70.0f, 105.0f, -105.0f, 150.0f, -150.0f })
	{
		const FVector Direction = FRotator(0.0f, Facing.Yaw + Angle, 0.0f).Vector();
		const double HighestStep = 35.0;
		double Height = 0.0;
		if (!FindGround(TamerSpot + Direction * FeedDistance, Height) || FMath::Abs(Height - Level) > HighestStep)
		{
			continue;
		}

		const float TailRoom = 80.0f;
		const FCollisionShape Body = FCollisionShape::MakeSphere(22.0f);
		const FVector Start(TamerSpot.X, TamerSpot.Y, FMath::Max(Level, Height) + 50.0);
		if (!GetWorld()->SweepTestByChannel(Start, Start + Direction * (FeedDistance + TailRoom), FQuat::Identity, ECC_Pawn, Body, Query))
		{
			return Facing.Yaw + Angle;
		}
	}

	return Facing.Yaw;
}

void APangeaTamingStruggle::PickCameraSide()
{
	// Views across the shoulder and from the front show both faces; the first one with enough room wins.
	const FVector Focus = FMath::Lerp(TamerSpot, CreatureSpot, 0.5) + FVector(0.0, 0.0, 40.0);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PangeaTamingStruggleCamera), false, Tamer.Get());
	Query.AddIgnoredActor(Creature.Get());

	float BestRoom = -1.0f;
	for (const float Angle : { 55.0f, -55.0f, 85.0f, -85.0f, 115.0f, -115.0f, 150.0f, -150.0f })
	{
		const float WantedRoom = 380.0f;
		float Room = WantedRoom;
		for (const float Sway : { -CameraSway, 0.0f, CameraSway })
		{
			const FVector Direction = FRotator(20.0f, Facing.Yaw + Angle + Sway, 0.0f).Vector();
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Focus, Focus + Direction * WantedRoom, ECC_Camera, Query))
			{
				Room = FMath::Min(Room, Hit.Distance);
			}
		}

		if (Room > BestRoom + 1.0f)
		{
			BestRoom = Room;
			CameraYaw = Facing.Yaw + Angle;
		}
	}
}

void APangeaTamingStruggle::UpdateCamera(const float DeltaSeconds)
{
	struct FShot
	{
		float Distance;
		float Height;
		float FieldOfView;
	};

	FShot Shot = { 300.0f, 110.0f, 70.0f };
	if (Phase == EPhase::Hold)
	{
		Shot = { 265.0f, 80.0f, 64.0f };
	}
	else if (Phase == EPhase::Feed)
	{
		Shot = { 310.0f, 50.0f, 66.0f };
	}
	else if (Phase == EPhase::ThrownOff)
	{
		Shot = { 330.0f, 120.0f, 74.0f };
	}

	// A slow sway keeps the picture alive while the bodies stay in one place, and stays where PickCameraSide found room.
	const float SwaySpeed = 0.4f;
	const float BlendSpeed = 2.5f;
	CameraSeconds += DeltaSeconds;
	const float Yaw = CameraYaw + CameraSway * FMath::Sin(SwaySpeed * CameraSeconds);
	CameraDistance = FMath::FInterpTo(CameraDistance, Shot.Distance, DeltaSeconds, BlendSpeed);
	CameraHeight = FMath::FInterpTo(CameraHeight, Shot.Height, DeltaSeconds, BlendSpeed);
	Trauma = FMath::Max(0.0f, Trauma - DeltaSeconds * 1.6f);

	FVector Focus = FMath::Lerp(TamerSpot, CreatureSpot, 0.5) + FVector(0.0, 0.0, 25.0);
	if (Phase == EPhase::Feed)
	{
		// The tamer stands up at the end and must not lose the head.
		const double KneelingHead = 40.0;
		Focus.Z += FMath::Max(0.0, Tamer->GetMesh()->GetSocketLocation(TEXT("head")).Z - TamerSpot.Z - KneelingHead);
	}

	const FVector Wanted = Focus + FRotator(0.0f, Yaw, 0.0f).Vector() * CameraDistance + FVector(0.0, 0.0, CameraHeight);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PangeaTamingStruggleCamera), false, Tamer.Get());
	Query.AddIgnoredActor(Creature.Get());
	FHitResult Hit;
	const FCollisionShape Probe = FCollisionShape::MakeSphere(12.0f);
	const bool bBlocked = GetWorld()->SweepSingleByChannel(Hit, Focus, Wanted, FQuat::Identity, ECC_Camera, Probe, Query);

	const FVector Location = bBlocked && !Hit.bStartPenetrating ? Hit.Location : Wanted;
	FRotator Rotation = (Focus - Location).Rotation();
	const float Shake = FMath::Square(Trauma) * 4.0f;
	const float Time = GetWorld()->GetTimeSeconds() * 14.0f;
	Rotation.Pitch += Shake * FMath::PerlinNoise1D(Time);
	Rotation.Yaw += Shake * FMath::PerlinNoise1D(Time + 31.7f);
	Rotation.Roll += Shake * FMath::PerlinNoise1D(Time + 73.3f) - Pull.Y * 1.5;
	SetActorLocationAndRotation(Location, Rotation);

	// Each jolt also punches the lens in for a moment.
	const float Punch = 6.0f * FMath::Square(Trauma);
	UCameraComponent* const Lens = GetCameraComponent();
	Lens->SetFieldOfView(FMath::FInterpTo(Lens->FieldOfView, Shot.FieldOfView - Punch, DeltaSeconds, 2.0f * BlendSpeed));
}

void APangeaTamingStruggle::Jolt(const float Strength)
{
	Trauma = FMath::Min(1.0f, Trauma + Strength);
	if (APlayerController* const Player = Tamer.IsValid() ? Cast<APlayerController>(Tamer->GetController()) : nullptr)
	{
		const float Seconds = 0.15f + 0.25f * Strength;
		Player->PlayDynamicForceFeedback(Strength, Seconds, true, true, true, true);
	}
}
