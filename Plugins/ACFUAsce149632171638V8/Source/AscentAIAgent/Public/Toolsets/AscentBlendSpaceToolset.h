// Copyright (C) Developed by Insodimension, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "ToolsetRegistry/ToolsetDefinition.h"

#include "AscentBlendSpaceToolset.generated.h"

class UBlendSpace;
class USkeletalMesh;
class USkeleton;

/// Blend Space tools, which Epic's toolsets do not cover: a new 1D or 2D Blend Space asset, the axis ranges and grid of
/// an existing one, and its samples. The axis settings and the sample list are protected on UBlendSpace and the Blend
/// Space editor writes them through its own grid widget, so the generic property tools cannot reach them; and a sample
/// written without the triangulation being rebuilt blends nothing at runtime. These tools go through the same editor
/// API the grid widget uses, and every change ends with the sample data validated and the grid and triangulation
/// resampled.
/// Axis 0 is X (the horizontal axis), axis 1 is Y; a 1D Blend Space has axis 0 only.
/// Sample indices come from Describe and are reordered when a sample is removed, so read them again after a change.
/// Changes are not saved: save with AssetTools.save_assets.
/// All tools return a JSON string: {"status":"success","success":true,...}
/// on success or {"status":"error","success":false,"error":...} on failure.
UCLASS(BlueprintType, Hidden)
class ASCENTAIAGENT_API UAscentBlendSpaceToolset : public UToolsetDefinition
{
    GENERATED_BODY()

public:
    /** Assigns a skeleton only when every sample animation uses that exact skeleton. Validates and resamples; does not save.
     * @param BlendSpace Existing Blend Space or Blend Space 1D.
     * @param Skeleton Skeleton shared by every sample animation.
     */
    UFUNCTION(meta = (AICallable, MutatingTool), Category = "AscentBlendSpace")
    static FString SetSkeleton(UBlendSpace* BlendSpace, USkeleton* Skeleton);

    /**
     * Describes a Blend Space: its class, skeleton, preview mesh, axis count, the settings of each axis, and every
     * sample with its index, animation, position, rate scale, mirroring and length.
     * @param BlendSpace Blend Space or Blend Space 1D, e.g. "/Game/Characters/Wolf/BS_WolfLocomotion.BS_WolfLocomotion".
     * @return JSON with "axes", "samples", "anim_length" and "warnings" (samples the last validation marked invalid).
     */
    UFUNCTION(meta = (AICallable, ReadOnlyTool), Category = "AscentBlendSpace")
    static FString Describe(UBlendSpace* BlendSpace);

    /**
     * Creates an empty Blend Space asset for a skeleton. Configure its axes with SetAxes, then add the animations with
     * EditSample. The axes start at the engine defaults: no name, 0 to 100, 4 grid divisions.
     * @param Skeleton Skeleton the Blend Space and all its samples belong to.
     * @param AssetPath New asset path, e.g. "/Game/Characters/Wolf/BS_WolfLocomotion".
     * @param AxisCount 1 for a Blend Space 1D (one input), 2 for a Blend Space (two inputs).
     * @param PreviewMeshPath Skeletal Mesh the Blend Space editor previews with, e.g.
     *   "/Game/Characters/Wolf/SK_Wolf.SK_Wolf". Pass an empty string for none.
     * @return JSON with the new Blend Space's path, class and axes.
     */
    UFUNCTION(meta = (AICallable, MutatingTool), Category = "AscentBlendSpace")
    static FString CreateBlendSpace(USkeleton* Skeleton, const FString& AssetPath, int32 AxisCount, const FString& PreviewMeshPath);

    /**
     * Sets the axis settings: the name shown on the axis, its range, its grid divisions, and whether samples snap to the
     * grid and the input wraps. The values are written exactly as given; the samples are then validated against the new
     * ranges and the grid is resampled. A sample left outside the range stays in the asset but is reported invalid.
     * @param BlendSpace Blend Space or Blend Space 1D.
     * @param AxesJson JSON array, one object per axis, axis 0 first. Only the fields present are changed; pass an empty
     *   object to leave an axis alone. Fields: "name", "min", "max", "grid_divisions" (1 or more), "snap_to_grid",
     *   "wrap_input". E.g. [{"name": "Speed", "min": 0, "max": 600, "grid_divisions": 3}, {"name": "Direction",
     *   "min": -180, "max": 180, "grid_divisions": 4, "wrap_input": true}].
     * @return JSON with the axes after the edit and the samples the validation marked invalid.
     */
    UFUNCTION(meta = (AICallable, MutatingTool), Category = "AscentBlendSpace")
    static FString SetAxes(UBlendSpace* BlendSpace, const FString& AxesJson);

    /**
     * Adds, edits or removes one sample, then validates and resamples the Blend Space.
     * @param BlendSpace Blend Space or Blend Space 1D.
     * @param Action "add", "set" or "remove".
     * @param SampleIndex Index from Describe for "set" and "remove". Ignored by "add"; pass -1.
     * @param OptionsJson JSON object. "animation" (Anim Sequence path, required by "add"), "x" and "y" (the sample
     *   position; "add" needs them, "set" moves the sample when they are given; a 1D Blend Space takes "x" only),
     *   "rate_scale" (play rate, 0.01 or more), "mirror" (plays the animation through the Blend Space's Mirror Data
     *   Table), "single_frame" and "frame_index" (blend one frame instead of the whole animation).
     *   E.g. {"animation": "/Game/Characters/Wolf/A_WolfRun.A_WolfRun", "x": 400, "y": 0}.
     *   Every value is checked before anything is written: a refused edit leaves the sample as it was.
     * @return JSON with the sample edited, its new index, and the samples after the edit.
     */
    UFUNCTION(meta = (AICallable, MutatingTool), Category = "AscentBlendSpace")
    static FString EditSample(UBlendSpace* BlendSpace, const FString& Action, int32 SampleIndex, const FString& OptionsJson);
};
