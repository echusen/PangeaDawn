// Copyright (C) Developed by Insodimension, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "Toolsets/AscentBlendSpaceToolset.h"

#include "Toolsets/AscentToolsetUtils.h"

#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "Animation/BlendSpace1D.h"
#include "BlendSpaceController.h"
#include "Animation/MirrorDataTable.h"
#include "Animation/Skeleton.h"
#include "AssetToolsModule.h"
#include "Engine/SkeletalMesh.h"
#include "Factories/BlendSpaceFactory1D.h"
#include "Factories/BlendSpaceFactoryNew.h"
#include "IAssetTools.h"
#include "Misc/PackageName.h"
#include "ScopedTransaction.h"
#include "UObject/UnrealType.h"

#define LOCTEXT_NAMESPACE "AscentBlendSpaceToolset"

namespace
{
    FString Fail(const FString& Message)
    {
        return FAscentToolsetUtils::MakeErrorResponse(TEXT("[AscentBlendSpace] ") + Message);
    }

    FString EnumName(const UEnum* Enum, int64 Value)
    {
        return Enum ? Enum->GetNameStringByValue(Value) : FString::FromInt(static_cast<int32>(Value));
    }

    /** Same bounds check UBlendSpace uses before it accepts a single-frame sample. */
    bool IsSingleFrameInBounds(const FBlendSample& Sample)
    {
        if (!Sample.bUseSingleFrameForBlending)
        {
            return true;
        }
        if (Sample.Animation && Sample.Animation->IsDataModelValid())
        {
            const int32 NumberOfFrames = Sample.Animation->GetDataModelInterface()->GetNumberOfFrames();
            return Sample.FrameIndexToSample >= 0 && Sample.FrameIndexToSample <= NumberOfFrames;
        }
        return false;
    }

    /** A Blend Space 1D blends on X alone; every other Blend Space blends on X and Y. */
    int32 AxisCountOf(const UBlendSpace* BlendSpace)
    {
        return BlendSpace->IsA<UBlendSpace1D>() ? 1 : 2;
    }

    /**
     * BlendParameters and SampleData are protected on UBlendSpace, so the writes go through their reflection data
     * instead of the animation runtime's internals. The editor API covers everything else.
     */
    FBlendParameter* AxisParameter(UBlendSpace* BlendSpace, int32 AxisIndex)
    {
        const FProperty* Property = FindFProperty<FProperty>(UBlendSpace::StaticClass(), TEXT("BlendParameters"));
        return Property && AxisIndex >= 0 && AxisIndex < Property->ArrayDim
            ? Property->ContainerPtrToValuePtr<FBlendParameter>(BlendSpace, AxisIndex)
            : nullptr;
    }

    FBlendSample* SampleData(UBlendSpace* BlendSpace, int32 SampleIndex)
    {
        const FArrayProperty* Property = CastField<FArrayProperty>(FindFProperty<FProperty>(UBlendSpace::StaticClass(), TEXT("SampleData")));
        if (!Property)
        {
            return nullptr;
        }
        FScriptArrayHelper Samples(Property, Property->ContainerPtrToValuePtr<void>(BlendSpace));
        return Samples.IsValidIndex(SampleIndex) ? reinterpret_cast<FBlendSample*>(Samples.GetElementPtr(SampleIndex)) : nullptr;
    }

    TSharedRef<FJsonObject> AxisSummary(const UBlendSpace* BlendSpace, int32 AxisIndex)
    {
        const FBlendParameter& Parameter = BlendSpace->GetBlendParameter(AxisIndex);
        const FInterpolationParameter& Smoothing = BlendSpace->InterpolationParam[AxisIndex];
        const TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
        Out->SetNumberField(TEXT("axis"), AxisIndex);
        Out->SetStringField(TEXT("input"), AxisIndex == 0 ? TEXT("X") : TEXT("Y"));
        Out->SetStringField(TEXT("name"), Parameter.DisplayName);
        Out->SetNumberField(TEXT("min"), Parameter.Min);
        Out->SetNumberField(TEXT("max"), Parameter.Max);
        Out->SetNumberField(TEXT("grid_divisions"), Parameter.GridNum);
        Out->SetBoolField(TEXT("snap_to_grid"), Parameter.bSnapToGrid);
        Out->SetBoolField(TEXT("wrap_input"), Parameter.bWrapInput);
        // Read-only here: input smoothing is a plain public property, ObjectTools.set_properties reaches it.
        Out->SetNumberField(TEXT("smoothing_time"), Smoothing.InterpolationTime);
        Out->SetStringField(TEXT("smoothing_type"), EnumName(StaticEnum<EFilterInterpolationType>(), Smoothing.InterpolationType.GetValue()));
        return Out;
    }

