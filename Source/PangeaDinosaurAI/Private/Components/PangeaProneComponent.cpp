#include "Components/PangeaProneComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

#include "Actors/ACFCharacter.h"
#include "Animation/ACFAnimInstance.h"
#include "Characters/PDDinosaurBase.h"

UPangeaProneComponent::UPangeaProneComponent()
{
	// Ticks only while prone.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UPangeaProneComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Restore();
	Super::EndPlay(EndPlayReason);
}

void UPangeaProneComponent::ToggleProne()
{
	if (Body.IsValid())
	{
		GetUp();
		return;
	}

	const APlayerController* const Player = Cast<APlayerController>(GetOwner());
	AACFCharacter* const Character = Player != nullptr ? Cast<AACFCharacter>(Player->GetPawn()) : nullptr;
	if (Character == nullptr || Character->IsA<APDDinosaurBase>() || !Character->IsAlive() || !Character->GetCharacterMovement()->IsMovingOnGround()
		|| Player->IsMoveInputIgnored() || Character->GetCurrentMontage() != nullptr)
	{
		return;
	}

	LieDown(*Character);
}

void UPangeaProneComponent::LieDown(AACFCharacter& Character)
{
	UCharacterMovementComponent* const Movement = Character.GetCharacterMovement();
	CrouchedHalfHeightBefore = Movement->GetCrouchedHalfHeight();
	CrouchedSpeedBefore = Movement->MaxWalkSpeedCrouched;
	Body = &Character;
	SecondsFalling = 0.0f;

	// A capsule cannot be lower than its radius, so it has to get thinner first.
	UCapsuleComponent* const Capsule = Character.GetCapsuleComponent();
	Capsule->SetCapsuleSize(CapsuleSize, Capsule->GetUnscaledCapsuleHalfHeight());
	Movement->SetCrouchedHalfHeight(CapsuleSize);
	Movement->MaxWalkSpeedCrouched = CrawlSpeed;
	Character.Crouch();
	Movement->Crouch(false);
	SetFootPlacement(Character, false);

	// The mesh moved together with the capsule. Standing still, nothing else would update its place in the world.
	Character.GetMesh()->UpdateComponentToWorld();

	PlayLoop(IdleAnimation);
	SetComponentTickEnabled(true);
}

void UPangeaProneComponent::GetUp()
{
	AACFCharacter* const Character = Body.Get();
	UCharacterMovementComponent* const Movement = Character->GetCharacterMovement();
	UCapsuleComponent* const Capsule = Character->GetCapsuleComponent();
	const float StandingRadius = Character->GetClass()->GetDefaultObject<ACharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleRadius();
	if (Movement->IsMovingOnGround() && Character->IsCrouched())
	{
		// Grow upwards while the capsule is still thin; the movement component checks the room above.
		const float CrouchedHeight = FMath::Max(CrouchedHalfHeightBefore, StandingRadius);
		Movement->SetCrouchedHalfHeight(CrouchedHeight);
		Movement->Crouch(false);
		if (Capsule->GetUnscaledCapsuleHalfHeight() < CrouchedHeight)
		{
			Movement->SetCrouchedHalfHeight(CapsuleSize);
			return;
		}

		Capsule->SetCapsuleSize(StandingRadius, CrouchedHeight);
	}
	else
	{
		Character->UnCrouch();
	}

	Restore();
}

void UPangeaProneComponent::Restore()
{
	if (AACFCharacter* const Character = Body.Get())
	{
		UCharacterMovementComponent* const Movement = Character->GetCharacterMovement();
		Movement->SetCrouchedHalfHeight(CrouchedHalfHeightBefore);
		Movement->MaxWalkSpeedCrouched = CrouchedSpeedBefore;
		SetFootPlacement(*Character, true);

		if (PlayedMontage.IsValid() && Character->GetMesh()->GetAnimInstance() != nullptr)
		{
			const float BlendSeconds = 0.3f;
			Character->GetMesh()->GetAnimInstance()->Montage_Stop(BlendSeconds, PlayedMontage.Get());
		}
	}

	Body = nullptr;
	PlayedAnimation = nullptr;
	PlayedMontage = nullptr;
	SetComponentTickEnabled(false);
}

void UPangeaProneComponent::SetFootPlacement(const AACFCharacter& Character, const bool bEnabled)
{
	if (UACFAnimInstance* const Legs = Cast<UACFAnimInstance>(Character.GetMesh()->GetAnimInstance()))
	{
		Legs->SetEnableFootIK(bEnabled);
	}
}

void UPangeaProneComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* const ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AACFCharacter* const Character = Body.Get();
	if (Character == nullptr || !Character->IsAlive() || !Character->IsCrouched())
	{
		// The crouch key or a death ended it; the movement component has already resized the capsule.
		Restore();
		return;
	}

	// Falling, mounting and every action with its own animation end the crawl.
	// A small drop is no fall: the thin capsule loses the edges that the standing one rested on.
	const UCharacterMovementComponent& Movement = *Character->GetCharacterMovement();
	const float SmallDropSeconds = 0.4f;
	SecondsFalling = Movement.IsFalling() ? SecondsFalling + DeltaTime : 0.0f;
	const bool bOnGround = Movement.IsMovingOnGround() || (Movement.IsFalling() && SecondsFalling < SmallDropSeconds);
	const bool bControlled = Character->GetController() == GetOwner();
	if (!bControlled || !bOnGround || Character->GetCurrentMontage() != PlayedMontage.Get())
	{
		GetUp();
		return;
	}

	const float Speed = Character->GetVelocity().Size2D();
	const float StandstillSpeed = 5.0f;
	const bool bCrawls = Speed > StandstillSpeed;
	PlayLoop(bCrawls ? CrawlAnimation : IdleAnimation);
	if (bCrawls && PlayedMontage.IsValid())
	{
		Character->GetMesh()->GetAnimInstance()->Montage_SetPlayRate(PlayedMontage.Get(), Speed / CrawlAnimationSpeed);
	}
}

void UPangeaProneComponent::PlayLoop(UAnimSequenceBase* const Animation)
{
	UAnimInstance* const AnimInstance = Body->GetMesh()->GetAnimInstance();
	if (AnimInstance == nullptr || Animation == nullptr || Animation == PlayedAnimation.Get())
	{
		return;
	}

	const float BlendSeconds = 0.35f;
	const int32 LoopCount = 10000;
	PlayedAnimation = Animation;
	PlayedMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(Animation, AnimationSlot, BlendSeconds, BlendSeconds, 1.0f, LoopCount);
}
