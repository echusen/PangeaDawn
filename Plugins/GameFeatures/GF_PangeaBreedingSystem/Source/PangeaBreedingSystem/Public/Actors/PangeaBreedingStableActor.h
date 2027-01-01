// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2024. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PangeaBreedingStableActor.generated.h"

class APawn;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UPangeaBreedingStableComponent;
class USphereComponent;
class USplineComponent;
class UStaticMeshComponent;

/**
 * Placeable breeding stable: a fenced yard with a gate, a nest for the eggs and the component that runs the breeding logic.
 * StableSize drives everything. Scale the actor in the level, or type a size, and the fence, the gate and the breeding zone follow.
 */
UCLASS()
class PANGEABREEDINGSYSTEM_API APangeaBreedingStableActor : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	APangeaBreedingStableActor();

	/** Root scene to move the stable in the editor */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stable")
	TObjectPtr<USceneComponent> Root;

	/** Creatures inside this box can breed. Its size follows StableSize. */
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Stable")
	TObjectPtr<UBoxComponent> BreedingZone;

	/** The logic component that manages breeding */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stable")
	TObjectPtr<UPangeaBreedingStableComponent> StableLogic;

	/** Line that the fence follows. Generated from StableSize and CornerRadius. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stable|Fence")
	TObjectPtr<USplineComponent> FencePath;

	/** Fence posts. Set the mesh here; its pivot is at ground level. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stable|Fence")
	TObjectPtr<UInstancedStaticMeshComponent> Posts;

	/** Rails between the posts and the beam over the gate. Set the mesh here; it lies along X and is stretched to fit. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stable|Fence")
	TObjectPtr<UInstancedStaticMeshComponent> Rails;

	/** The two tall posts of the gate. Set the mesh here; its pivot is at ground level. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stable|Fence")
	TObjectPtr<UInstancedStaticMeshComponent> GatePosts;

	/** The two wings of the gate, made of the same mesh as the rails. They swing inwards and only stop creatures while they are shut. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stable|Gate")
	TObjectPtr<UInstancedStaticMeshComponent> LeftWing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stable|Gate")
	TObjectPtr<UInstancedStaticMeshComponent> RightWing;

	/** Middle of the beam over the gate. X points out of the stable. Attach signs here, and they move with the gate. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stable|Gate")
	TObjectPtr<USceneComponent> GateBeam;

	/** Place on the ground beside the gate, outside of the fence. X points out of the stable. Attach what the player walks up to here. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stable|Gate")
	TObjectPtr<USceneComponent> KeeperSpot;

	/** Where the player can open the stable page. Moves with KeeperSpot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stable|Gate")
	TObjectPtr<USphereComponent> InteractionVolume;

	/** Eggs incubate here. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stable")
	TObjectPtr<UStaticMeshComponent> Nest;

	/** Length and width of the stable. The scale tool in the level changes this value too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stable", meta = (ClampMin = "800.0", Units = "cm"))
	FVector2D StableSize = FVector2D(2000.0, 2000.0);

	/** How round the corners of the fence are. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stable|Fence", meta = (ClampMin = "0.0", Units = "cm"))
	float CornerRadius = 350.0f;

	/** Wanted distance between two posts. It is adjusted a little, so that the posts divide the fence evenly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stable|Fence", meta = (ClampMin = "100.0", Units = "cm"))
	float PostSpacing = 280.0f;

	/** Height of each rail above the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stable|Fence")
	TArray<float> RailHeights = { 60.0f, 125.0f };

	/** Where the gate is along the fence. 0 and 1 are the same place; 0.25 is one side further. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stable|Gate", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GatePosition = 0.0f;

	/** Width of the opening. The largest creature of the stable must fit through. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stable|Gate", meta = (ClampMin = "200.0", Units = "cm"))
	float GateWidth = 650.0f;

	/** Height of the beam over the gate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stable|Gate", meta = (ClampMin = "200.0", Units = "cm"))
	float GateHeight = 520.0f;

	/** How close the player, or a tamed creature on its way through, comes before the gate opens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stable|Gate", meta = (ClampMin = "100.0", Units = "cm"))
	float GateOpenDistance = 450.0f;

	/** Time that the gate needs to swing open or shut. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stable|Gate", meta = (ClampMin = "0.1", Units = "s"))
	float GateSwingSeconds = 0.9f;

	/** True unless the gate is completely shut. */
	UFUNCTION(BlueprintPure, Category = "Stable|Gate")
	bool IsGateOpen() const { return GateSwing > 0.0f || bGateOpening; }

	/** Opens or shuts the gate for whoever stands near it now. Runs by itself several times a second. */
	void UpdateGate();

	/** Fits the zone, the fence, the gate and the nest to the size and the ground, for example after the ground changed. */
	UFUNCTION(CallInEditor, Category = "Stable|Fence")
	void RebuildFence();

	/** Finds the ground below or above Location. Ignores creatures, foliage and the stable itself. */
	bool FindGround(const FVector& Location, FVector& OutGround) const;

#if WITH_EDITOR
	/** The scale tool resizes the stable instead of stretching its meshes. */
	virtual void EditorApplyScale(const FVector& DeltaScale, const FVector* PivotLocation, bool bAltDown, bool bShiftDown, bool bCtrlDown) override;
#endif

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Hangs the wings on the gate posts that exist, also when the fence itself came with the level. */
	void BuildGate();

	/** Moves the wings one step. Runs on a timer until the gate is open or shut. */
	void SwingGate();

	/** Turns the wings to GateSwing and lets them block creatures while they are shut. */
	void PlaceWings();

	/** True when this pawn is allowed to open the gate and is close to it. */
	bool OpensGate(const APawn& Pawn) const;

	/** True while someone stands where the wings would close. */
	bool IsDoorwayBlocked() const;

	/** Location relative to the middle of the gate: X points out of the stable, Y along the opening. */
	FVector ToGate(const FVector& Location) const;

	FTimerHandle GateTimer;
	FTimerHandle SwingTimer;
	static constexpr float SwingStepSeconds = 1.0f / 60.0f;

	/** 0 is shut, 1 is open. */
	float GateSwing = 0.0f;

	bool bGateOpening = false;

	/** Lays FencePath around the stable: a closed rectangle with round corners, starting in the middle of the side that faces X. */
	void UpdateFencePath();

	/** A rail from Start to End, a little longer than the gap so that it overlaps the posts. */
	FTransform MakeRail(const FVector& Start, const FVector& End, float Thickness) const;
};