    TSharedRef<FJsonObject> SampleSummary(const UBlendSpace* BlendSpace, int32 SampleIndex)
    {
        const FBlendSample& Sample = BlendSpace->GetBlendSample(SampleIndex);
        const TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
        Out->SetNumberField(TEXT("index"), SampleIndex);
        Out->SetStringField(TEXT("animation"), Sample.Animation ? Sample.Animation->GetPathName() : FString());
        Out->SetNumberField(TEXT("x"), Sample.SampleValue.X);
        if (AxisCountOf(BlendSpace) > 1)
        {
            Out->SetNumberField(TEXT("y"), Sample.SampleValue.Y);
        }
        Out->SetNumberField(TEXT("rate_scale"), Sample.RateScale);
        Out->SetBoolField(TEXT("mirror"), Sample.bMirror);
        Out->SetBoolField(TEXT("single_frame"), Sample.bUseSingleFrameForBlending);
        if (Sample.bUseSingleFrameForBlending)
        {
            Out->SetNumberField(TEXT("frame_index"), Sample.FrameIndexToSample);
        }
        Out->SetBoolField(TEXT("valid"), Sample.bIsValid != 0);
        Out->SetNumberField(TEXT("length"), Sample.GetSamplePlayLength());
        return Out;
    }

    TArray<TSharedPtr<FJsonValue>> AxisList(const UBlendSpace* BlendSpace)
    {
        TArray<TSharedPtr<FJsonValue>> Out;
        for (int32 AxisIndex = 0; AxisIndex < AxisCountOf(BlendSpace); ++AxisIndex)
        {
            Out.Add(MakeShared<FJsonValueObject>(AxisSummary(BlendSpace, AxisIndex)));
        }
        return Out;
    }

    TArray<TSharedPtr<FJsonValue>> SampleList(const UBlendSpace* BlendSpace)
    {
        TArray<TSharedPtr<FJsonValue>> Out;
        for (int32 SampleIndex = 0; SampleIndex < BlendSpace->GetBlendSamples().Num(); ++SampleIndex)
        {
            Out.Add(MakeShared<FJsonValueObject>(SampleSummary(BlendSpace, SampleIndex)));
        }
        return Out;
    }

    /** What the last validation found wrong, in the same terms as the Blend Space editor. */
    TArray<TSharedPtr<FJsonValue>> WarningList(const UBlendSpace* BlendSpace)
    {
        TArray<TSharedPtr<FJsonValue>> Out;
        for (int32 SampleIndex = 0; SampleIndex < BlendSpace->GetBlendSamples().Num(); ++SampleIndex)
        {
            const FBlendSample& Sample = BlendSpace->GetBlendSample(SampleIndex);
            if (Sample.bIsValid)
            {
                continue;
            }
            FString Reason = TEXT("it is invalid");
            if (!Sample.Animation)
            {
                Reason = TEXT("it has no animation");
            }
            else if (!BlendSpace->IsSampleWithinBounds(Sample.SampleValue))
            {
                Reason = TEXT("its position is outside the axis ranges");
            }
            else if (BlendSpace->IsTooCloseToExistingSamplePoint(Sample.SampleValue, SampleIndex))
            {
                Reason = TEXT("another sample sits on the same position");
            }
            else if (!IsSingleFrameInBounds(Sample))
            {
                Reason = TEXT("its frame_index is outside the animation");
            }
            Out.Add(MakeShared<FJsonValueString>(FString::Printf(TEXT("Sample %d does not blend: %s"), SampleIndex, *Reason)));
        }
        return Out;
    }

    /** Validate and resample, the same closing step the Blend Space editor runs after every edit. */
    void FinishEdit(UBlendSpace* BlendSpace)
    {
        BlendSpace->ValidateSampleData();
        BlendSpace->ResampleData();
        BlendSpace->PostEditChange();
        BlendSpace->MarkPackageDirty();
    }

