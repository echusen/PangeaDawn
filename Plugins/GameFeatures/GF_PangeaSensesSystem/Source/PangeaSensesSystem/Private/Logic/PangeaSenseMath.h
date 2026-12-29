#pragma once

#include "CoreMinimal.h"

#include "Types/PangeaSenseTypes.h"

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
