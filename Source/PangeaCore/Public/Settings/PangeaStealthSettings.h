#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "PangeaStealthSettings.generated.h"

/** How well people and creatures see and hear somebody, and how loud things are. Edit it in the Project Settings under Pangea; every value applies at once. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Stealth and Noise"))
class PANGEACORE_API UPangeaStealthSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override
	{
		return TEXT("Pangea");
	}

	/** Slower than this counts as standing still. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "0.0", Units = "cm/s"))
	float WalkSpeed = 60.0f;

	/** Faster than this counts as running. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "0.0", Units = "cm/s"))
	float RunSpeed = 450.0f;

	/** At this speed the steps are as loud as they get. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Pace", meta = (ClampMin = "0.0", Units = "cm/s"))
	float SprintSpeed = 700.0f;

	/** Awareness per second at the edge of sight. 0.2 takes five seconds. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0"))
	float SlowestNoticeRate = 0.2f;

	/** Awareness per second right in front of the eyes. 2 takes half a second. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0"))
	float FastestNoticeRate = 2.0f;

	/** Share of the sight range from which a crouched person is seen. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CrouchedSightRange = 0.7f;

	/** Share of the sight range from which a person lying down is seen. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ProneSightRange = 0.4f;

	/** A crouched person is noticed at this share of the speed. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0"))
	float CrouchedNoticeRate = 0.6f;

	/** A person lying down is noticed at this share of the speed. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0"))
	float ProneNoticeRate = 0.4f;

	/** Somebody who does not move is noticed at this share of the speed. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0"))
	float StandingStillNoticeRate = 0.75f;

	/** Somebody who runs is noticed this many times faster. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Sight", meta = (ClampMin = "0.0"))
	float RunningNoticeRate = 1.4f;

	/** How far the steps of a crouched person are heard. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Steps", meta = (ClampMin = "0.0", Units = "cm"))
	float CrouchedNoise = 220.0f;

	/** How far slow steps are heard. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Steps", meta = (ClampMin = "0.0", Units = "cm"))
	float WalkingNoise = 350.0f;

	/** How far the steps of a sprint are heard. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Steps", meta = (ClampMin = "0.0", Units = "cm"))
	float SprintingNoise = 1300.0f;

	/** Awareness per second from steps right next to the ear. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Steps", meta = (ClampMin = "0.0"))
	float LoudestHearingRate = 1.5f;

	/** How far the hit of an axe or a pickaxe is heard. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Loud Things", meta = (ClampMin = "0.0", Units = "cm"))
	float ChopNoise = 1400.0f;

	/** How far a breaking boulder is heard. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Loud Things", meta = (ClampMin = "0.0", Units = "cm"))
	float SmashNoise = 3500.0f;

	/** How far the impact of a charging creature is heard. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Loud Things", meta = (ClampMin = "0.0", Units = "cm"))
	float ChargeNoise = 2500.0f;

	/** How far a hit in a fight is heard. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Loud Things", meta = (ClampMin = "0.0", Units = "cm"))
	float FightNoise = 1800.0f;

	/** Awareness an enemy keeps after it has given up a fight. 1 is full alarm. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Human Enemies", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SuspicionAfterFight = 0.5f;

	/** Seconds without a sign of the player before an enemy starts to calm down. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Human Enemies", meta = (ClampMin = "0.0", Units = "s"))
	float SecondsBeforeForgetting = 1.0f;

	/** Share of the sight range from which somebody in this posture is seen. */
	float GetSightRangeShare(bool bCrouched, bool bProne) const;

	/** Awareness per second. Closeness is 0 at the edge of sight and 1 right in front of the eyes. */
	float GetNoticeRate(float Closeness, float Speed, bool bCrouched, bool bProne) const;

	/** Distance at which the steps of somebody are heard. Zero for somebody who stands or crawls. */
	float GetStepNoise(float Speed, bool bCrouched, bool bProne) const;

	/** Awareness per second from a noise that carries NoiseRange. */
	float GetHearingRate(float Distance, float NoiseRange) const;
};