    /** Reads "x" and "y" over Current. bOutMoved stays false when neither is given. */
    bool ReadSampleValue(const TSharedPtr<FJsonObject>& Options, int32 AxisCount, const FVector& Current, FVector& OutValue,
        bool& bOutMoved, FString& OutError)
    {
        OutValue = Current;
        bOutMoved = false;
        double Number = 0.0;
        if (Options->TryGetNumberField(TEXT("x"), Number))
        {
            OutValue.X = Number;
            bOutMoved = true;
        }
        if (Options->TryGetNumberField(TEXT("y"), Number))
        {
            if (AxisCount < 2 && !FMath::IsNearlyZero(Number))
            {
                OutError = TEXT("This is a Blend Space 1D: it blends on \"x\" alone");
                return false;
            }
            OutValue.Y = Number;
            bOutMoved = true;
        }
        OutValue.Z = 0.0;
        return true;
    }

    /** The sample fields the engine exposes no editor API for. Only the ones the caller gave are set. */
    struct FSampleFields
    {
        TOptional<float> RateScale;
        TOptional<bool> bMirror;
        TOptional<bool> bSingleFrame;
        TOptional<int32> FrameIndex;
    };

    /** Reads and checks the fields before anything is written, so a refused value leaves the sample as it was. */
    bool ReadSampleFields(const TSharedPtr<FJsonObject>& Options, const UBlendSpace* BlendSpace, FSampleFields& OutFields, FString& OutError)
    {
        double Number = 0.0;
        bool bFlag = false;
        if (Options->TryGetNumberField(TEXT("rate_scale"), Number))
        {
            if (Number < 0.01)
            {
                OutError = TEXT("rate_scale must be 0.01 or more");
                return false;
            }
            OutFields.RateScale = static_cast<float>(Number);
        }
        if (Options->TryGetBoolField(TEXT("mirror"), bFlag))
        {
            if (bFlag && !BlendSpace->MirrorDataTable)
            {
                OutError = TEXT("mirror needs the Blend Space's MirrorDataTable; set it with ObjectTools.set_properties first");
                return false;
            }
            OutFields.bMirror = bFlag;
        }
        if (Options->TryGetBoolField(TEXT("single_frame"), bFlag))
        {
            OutFields.bSingleFrame = bFlag;
        }
        if (Options->TryGetNumberField(TEXT("frame_index"), Number))
        {
            if (Number < 0.0)
            {
                OutError = TEXT("frame_index must be 0 or more");
                return false;
            }
            OutFields.FrameIndex = static_cast<int32>(Number);
        }
        return true;
    }

    void ApplySampleFields(FBlendSample& Sample, const FSampleFields& Fields)
    {
        if (Fields.RateScale.IsSet())
        {
            Sample.RateScale = Fields.RateScale.GetValue();
        }
        if (Fields.bMirror.IsSet())
        {
            Sample.bMirror = Fields.bMirror.GetValue();
        }
        if (Fields.bSingleFrame.IsSet())
        {
            Sample.bUseSingleFrameForBlending = Fields.bSingleFrame.GetValue();
        }
        if (Fields.FrameIndex.IsSet())
        {
            Sample.FrameIndexToSample = Fields.FrameIndex.GetValue();
        }
    }

    /** Why AddSample / ReplaceSampleAnimation would refuse this animation, in the words of the Blend Space editor. */
    FString AnimationRefusal(const UBlendSpace* BlendSpace, const UAnimSequence* Animation)
    {
        if (!BlendSpace->IsAnimationCompatibleWithSkeleton(Animation))
        {
            const USkeleton* Skeleton = BlendSpace->GetSkeleton();
            return FString::Printf(TEXT("'%s' uses skeleton '%s'; the Blend Space uses '%s'"), *Animation->GetName(),
                Animation->GetSkeleton() ? *Animation->GetSkeleton()->GetName() : TEXT("none"),
                Skeleton ? *Skeleton->GetName() : TEXT("none"));
        }
        if (!BlendSpace->IsAnimationCompatible(Animation))
        {
            return FString::Printf(TEXT("'%s' is additive in a way this Blend Space does not take"), *Animation->GetName());
        }
        if (BlendSpace->GetNumberOfBlendSamples() > 0 && !BlendSpace->DoesAnimationMatchExistingSamples(Animation))
        {
            return FString::Printf(TEXT("'%s' does not match the additive type of the samples already in the Blend Space"),
                *Animation->GetName());
        }
        return FString();
    }
}

