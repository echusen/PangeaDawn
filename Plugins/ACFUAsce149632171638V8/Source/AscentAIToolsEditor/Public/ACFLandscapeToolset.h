// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "ACFAIToolsTypes.h"
#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"

#include "ACFLandscapeToolset.generated.h"

class AInstancedFoliageActor;
class ALandscape;
class ALandscapeProxy;
class UFoliageType;
class UInstancedStaticMeshComponent;
class ULandscapeComponent;
class ULandscapeEditLayerBase;
class ULandscapeInfo;
class ULandscapeLayerInfoObject;
class UWorld;
struct FFoliageInfo;

UENUM(BlueprintType)
enum class EACFLandscapeSculptOperation : uint8
{
	Raise,
	Lower,
	Flatten,
	Smooth,
	Ramp
};

UENUM(BlueprintType)
enum class EACFLandscapePaintOperation : uint8
{
	Paint,
	Erase,
	Smooth,
	Set
};

UENUM(BlueprintType)
enum class EACFLandscapeRasterType : uint8
{
	Heightmap,
	Weightmap,
	Visibility
};

/** World-space region used to limit landscape reads and mutations. Extents are half sizes in centimeters. */
USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeRegion
{
	GENERATED_BODY()

	/** Region center in world space. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FVector CenterWorld = FVector::ZeroVector;

	/** Half width and half height in world centimeters. Z is ignored. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FVector ExtentWorld = FVector(1000.0, 1000.0, 0.0);

	/** Clockwise yaw around the world Z axis. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float RotationDegrees = 0.0f;

	/** True rounds the brush influence to an ellipse; false uses a rectangular influence. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bElliptical = true;
};

/** Optional masks combined with the brush falloff. */
USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeMask
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bUseWorldHeight = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float MinWorldHeight = -100000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float MaxWorldHeight = 100000.0f;

	/** Existing weightmap or visibility layer used as a scalar mask. Empty disables the layer mask. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString LayerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float MinLayerValue = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float MaxLayerValue = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bInvert = false;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeComponentInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ObjectPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ProxyPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FIntPoint SectionBase;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FBox WorldBounds = FBox(ForceInit);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString HeightmapTexture;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString CollisionComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> EditLayers;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeEditLayerInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 Index = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Guid;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ClassPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bLocked = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bVisible = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bActive = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bSupportsEditing = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float HeightmapAlpha = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float WeightmapAlpha = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> TargetTypes;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeLayerInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString LayerInfoObject;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bVisibility = false;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ActorPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString LandscapeGuid;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString WorldPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FTransform Transform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FBox LoadedBounds = FBox(ForceInit);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FBox CompleteBounds = FBox(ForceInit);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FIntRect LocalExtent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 ComponentSizeQuads = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 SubsectionSizeQuads = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 NumSubsections = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 LoadedComponentCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 ProxyCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ActiveEditLayer;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FACFLandscapeEditLayerInfo> EditLayers;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FACFLandscapeLayerInfo> TargetLayers;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeLayerUpdate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Landscape;

	/** Exact existing edit layer name. This tool never creates a missing layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString LayerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bMakeActive = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bSetVisible = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bVisible = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bSetLocked = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bLocked = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bSetHeightmapAlpha = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float HeightmapAlpha = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bSetWeightmapAlpha = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float WeightmapAlpha = 1.0f;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeHeightmap
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Landscape;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString EditLayer;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FIntPoint Min = FIntPoint(ForceInit);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FIntPoint Max = FIntPoint(ForceInit);

	/** Local landscape-space height samples (0-65535), row-major from Min to Max inclusive. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<int32> Samples;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FBox WorldBounds = FBox(ForceInit);
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeWeightmap
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Landscape;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString EditLayer;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString LayerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FIntPoint Min = FIntPoint(ForceInit);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FIntPoint Max = FIntPoint(ForceInit);

	/** Local landscape-space uint8 weight samples, row-major from Min to Max inclusive. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<uint8> Samples;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FBox WorldBounds = FBox(ForceInit);
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeRaster
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	EACFLandscapeRasterType Type = EACFLandscapeRasterType::Heightmap;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString LandscapeGuid;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString LayerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FIntPoint Min = FIntPoint(ForceInit);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FIntPoint Max = FIntPoint(ForceInit);

	/** uint16le for heightmaps, uint8 for weights and visibility. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Format;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Base64Samples;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeSculptRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Landscape;

	/** Exact existing, unlocked edit layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString EditLayer;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FACFLandscapeRegion Region;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	EACFLandscapeSculptOperation Operation = EACFLandscapeSculptOperation::Raise;

	/** World-space displacement per sample before falloff and mask. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float AmountWorld = 0.0f;

	/** World Z used by Flatten. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float TargetHeightWorld = 0.0f;

	/** Start and end points used by Ramp; their Z values define the target heights. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FVector RampStartWorld = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FVector RampEndWorld = FVector(1000.0, 0.0, 0.0);

	/** Normalized distance at which influence starts falling toward zero. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float Falloff = 0.5f;

	/** Scales the final influence from 0 to 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float Strength = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FACFLandscapeMask Mask;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapePaintRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Landscape;

	/** Exact existing, unlocked edit layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString EditLayer;

	/** Exact existing paint or visibility target layer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString LayerName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FACFLandscapeRegion Region;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	EACFLandscapePaintOperation Operation = EACFLandscapePaintOperation::Paint;

	/** Normalized 0-1 amount before falloff and mask. Set uses this as the target value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float Amount = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float Falloff = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float Strength = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FACFLandscapeMask Mask;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeOperationReport
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bValid = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bChanged = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString LandscapePath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString EditLayer;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FIntRect LocalRegion;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 AffectedSamples = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 AffectedComponents = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> ModifiedPackages;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> SavedPackages;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> Errors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> Warnings;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFLandscapeSelection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Landscape;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FIntRect LocalExtent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 ComponentCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> ComponentPaths;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFFoliageMeshInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString MeshName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString MeshPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString FoliageTypeName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString FoliageTypePath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ComponentName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ComponentPath;

	/** Editor-owned FFoliageInfo instance array count. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 InternalInstanceCount = 0;

	/** Current HISM instance count reported by the implementation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 ComponentInstanceCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 MatchedInstanceCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 RemovedInstanceCount = 0;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFFoliageActorInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ActorPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Label;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Package;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 MeshEntryCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 InternalInstanceCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FACFFoliageMeshInfo> Meshes;
};

/** Explicit actor, mesh and component filters combined with a world-space ellipse and inclusive Z range. */
USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFFoliageSelection
{
	GENERATED_BODY()

	/** Actor path or label. Empty is accepted only when exactly one instanced foliage actor is loaded. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString Actor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FACFLandscapeRegion Region;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float MinWorldZ = -1000000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	float MaxWorldZ = 1000000.0f;

	/** Exact static mesh names or object paths. Empty means every mesh for inspection; removal requires one or more. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> MeshFilters;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> ExcludedMeshFilters;

	/** Optional exact component names or object paths. Empty means every component. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> ComponentFilters;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> ExcludedComponentFilters;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFFoliageRemovalRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FACFFoliageSelection Selection;

	/** Count and validate only when true. No package or component data is changed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bDryRun = true;

	/** Must be true when bDryRun is false. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bConfirmRemove = false;
};

USTRUCT(BlueprintType)
struct ASCENTAITOOLSEDITOR_API FACFFoliageOperationReport
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bValid = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	bool bDryRun = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	FString ActorPath;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 MatchedInstanceCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	int32 RemovedInstanceCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FACFFoliageMeshInfo> Meshes;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> ModifiedPackages;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> Errors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ACF")
	TArray<FString> Warnings;
};

/**
 * Native Landscape discovery, edit-layer, region, raster, sculpt and paint tools for the editor world.
 * Mutating operations require an existing edit layer, reject locked layers, never create components,
 * wrap changes in an undo transaction and save only packages explicitly requested. Foliage tools use
 * FFoliageInfo::RemoveInstances so editor records and HISM data remain synchronized.
 */
UCLASS(BlueprintType, Hidden)
class ASCENTAITOOLSEDITOR_API UACFLandscapeToolset : public UToolsetDefinition
{
	GENERATED_BODY()

public:
	/** Loaded Landscape actors in the current editor world. */
	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static TArray<FACFLandscapeInfo> ListLandscapes();

	/** Landscape actor path or label. Empty selects the only loaded Landscape. */
	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static FACFLandscapeInfo InspectLandscape(const FString& Landscape);

	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static TArray<FACFLandscapeComponentInfo> ListLandscapeComponents(const FString& Landscape);

	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static TArray<FACFLandscapeEditLayerInfo> ListLandscapeEditLayers(const FString& Landscape);

	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static TArray<FACFLandscapeLayerInfo> ListLandscapeLayers(const FString& Landscape);

	/** Changes flags and alpha on one existing edit layer. Missing layers are an error. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFLandscapeOperationReport SetLandscapeEditLayer(const FACFLandscapeLayerUpdate& Update);

	/** Explicitly adds one edit layer. Sculpt and paint never call this automatically. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFLandscapeOperationReport CreateLandscapeEditLayer(const FString& Landscape, const FString& LayerName, bool bMakeActive);

	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFLandscapeOperationReport RenameLandscapeEditLayer(const FString& Landscape, const FString& LayerName, const FString& NewLayerName);

	/** Destructive layer removal. The caller must explicitly confirm it. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFLandscapeOperationReport DeleteLandscapeEditLayer(const FString& Landscape, const FString& LayerName, bool bConfirmDelete);

	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFLandscapeOperationReport MoveLandscapeEditLayer(const FString& Landscape, const FString& LayerName, int32 DestinationIndex);

	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static FACFLandscapeHeightmap ReadLandscapeHeightmap(const FString& Landscape, const FString& EditLayer, const FACFLandscapeRegion& Region);

	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static FACFLandscapeWeightmap ReadLandscapeWeightmap(const FString& Landscape, const FString& EditLayer, const FString& LayerName, const FACFLandscapeRegion& Region);

	/** Raises, lowers, flattens, smooths or ramps a bounded world-space region. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFLandscapeOperationReport SculptLandscape(const FACFLandscapeSculptRequest& Request);

	/** Paints, erases, smooths or sets one existing weightmap target layer. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFLandscapeOperationReport PaintLandscapeLayer(const FACFLandscapePaintRequest& Request);

	/** Paints, erases, smooths or sets the existing visibility target layer. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFLandscapeOperationReport PaintLandscapeVisibility(const FACFLandscapePaintRequest& Request);

	/** Serializes a bounded height, weight or visibility patch to a base64 raster export. */
	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static FACFLandscapeRaster ExportLandscapeRaster(const FString& Landscape, const FString& EditLayer, EACFLandscapeRasterType Type, const FString& LayerName, const FACFLandscapeRegion& Region);

	/** Imports a raster returned by ExportLandscapeRaster. Dimensions and target layer must match. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFLandscapeOperationReport ImportLandscapeRaster(const FString& Landscape, const FString& EditLayer, const FACFLandscapeRaster& Raster);

	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFLandscapeOperationReport SelectLandscapeRegion(const FString& Landscape, const FACFLandscapeRegion& Region);

	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static FACFLandscapeSelection GetLandscapeSelection(const FString& Landscape);

	/** Saves only Landscape actor/proxy/edit-layer and optional LayerInfo packages; it never calls Save All. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFLandscapeOperationReport SaveLandscapePackages(const FString& Landscape, bool bSaveLayerInfoPackages, bool bAllowWorldPackageSave);

	/** Loaded instanced foliage actors with mesh names and both internal and HISM instance counts. */
	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static TArray<FACFFoliageActorInfo> ListFoliageActors();

	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static FACFFoliageActorInfo InspectFoliageActor(const FString& Actor);

	/** Counts instances matching explicit mesh/component filters, the world-space region and inclusive Z range. */
	UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "ACF")
	static FACFFoliageOperationReport CountFoliageInstances(const FACFFoliageSelection& Selection);

	/** Dry-runs by default. A real removal requires bDryRun=false and bConfirmRemove=true. */
	UFUNCTION(meta = (AICallable), Category = "ACF")
	static FACFFoliageOperationReport RemoveFoliageInstances(const FACFFoliageRemovalRequest& Request);

private:
	static UWorld* GetEditorWorld();
	static ALandscape* FindLandscape(const FString& Landscape, FString& OutError);
	static ALandscape* FindLandscapeChecked(const FString& Landscape);
	static FACFLandscapeInfo BuildLandscapeInfo(ALandscape* Landscape);
	static ULandscapeEditLayerBase* FindEditLayer(ALandscape* Landscape, const FString& LayerName, bool bRequireEditable, FString& OutError);
	static ULandscapeLayerInfoObject* FindTargetLayer(ULandscapeInfo* LandscapeInfo, const FString& LayerName, FString& OutError);
	static ULandscapeLayerInfoObject* FindVisibilityLayer(ULandscapeInfo* LandscapeInfo);
	static bool ComputeLocalBounds(ALandscapeProxy* Proxy, const FACFLandscapeRegion& Region, int32& OutMinX, int32& OutMinY, int32& OutMaxX, int32& OutMaxY, FString& OutError);
	static float ComputeInfluence(const FACFLandscapeRegion& Region, const FVector& WorldPosition, float Falloff, float Strength);
	static bool ComputeMask(ULandscapeInfo* LandscapeInfo, const FGuid& EditLayerGuid, const TArray<uint16>& Heights, int32 MinX, int32 MinY, int32 SizeX, int32 SizeY, const FTransform& LocalToWorld, const FACFLandscapeMask& Mask, TArray<float>& OutMask, FString& OutError);
	static TArray<ULandscapeComponent*> GetComponentsInBounds(ULandscapeInfo* LandscapeInfo, int32 MinX, int32 MinY, int32 MaxX, int32 MaxY);
	static FACFLandscapeOperationReport PaintLandscapeInternal(const FACFLandscapePaintRequest& Request, bool bVisibility);
	static AInstancedFoliageActor* FindFoliageActor(const FString& Actor, FString& OutError);
	static bool MatchesAnyFilter(const FString& Name, const FString& Path, const TArray<FString>& Filters);
	static bool IsInsideFoliageSelection(const FACFFoliageSelection& Selection, const FVector& WorldLocation);
	static bool IsFoliageMeshSelected(const FACFFoliageSelection& Selection, const UFoliageType* FoliageType, const UInstancedStaticMeshComponent* Component);
	static FACFFoliageMeshInfo BuildFoliageMeshInfo(const UFoliageType* FoliageType, const FFoliageInfo& FoliageInfo);
	static FACFFoliageOperationReport EvaluateFoliageSelection(const FACFFoliageSelection& Selection, TMap<FFoliageInfo*, TArray<int32>>& OutInstances, bool bRequireMeshFilters);
	static void AddObjectPackage(UObject* Object, TSet<UPackage*>& Packages);
	static void CollectModifiedPackages(ULandscapeInfo* LandscapeInfo, ALandscape* Landscape, ULandscapeEditLayerBase* EditLayer, ULandscapeLayerInfoObject* TargetLayer, TArray<FString>& OutPackages);
	static void RaiseIfInvalid(const FACFLandscapeOperationReport& Report);
};
