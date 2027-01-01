#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"

#include "PangeaSensesSubsystem.generated.h"

class AACFCharacter;
class UDirectionalLightComponent;
class UMaterialParameterCollection;
class UNiagaraComponent;
class UPangeaEvidenceComponent;
class UPangeaSensesComponent;
class UPangeaSenseZoneComponent;
struct FPangeaScentPoint;

/** What the place of a target does to the senses of whoever looks for it. */
struct FPangeaPlace
{
	float SightScale = 1.0f;
	float HearingScale = 1.0f;

	/** 0 dark, 1 daylight. */
	float Light = 1.0f;
};

/**
 * The world as creatures sense it: who is there, wind, light, scent, noises and evidence.
 *
 * Scent is real here: every character gives off puffs that drift with the wind, grow and thin out. A creature smells
 * someone when a puff reaches it, and the player's scent vision draws the same puffs. A second, slower trail stays on the
 * ground where the character walked. Clients simulate the scent too, only to draw it.
 */
UCLASS()
class PANGEASENSESSYSTEM_API UPangeaSensesSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Direction the wind blows to; its length is the speed in cm/s. A wind source in the level sets it, otherwise a breeze that slowly turns. */
	UFUNCTION(BlueprintPure, Category = "Pangea|Senses")
	FVector GetWind() const
	{
		return Wind;
	}

	/** Replaces the wind until ClearWind, for example during a storm. */
	UFUNCTION(BlueprintCallable, Category = "Pangea|Senses")
	void SetWind(FVector NewWind);

	UFUNCTION(BlueprintCallable, Category = "Pangea|Senses")
	void ClearWind();

	/**
	 * Strongest scent of Source at Location, from 0 to about 1. OutOrigin is where Source was when it gave off that scent,
	 * so whoever follows it comes to where Source has been, not to where it is.
	 */
	float SmellAt(const AActor& Source, const FVector& Location, FVector& OutOrigin) const;

	/** Farthest distance a scent travels in the current wind. */
	float GetScentReach() const;

	/** The scent of Source in the air, from the oldest point to the body itself. Returns false when there is none. */
	bool GetPlume(const AActor& Source, TArray<FPangeaScentPoint>& OutPoints) const;

	/** True for the character of a player, also while it rides. */
	bool IsHero(const AActor& Character) const;

	/** Everything the surroundings of Target change. Costs one trace to the sun every half second for each target. */
	FPangeaPlace GetPlace(const AActor& Target);

	bool IsSearchAllowed(const FVector& Location) const;

	/**
	 * Next point of Target's scent trail for a creature at From: the newest mark within Reach that is newer than SinceTime.
	 * Returns false when the trail is cold or starts farther away.
	 */
	bool FollowTrail(const AActor& Target, const FVector& From, float Reach, float SinceTime, FVector& OutPoint, float& OutTime) const;

	/** Counts traces against the budget of this frame. Returns false when it is used up. */
	bool UseTraces(int32 Count);

	const TArray<TWeakObjectPtr<AACFCharacter>>& GetCharacters() const
	{
		return Characters;
	}

	const TArray<TWeakObjectPtr<UPangeaSensesComponent>>& GetCreatures() const
	{
		return Creatures;
	}

	const TArray<TWeakObjectPtr<UPangeaEvidenceComponent>>& GetEvidence() const
	{
		return Evidence;
	}

	void AddCreature(UPangeaSensesComponent* Creature);
	void RemoveCreature(UPangeaSensesComponent* Creature);
	void AddZone(UPangeaSenseZoneComponent* Zone);
	void RemoveZone(UPangeaSenseZoneComponent* Zone);
	void AddEvidence(UPangeaEvidenceComponent* Component);
	void RemoveEvidence(UPangeaEvidenceComponent* Component);

protected:
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
	struct FScentMark
	{
		FVector Location = FVector::ZeroVector;
		float Time = 0.0f;
	};

	struct FScentPuff
	{
		FVector Origin = FVector::ZeroVector;

		/** WindPath at the moment the puff was given off. */
		FVector StartPath = FVector::ZeroVector;
		float Time = 0.0f;
		float Strength = 1.0f;

		/** It glides from the old height to the new one, which follows the ground at its present place. */
		double OldHeight = 0.0;
		double Height = 0.0;
		float HeightTime = 0.0f;
	};

	struct FScentPlume
	{
		TArray<FScentPuff> Puffs;
		float HeightTime = 0.0f;
	};

	struct FCachedPlace
	{
		FPangeaPlace Place;
		float Time = -1000.0f;
	};

	void HandleNoise(const UWorld& NoiseWorld, AActor* Source, const FVector& Location, float Range);
	void RefreshCharacters();
	void FindSun();
	void UpdateWind();

	/** Hands the wind to grass, plants, trees and flying leaves. Every frame, so the gusts move smoothly. */
	void UpdateFoliageWind(float DeltaTime);
	void UpdateTrails();
	void UpdateScent();

	/** Scent follows the ground, or it would miss everyone up or down a slope. Only near players, where it matters. */
	void UpdateScentHeights();
	float GetScentStrength(const AACFCharacter& Character) const;
	FVector GetPuffLocation(const FScentPuff& Puff) const;
	float GetSunlight(const AActor& Target) const;

	/** Draws the reach of every sense near the camera, the scent of the player and the wind. For Pangea.Senses.Ranges and Pangea.Senses.Look. */
	void DrawRanges() const;

	TArray<TWeakObjectPtr<AACFCharacter>> Characters;
	TArray<TWeakObjectPtr<UPangeaSensesComponent>> Creatures;
	TArray<TWeakObjectPtr<UPangeaSenseZoneComponent>> Zones;
	TArray<TWeakObjectPtr<UPangeaEvidenceComponent>> Evidence;
	TMap<TWeakObjectPtr<const AActor>, TArray<FScentMark>> Trails;
	TMap<TWeakObjectPtr<const AActor>, FCachedPlace> Places;
	TWeakObjectPtr<const UDirectionalLightComponent> Sun;

	TMap<TWeakObjectPtr<const AActor>, FScentPlume> Scents;
	TArray<TWeakObjectPtr<const AActor>> Heroes;

	FVector Wind = FVector::ZeroVector;

	/** The way the wind has blown since the start. The difference between two moments is how far a puff drifted. */
	FVector WindPath = FVector::ZeroVector;
	bool bWindFixed = false;

	/** The wind the plants show. It follows Wind slowly, or they would snap when a quest changes it. */
	FVector FoliageWind = FVector::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> FoliageWindCollection;

	/** Flies around the camera of the local player. */
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> WindLeaves;

	float SecondsToRefresh = 0.0f;
	uint64 TraceFrame = 0;
	int32 TracesUsed = 0;
	FDelegateHandle NoiseHandle;
};