FString UAscentBlendSpaceToolset::Describe(UBlendSpace* BlendSpace)
{
    if (!BlendSpace)
    {
        return Fail(TEXT("BlendSpace is required: a Blend Space or Blend Space 1D"));
    }
    const USkeletalMesh* PreviewMesh = BlendSpace->GetPreviewMesh();
    const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
    Data->SetStringField(TEXT("path"), BlendSpace->GetPathName());
    Data->SetStringField(TEXT("class"), BlendSpace->GetClass()->GetName());
    Data->SetNumberField(TEXT("axis_count"), AxisCountOf(BlendSpace));
    Data->SetStringField(TEXT("skeleton"), BlendSpace->GetSkeleton() ? BlendSpace->GetSkeleton()->GetPathName() : FString());
    Data->SetStringField(TEXT("preview_mesh"), PreviewMesh ? PreviewMesh->GetPathName() : FString());
    Data->SetStringField(TEXT("mirror_data_table"), BlendSpace->MirrorDataTable ? BlendSpace->MirrorDataTable->GetPathName() : FString());
    Data->SetNumberField(TEXT("anim_length"), BlendSpace->AnimLength);
    Data->SetBoolField(TEXT("loop"), BlendSpace->bLoop);
    Data->SetBoolField(TEXT("interpolate_using_grid"), BlendSpace->bInterpolateUsingGrid);
    Data->SetStringField(TEXT("notify_trigger_mode"),
        EnumName(StaticEnum<ENotifyTriggerMode::Type>(), BlendSpace->NotifyTriggerMode.GetValue()));
    Data->SetArrayField(TEXT("axes"), AxisList(BlendSpace));
    Data->SetArrayField(TEXT("samples"), SampleList(BlendSpace));
    Data->SetArrayField(TEXT("warnings"), WarningList(BlendSpace));
    return FAscentToolsetUtils::MakeSuccessResponse(Data);
}

FString UAscentBlendSpaceToolset::CreateBlendSpace(USkeleton* Skeleton, const FString& AssetPath, int32 AxisCount, const FString& PreviewMeshPath)
{
    if (!Skeleton || AssetPath.IsEmpty())
    {
        return Fail(TEXT("Skeleton and AssetPath are required"));
    }
    if (AxisCount != 1 && AxisCount != 2)
    {
        return Fail(TEXT("AxisCount must be 1 (Blend Space 1D) or 2 (Blend Space)"));
    }
    USkeletalMesh* PreviewMesh = nullptr;
    if (!PreviewMeshPath.TrimStartAndEnd().IsEmpty())
    {
        PreviewMesh = LoadObject<USkeletalMesh>(nullptr, *PreviewMeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!PreviewMesh)
        {
            return Fail(FString::Printf(TEXT("'%s' is not a Skeletal Mesh"), *PreviewMeshPath));
        }
    }
    FString PackageName = AssetPath;
    int32 Dot = INDEX_NONE;
    if (PackageName.FindChar(TEXT('.'), Dot))
    {
        PackageName.LeftInline(Dot);
    }
    if (!FPackageName::IsValidLongPackageName(PackageName))
    {
        return Fail(FString::Printf(TEXT("'%s' is not a valid asset path, e.g. \"/Game/Characters/Wolf/BS_WolfLocomotion\""), *AssetPath));
    }
    if (FPackageName::DoesPackageExist(PackageName))
    {
        return Fail(FString::Printf(TEXT("An asset already exists at '%s'"), *PackageName));
    }

    UFactory* Factory = nullptr;
    UClass* AssetClass = nullptr;
    if (AxisCount == 1)
    {
        UBlendSpaceFactory1D* Factory1D = NewObject<UBlendSpaceFactory1D>();
        Factory1D->TargetSkeleton = Skeleton;
        Factory1D->PreviewSkeletalMesh = PreviewMesh;
        Factory = Factory1D;
        AssetClass = UBlendSpace1D::StaticClass();
    }
    else
    {
        UBlendSpaceFactoryNew* Factory2D = NewObject<UBlendSpaceFactoryNew>();
        Factory2D->TargetSkeleton = Skeleton;
        Factory2D->PreviewSkeletalMesh = PreviewMesh;
        Factory = Factory2D;
        AssetClass = UBlendSpace::StaticClass();
    }
    IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>(TEXT("AssetTools")).Get();
    UBlendSpace* BlendSpace = Cast<UBlendSpace>(AssetTools.CreateAsset(FPackageName::GetShortName(PackageName),
        FPackageName::GetLongPackagePath(PackageName), AssetClass, Factory));
    if (!BlendSpace)
    {
        return Fail(TEXT("The Blend Space could not be created. Check the output log"));
    }
    BlendSpace->MarkPackageDirty();

    const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
    Data->SetStringField(TEXT("path"), BlendSpace->GetPathName());
    Data->SetStringField(TEXT("class"), BlendSpace->GetClass()->GetName());
    Data->SetNumberField(TEXT("axis_count"), AxisCountOf(BlendSpace));
    Data->SetArrayField(TEXT("axes"), AxisList(BlendSpace));
    return FAscentToolsetUtils::MakeSuccessResponse(Data);
}

