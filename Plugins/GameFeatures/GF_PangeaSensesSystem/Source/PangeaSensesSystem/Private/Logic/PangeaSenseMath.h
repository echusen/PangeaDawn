#pragma once

#include "CoreMinimal.h"

#include "Types/PangeaSenseTypes.h"

class USkeletalMesh;
struct FReferenceSkeleton;

/** What the eyes of a creature get of a target at a moment. */
struct FPangeaSightInput
{
	float Distance = 0.0f;
	float SightRange = 2500.0f;

	/** Angle between the creature's view and the target, and its field of view, in degrees. */
	float Angle = 0.0f;
	float FocalHalfAngle = 60.0f;
	float PeripheralHalfAngle = 100.0f;

	/** Share of the target's body that nothing hides, from 0 to 1. */
	float VisibleShare = 1.0f;

	/** Light on the target after the creature's night vision, from 0 to 1. */
	float Light = 1.0f;

	/** Speed of the target in cm/s. */
	float Speed = 0.0f;

	bool bCrouched = false;
	bool bProne = false;

	/** The creature already knows from another sense that someone is there, or searches for them. */
	bool bExpected = false;
};

/** Borders between the belief states. */
struct FPangeaThresholds
{
	float Suspect = 0.2f;
	float Detect = 0.5f;
	float Track = 0.95f;
};

/** Rules of the senses without any world access. Rates are confidence per second. */
namespace PangeaSenseMath
{
	/** Distance at which posture lets a target be seen. */
	float GetVisibleRange(const FPangeaSightInput& Input);

	/** 0 when the target cannot be seen. */
	float GetSightRate(const FPangeaSightInput& Input);

	/** The bone of the head: the one nearest to the root with "head" in its name. INDEX_NONE when there is none. */
	int32 FindHeadBone(const FReferenceSkeleton& Skeleton);

	/** The head and the bones with "neck" in their name that carry it, from the body to the head. Empty without a head. */
	TArray<int32> FindNeck(const FReferenceSkeleton& Skeleton);

	/** Where the head looks in the rest pose, in the space of its bone. Rigs disagree about which axis that is. */
	FVector GetHeadForward(const USkeletalMesh& Mesh, int32 HeadBone, const FQuat& BodyFromMesh);

	/**
	 * How far a head turns towards a target, within the limits of the settings. ToTarget starts at the neck, in the space of
	 * the body. False when the target is behind the creature or nearer than Closest, where the head would only twitch.
	 */
	bool GetLook(const FVector& ToTarget, float Closest, FRotator& OutLook);

	/**
	 * Turn of each of the Bones of a neck that moves a head from Facing to Look; Weight 1 goes all the way. All in the space
	 * of the body.
	 */
	FQuat GetNeckStep(const FVector& Facing, const FRotator& Look, float Weight, int32 Bones);

	/** Distance at which running steps are felt through the ground. Heavy bodies are felt farther. */
	float GetVibrationRange(float SpeciesRange, float BodyRadius);

	/** A calm creature looks up once, and again each time the target has halved its distance. */
	bool IsWorthAGlance(float GlancedFrom, float Distance);

	/**
	 * Unease per second of a timid creature that sees someone within TimidDistance. At 1 it runs. It bears the sight for
	 * Nerve seconds at TimidDistance and for a quarter of that right in front of it.
	 */
	float GetUneaseRate(float Distance, float TimidDistance, float Nerve);

	/**
	 * Confidence that is left in one sense when the target is lost. Enough to search, but only a real sign finds it again:
	 * the word of a companion or a faint sound must not count as seeing.
	 */
	float GetLostConfidence(float Confidence, const FPangeaThresholds& Thresholds);

	/** Distance at which steps are heard. */
	float GetStepNoise(float Speed, bool bCrouched, bool bProne);

	float GetHearingRate(float Distance, float NoiseRange);

	/** A puff grows while the wind carries it away. */
	float GetPuffRadius(float Age);

	/** Strength of a puff that left its source with Strength, from 0 to about 1. */
	float GetPuffStrength(float Strength, float Age);

	/** Scent at Distance from the middle of a puff. */
	float GetScentInPuff(float PuffStrength, float PuffRadius, float Distance);

	/**
	 * Wind as the foliage materials read it. R and G: where the tips bend to, with a length of 1 in the strongest wind.
	 * B and A: how far the gusts have traveled along WindPath, as a share of GustSize. They wrap at 1, where the pattern repeats.
	 */
	FLinearColor GetFoliageWind(const FVector& Wind, const FVector& WindPath);

	/** Nose is how well the creature smells; 1 is a normal animal. */
	float GetSmellRate(float Scent, float Nose);

	/** Highest confidence one sense can reach alone: a noise or a smell never proves where someone is. */
	float GetSenseLimit(EPangeaSense Sense);

	/** Seconds a sense still counts after its last contact. */
	float GetGraceSeconds(EPangeaSense Sense);

	/** The strongest sense, and a little more for every other one that agrees. */
	float Fuse(const FPangeaBelief& Belief);

	EPangeaBeliefState GetNextState(EPangeaBeliefState State, float Confidence, bool bSensed, const FPangeaThresholds& Thresholds);

	/** Danger from 0 to 1. Approach is the speed towards the creature in cm/s, Damage what the target did to it as a share of its health. */
	float GetThreat(const FPangeaBelief& Belief, float Damage, float Approach);
} // namespace PangeaSenseMath
