#pragma once

#include "CoreMinimal.h"
#include "Actions/ACFActionAbility.h"
#include "Engine/EngineTypes.h"

#include "PangeaChargeAbility.generated.h"

class AACFCharacter;
class APlayerController;
class UCameraShakeBase;
class UDamageType;
class USoundBase;

/**
 * A creature storms straight ahead. It knocks enemies aside, smashes whatever takes charge damage (boulders) and stops at
 * a wall. It uses the creature's own run animation, so it needs no montage. Made for ridden creatures; AI can use it too.
 */
UCLASS()
class PANGEADINOSAURAI_API UPangeaChargeAbility : public UACFActionAbility
{
	GENERATED_BODY()

public:
	UPangeaChargeAbility();

protected:
	virtual void OnActionStarted_Implementation() override;
	virtual void OnActionEnded_Implementation() override;

	/** Speed at full charge. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge", meta = (ClampMin = "0.0", Units = "cm/s"))
	float ChargeSpeed = 1600.0f;

	/** Seconds to reach full speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge", meta = (ClampMin = "0.01", Units = "s"))
	float BuildUpSeconds = 0.5f;

	/** Longest charge, build-up included. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge", meta = (ClampMin = "0.1", Units = "s"))
	float MaxSeconds = 2.2f;

	/** How fast the rider can bend the charge towards the view. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge", meta = (ClampMin = "0.0", Units = "deg/s"))
	float TurnSpeed = 45.0f;

	/** Seconds to brake to a normal run after the charge. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge", meta = (ClampMin = "0.01", Units = "s"))
	float RecoverSeconds = 0.35f;

	/** How far in front of its body the creature hits something. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge", meta = (ClampMin = "0.0", Units = "cm"))
	float Reach = 130.0f;

	/** Share of the speed that is left after something gave way. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SpeedKeptAfterSmash = 0.25f;

	/** Damage to an enemy at full speed; a slower charge hurts less. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge", meta = (ClampMin = "0.0"))
	float Damage = 60.0f;

	/** Damage type for living targets. Things that can be smashed always get UPangeaChargeDamageType. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge")
	TSubclassOf<UDamageType> CreatureDamageType;

	/** Speed a target is thrown with. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge", meta = (ClampMin = "0.0", Units = "cm/s"))
	float KnockbackSpeed = 750.0f;

	/** How much a target flies up while it is thrown. 0 throws it flat, 1 throws it at 45 degrees. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge", meta = (ClampMin = "0.0"))
	float KnockbackLift = 0.35f;

	/** How much wider the camera gets at full speed. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge|Feedback", meta = (ClampMin = "0.0", ClampMax = "60.0", Units = "deg"))
	float ExtraFieldOfView = 16.0f;

	/** Camera shake of an impact. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge|Feedback")
	TSubclassOf<UCameraShakeBase> ImpactShake;

	/** Sound of an impact. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge|Feedback")
	TObjectPtr<USoundBase> ImpactSound;

	/** Real seconds that time nearly stands still on an impact. Single player only. */
	UPROPERTY(EditDefaultsOnly, Category = "Pangea|Charge|Feedback", meta = (ClampMin = "0.0", ClampMax = "0.3", Units = "s"))
	float HitStopSeconds = 0.07f;

private:
	void ScheduleNextStep();
	void Step();

	/** Ends the run. The camera and the hit-stop still finish before the ability does. */
	void BeginRecovery();
	void StepRecovery(double Now);

	/** Hits everything in front of the creature. Returns false when something solid stops the charge. */
	bool HitWhatIsAhead();
	void HitCharacter(AACFCharacter& Victim, const FHitResult& Hit);
	void PlayImpact(const FVector& Location);
	void SetFieldOfView(float Extra);
	void SetHitStop(bool bActive);
	APlayerController* GetRidingPlayer() const;

	TArray<TWeakObjectPtr<AActor>> AlreadyHit;
	FTimerHandle StepTimer;
	FTimerHandle HitStopTimer;
	FVector Direction = FVector::ForwardVector;
	double StartSeconds = 0.0;
	double LastStepSeconds = 0.0;
	double RecoverySeconds = 0.0;
	float Speed = 0.0f;
	float WalkSpeedBefore = 0.0f;
	float FieldOfViewBefore = 0.0f;
	float RecoverySpeed = 0.0f;
	bool bRecovering = false;
	bool bHitStop = false;
};