FString UAscentBlendSpaceToolset::SetSkeleton(UBlendSpace* BlendSpace, USkeleton* Skeleton)
{
    if (!BlendSpace || !Skeleton)
    {
        return Fail(TEXT("BlendSpace and Skeleton are required"));
    }
    for (const FBlendSample& Sample : BlendSpace->GetBlendSamples())
    {
        if (!Sample.Animation || Sample.Animation->GetSkeleton() != Skeleton)
        {
            return Fail(TEXT("Every sample animation must use the requested skeleton; no changes were made"));
        }
    }
    const FScopedTransaction Transaction(LOCTEXT("SetSkeleton", "Set Blend Space Skeleton"));
    BlendSpace->Modify();
    BlendSpace->SetSkeleton(Skeleton);
    FinishEdit(BlendSpace);
    return Describe(BlendSpace);
}

FString UAscentBlendSpaceToolset::SetAxes(UBlendSpace* BlendSpace, const FString& AxesJson)
{
    if (!BlendSpace)
    {
        return Fail(TEXT("BlendSpace is required"));
    }
    TArray<TSharedPtr<FJsonValue>> Axes;
    if (!FAscentToolsetUtils::ParseArray(AxesJson, Axes) || Axes.IsEmpty())
    {
        return Fail(TEXT("AxesJson must be a JSON array with one object per axis, e.g. [{\"name\": \"Speed\", \"min\": 0, \"max\": 600}]"));
    }
    const int32 AxisCount = AxisCountOf(BlendSpace);
    if (Axes.Num() > AxisCount)
    {
        return Fail(FString::Printf(TEXT("%s blends on %d axis(es); AxesJson has %d"), *BlendSpace->GetClass()->GetName(),
            AxisCount, Axes.Num()));
    }
    // Read every axis before writing any, so a refused value leaves the asset untouched.
    TArray<FBlendParameter> Wanted;
    TArray<FString> Applied;
    for (int32 AxisIndex = 0; AxisIndex < Axes.Num(); ++AxisIndex)
    {
        const TSharedPtr<FJsonObject>* Fields = nullptr;
        if (!Axes[AxisIndex]->TryGetObject(Fields))
        {
            return Fail(FString::Printf(TEXT("Axis %d is not a JSON object"), AxisIndex));
        }
        FBlendParameter Parameter = BlendSpace->GetBlendParameter(AxisIndex);
        FString Text;
        double Number = 0.0;
        bool bFlag = false;
        if ((*Fields)->TryGetStringField(TEXT("name"), Text))
        {
            Parameter.DisplayName = Text;
        }
        if ((*Fields)->TryGetNumberField(TEXT("min"), Number))
        {
            Parameter.Min = static_cast<float>(Number);
        }
        if ((*Fields)->TryGetNumberField(TEXT("max"), Number))
        {
            Parameter.Max = static_cast<float>(Number);
        }
        if ((*Fields)->TryGetNumberField(TEXT("grid_divisions"), Number))
        {
            Parameter.GridNum = FMath::RoundToInt(Number);
        }
        if ((*Fields)->TryGetBoolField(TEXT("snap_to_grid"), bFlag))
        {
            Parameter.bSnapToGrid = bFlag;
        }
        if ((*Fields)->TryGetBoolField(TEXT("wrap_input"), bFlag))
        {
            Parameter.bWrapInput = bFlag;
        }
        if (Parameter.Max <= Parameter.Min)
        {
            return Fail(FString::Printf(TEXT("Axis %d: max (%g) must be greater than min (%g)"), AxisIndex, Parameter.Max, Parameter.Min));
        }
        if (Parameter.GridNum < 1)
        {
            return Fail(FString::Printf(TEXT("Axis %d: grid_divisions must be 1 or more"), AxisIndex));
        }
        if (!AxisParameter(BlendSpace, AxisIndex))
        {
            return Fail(FString::Printf(TEXT("Axis %d could not be reached through UBlendSpace::BlendParameters"), AxisIndex));
        }
        Wanted.Add(Parameter);
        Applied.Add(FString::Printf(TEXT("axis %d: %s %g to %g in %d"), AxisIndex, *Parameter.DisplayName, Parameter.Min,
            Parameter.Max, Parameter.GridNum));
    }

    const FScopedTransaction Transaction(LOCTEXT("SetAxes", "Set Blend Space Axes"));
    BlendSpace->Modify();
    for (int32 AxisIndex = 0; AxisIndex < Wanted.Num(); ++AxisIndex)
    {
        *AxisParameter(BlendSpace, AxisIndex) = Wanted[AxisIndex];
    }
    FinishEdit(BlendSpace);

    TArray<TSharedPtr<FJsonValue>> AppliedValues;
    for (const FString& Entry : Applied)
    {
        AppliedValues.Add(MakeShared<FJsonValueString>(Entry));
    }
    const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
    Data->SetArrayField(TEXT("applied"), AppliedValues);
    Data->SetArrayField(TEXT("axes"), AxisList(BlendSpace));
    Data->SetArrayField(TEXT("warnings"), WarningList(BlendSpace));
    return FAscentToolsetUtils::MakeSuccessResponse(Data);
}

FString UAscentBlendSpaceToolset::EditSample(UBlendSpace* BlendSpace, const FString& Action, int32 SampleIndex, const FString& OptionsJson)
{
    if (!BlendSpace)
    {
        return Fail(TEXT("BlendSpace is required"));
    }
    TSharedPtr<FJsonObject> Options = MakeShared<FJsonObject>();
    if (!OptionsJson.TrimStartAndEnd().IsEmpty())
    {
        Options = FAscentToolsetUtils::ParseObject(OptionsJson);
        if (!Options.IsValid())
        {
            return Fail(TEXT("OptionsJson is not a valid JSON object"));
        }
    }
    const FString Kind = Action.ToLower();
    if (Kind != TEXT("add") && Kind != TEXT("set") && Kind != TEXT("remove"))
    {
        return Fail(FString::Printf(TEXT("Unknown Action '%s'. Use add, set or remove"), *Action));
    }
    if (Kind != TEXT("add") && !BlendSpace->IsValidBlendSampleIndex(SampleIndex))
    {
        return Fail(FString::Printf(TEXT("No sample at index %d; %s has %d. Read the indices with Describe"), SampleIndex,
            *BlendSpace->GetName(), BlendSpace->GetNumberOfBlendSamples()));
    }

    const int32 AxisCount = AxisCountOf(BlendSpace);
    UAnimSequence* Animation = nullptr;
    FString AnimationPath;
    if (Options->TryGetStringField(TEXT("animation"), AnimationPath) && !AnimationPath.IsEmpty())
    {
        Animation = LoadObject<UAnimSequence>(nullptr, *AnimationPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!Animation)
        {
            return Fail(FString::Printf(TEXT("'%s' is not an Anim Sequence"), *AnimationPath));
        }
        const FString Refusal = AnimationRefusal(BlendSpace, Animation);
        if (!Refusal.IsEmpty())
        {
            return Fail(Refusal);
        }
    }

    UBlendSpaceController* Controller = UBlendSpaceController::Get(BlendSpace);
    if (!Controller)
    {
        return Fail(TEXT("The Blend Space controller is unavailable."));
    }

    if (Kind == TEXT("remove"))
    {
        const FScopedTransaction Transaction(LOCTEXT("RemoveSample", "Remove Blend Space Sample"));
        BlendSpace->Modify();
        if (!Controller->RemoveSample(SampleIndex, false))
        {
            return Fail(FString::Printf(TEXT("Sample %d could not be removed. Check the output log"), SampleIndex));
        }
        FinishEdit(BlendSpace);

        const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
        Data->SetStringField(TEXT("note"), TEXT("Removing a sample reorders the indices; read them again with Describe"));
        Data->SetArrayField(TEXT("samples"), SampleList(BlendSpace));
        Data->SetArrayField(TEXT("warnings"), WarningList(BlendSpace));
        return FAscentToolsetUtils::MakeSuccessResponse(Data);
    }

    const FVector Current = Kind == TEXT("add") ? FVector::ZeroVector : BlendSpace->GetBlendSample(SampleIndex).SampleValue;
    FVector Value = Current;
    bool bMoved = false;
    FString Error;
    if (!ReadSampleValue(Options, AxisCount, Current, Value, bMoved, Error))
    {
        return Fail(Error);
    }
    FSampleFields Fields;
    if (!ReadSampleFields(Options, BlendSpace, Fields, Error))
    {
        return Fail(Error);
    }
    if (Kind == TEXT("add"))
    {
        if (!Animation)
        {
            return Fail(TEXT("add needs \"animation\": the path of an Anim Sequence"));
        }
        if (!bMoved)
        {
            return Fail(AxisCount > 1 ? TEXT("add needs the sample position \"x\" and \"y\"") : TEXT("add needs the sample position \"x\""));
        }
    }
    if (bMoved && BlendSpace->IsTooCloseToExistingSamplePoint(Value, Kind == TEXT("add") ? INDEX_NONE : SampleIndex))
    {
        return Fail(FString::Printf(TEXT("A sample already sits at (%g, %g); the Blend Space takes one animation per position"),
            Value.X, Value.Y));
    }
    // Check the whole result before writing: a refused field must not leave a moved sample behind.
    FBlendSample Candidate = Kind == TEXT("add") ? FBlendSample() : BlendSpace->GetBlendSample(SampleIndex);
    if (Animation)
    {
        Candidate.Animation = Animation;
    }
    Candidate.SampleValue = Value;
    ApplySampleFields(Candidate, Fields);
    if (Fields.FrameIndex.IsSet() && !Candidate.bUseSingleFrameForBlending)
    {
        return Fail(TEXT("frame_index only applies with \"single_frame\": true"));
    }
    if (!IsSingleFrameInBounds(Candidate))
    {
        return Fail(FString::Printf(TEXT("frame_index %d is outside '%s'"), Candidate.FrameIndexToSample,
            Candidate.Animation ? *Candidate.Animation->GetName() : TEXT("the animation")));
    }

    const FScopedTransaction Transaction(LOCTEXT("EditSample", "Edit Blend Space Sample"));
    BlendSpace->Modify();
    int32 EditedIndex = SampleIndex;
    if (Kind == TEXT("add"))
    {
        EditedIndex = Controller->AddAnimationSample(Animation, Value, false);
        if (EditedIndex == INDEX_NONE)
        {
            FinishEdit(BlendSpace);
            return Fail(FString::Printf(TEXT("The Blend Space refused a sample for '%s' at (%g, %g). Check the output log"),
                *Animation->GetName(), Value.X, Value.Y));
        }
    }
    else if (Animation)
    {
        if (!Controller->ReplaceSampleAnimation(EditedIndex, Animation, false))
        {
            FinishEdit(BlendSpace);
            return Fail(FString::Printf(TEXT("The Blend Space refused '%s' for sample %d. Check the output log"),
                *Animation->GetName(), EditedIndex));
        }
    }
    FBlendSample* Edited = SampleData(BlendSpace, EditedIndex);
    if (!Edited)
    {
        FinishEdit(BlendSpace);
        return Fail(FString::Printf(TEXT("Sample %d could not be reached through UBlendSpace::SampleData"), EditedIndex));
    }
    ApplySampleFields(*Edited, Fields);
    if (Kind != TEXT("add") && bMoved && !Controller->MoveSample(EditedIndex, Value, false))
    {
        FinishEdit(BlendSpace);
        return Fail(FString::Printf(TEXT("Sample %d could not move to (%g, %g)"), EditedIndex, Value.X, Value.Y));
    }
    FinishEdit(BlendSpace);

    const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
    Data->SetObjectField(TEXT("sample"), SampleSummary(BlendSpace, EditedIndex));
    Data->SetArrayField(TEXT("samples"), SampleList(BlendSpace));
    Data->SetArrayField(TEXT("warnings"), WarningList(BlendSpace));
    return FAscentToolsetUtils::MakeSuccessResponse(Data);
}

#undef LOCTEXT_NAMESPACE
