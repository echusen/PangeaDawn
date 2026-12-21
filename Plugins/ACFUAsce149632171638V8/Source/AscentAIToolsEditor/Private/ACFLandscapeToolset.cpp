// Copyright (C) Developed by Pask, Published by Dark Tower Interactive SRL 2026. All Rights Reserved.

#include "ACFLandscapeToolset.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "FoliageType_InstancedStaticMesh.h"
#include "InstancedFoliage.h"
#include "InstancedFoliageActor.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Landscape.h"
#include "LandscapeComponent.h"
#include "LandscapeDataAccess.h"
#include "LandscapeEdit.h"
#include "LandscapeEditLayer.h"
#include "LandscapeInfo.h"
#include "LandscapeLayerInfoObject.h"
#include "LandscapeUtils.h"
#include "Misc/Base64.h"
#include "Misc/PackageName.h"
#include "ScopedTransaction.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

static constexpr int32 MaxLandscapePatchSamples = 16 * 1024 * 1024;

/** ALandscape::GetTargetLayerNames is editor-only and not exported, so read the same list from the LandscapeInfo. */
static TArray<FName> GetLandscapeTargetLayerNames(const ULandscapeInfo* LandscapeInfo)
{
	TArray<FName> Result;
	if (!LandscapeInfo)
	{
		return Result;
	}
	Result.Reserve(LandscapeInfo->Layers.Num());
	for (const FLandscapeInfoLayerSettings& LayerSettings : LandscapeInfo->Layers)
	{
		if (LayerSettings.LayerInfoObj)
		{
			Result.Add(LayerSettings.GetLayerName());
		}
	}
	return Result;
}

UWorld* UACFLandscapeToolset::GetEditorWorld()
{
	return GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
}

ALandscape* UACFLandscapeToolset::FindLandscape(const FString& Landscape, FString& OutError)
{
	UWorld* World = GetEditorWorld();
	if (!World)
	{
		OutError = TEXT("no editor world is loaded");
		return nullptr;
	}

	const FString Wanted = Landscape.TrimStartAndEnd();
	TArray<ALandscape*> Landscapes;
	for (TActorIterator<ALandscape> It(World); It; ++It)
	{
		ALandscape* Candidate = *It;
		if (Candidate)
		{
			Landscapes.Add(Candidate);
		}
	}

	if (!Wanted.IsEmpty())
	{
		for (ALandscape* Candidate : Landscapes)
		{
			if (Candidate->GetPathName().Equals(Wanted, ESearchCase::IgnoreCase)
				|| Candidate->GetName().Equals(Wanted, ESearchCase::IgnoreCase)
				|| Candidate->GetActorLabel().Equals(Wanted, ESearchCase::IgnoreCase))
			{
				return Candidate;
			}
		}
		OutError = FString::Printf(TEXT("Landscape '%s' is not loaded"), *Wanted);
		return nullptr;
	}

	if (Landscapes.Num() == 1)
	{
		return Landscapes[0];
	}

	TArray<FString> Names;
	for (ALandscape* Candidate : Landscapes)
	{
		Names.Add(Candidate->GetActorLabel());
	}
	OutError = Landscapes.IsEmpty()
		? TEXT("no Landscape is loaded in the editor world")
		: FString::Printf(TEXT("multiple Landscapes are loaded; specify one: %s"), *FString::Join(Names, TEXT(", ")));
	return nullptr;
}

ALandscape* UACFLandscapeToolset::FindLandscapeChecked(const FString& Landscape)
{
	FString Error;
	ALandscape* Found = FindLandscape(Landscape, Error);
	if (!Found)
	{
		UKismetSystemLibrary::RaiseScriptError(Error);
	}
	return Found;
}

FACFLandscapeInfo UACFLandscapeToolset::BuildLandscapeInfo(ALandscape* Landscape)
{
	FACFLandscapeInfo Result;
	if (!Landscape)
	{
		return Result;
	}

	ULandscapeInfo* LandscapeInfo = Landscape->GetLandscapeInfo();
	Result.ActorPath = Landscape->GetPathName();
	Result.Label = Landscape->GetActorLabel();
	Result.LandscapeGuid = Landscape->GetLandscapeGuid().ToString(EGuidFormats::DigitsWithHyphens);
	Result.WorldPath = Landscape->GetWorld() ? Landscape->GetWorld()->GetPathName() : FString();
	Result.Transform = Landscape->LandscapeActorToWorld();
	Result.LoadedBounds = Landscape->GetLoadedBounds();
	Result.CompleteBounds = Landscape->GetCompleteBounds();
	Result.ActiveEditLayer = Landscape->GetEditLayerConst(Landscape->GetEditingLayer())
		? Landscape->GetEditLayerConst(Landscape->GetEditingLayer())->GetName().ToString()
		: FString();

	if (LandscapeInfo)
	{
		LandscapeInfo->GetLandscapeExtent(Result.LocalExtent.Min.X, Result.LocalExtent.Min.Y, Result.LocalExtent.Max.X, Result.LocalExtent.Max.Y);
		LandscapeInfo->ForEachLandscapeProxy([&Result](ALandscapeProxy* Proxy)
		{
			if (Proxy)
			{
				++Result.ProxyCount;
				Result.LoadedComponentCount += Proxy->LandscapeComponents.Num();
			}
			return true;
		});
	}

	if (ALandscapeProxy* Proxy = LandscapeInfo ? LandscapeInfo->GetLandscapeProxy() : Landscape)
	{
		Result.ComponentSizeQuads = Proxy->ComponentSizeQuads;
		Result.SubsectionSizeQuads = Proxy->SubsectionSizeQuads;
		Result.NumSubsections = Proxy->NumSubsections;
	}

	const TArray<ULandscapeEditLayerBase*> EditLayers = Landscape->GetEditLayers();
	for (int32 Index = 0; Index < EditLayers.Num(); ++Index)
	{
		const ULandscapeEditLayerBase* EditLayer = EditLayers[Index];
		if (!EditLayer)
		{
			continue;
		}
		FACFLandscapeEditLayerInfo Info;
		Info.Index = Index;
		Info.Name = EditLayer->GetName().ToString();
		Info.Guid = EditLayer->GetGuid().ToString(EGuidFormats::DigitsWithHyphens);
		Info.ClassPath = EditLayer->GetClass()->GetPathName();
		Info.bLocked = EditLayer->IsLocked();
		Info.bVisible = EditLayer->IsVisible();
		Info.bActive = EditLayer->GetGuid() == Landscape->GetEditingLayer();
		Info.bSupportsEditing = EditLayer->SupportsEditingTools();
		Info.HeightmapAlpha = EditLayer->GetAlphaForTargetType(ELandscapeToolTargetType::Heightmap);
		Info.WeightmapAlpha = EditLayer->GetAlphaForTargetType(ELandscapeToolTargetType::Weightmap);
		const ELandscapeToolTargetTypeFlags TargetMask = EditLayer->GetEnabledTargetTypeMask();
		if (EnumHasAnyFlags(TargetMask, ELandscapeToolTargetTypeFlags::Heightmap))
		{
			Info.TargetTypes.Add(TEXT("Heightmap"));
		}
		if (EnumHasAnyFlags(TargetMask, ELandscapeToolTargetTypeFlags::Weightmap))
		{
			Info.TargetTypes.Add(TEXT("Weightmap"));
		}
		if (EnumHasAnyFlags(TargetMask, ELandscapeToolTargetTypeFlags::Visibility))
		{
			Info.TargetTypes.Add(TEXT("Visibility"));
		}
		Result.EditLayers.Add(Info);
	}

	if (LandscapeInfo)
	{
		for (const FName LayerName : GetLandscapeTargetLayerNames(LandscapeInfo))
		{
			ULandscapeLayerInfoObject* LayerInfo = LandscapeInfo->GetLayerInfoByName(LayerName);
			if (!LayerInfo)
			{
				continue;
			}
			FACFLandscapeLayerInfo Info;
			Info.Name = LayerName.ToString();
			Info.LayerInfoObject = LayerInfo->GetPathName();
			Info.bVisibility = UE::Landscape::IsVisibilityLayer(LayerInfo);
			Result.TargetLayers.Add(Info);
		}
	}
	return Result;
}

ULandscapeEditLayerBase* UACFLandscapeToolset::FindEditLayer(ALandscape* Landscape, const FString& LayerName, bool bRequireEditable, FString& OutError)
{
	if (!Landscape)
	{
		OutError = TEXT("Landscape is required");
		return nullptr;
	}

	const FString Wanted = LayerName.TrimStartAndEnd();
	if (Wanted.IsEmpty())
	{
		OutError = TEXT("EditLayer must name an existing layer");
		return nullptr;
	}

	for (ULandscapeEditLayerBase* EditLayer : Landscape->GetEditLayers())
	{
		if (!EditLayer || !EditLayer->GetName().ToString().Equals(Wanted, ESearchCase::IgnoreCase))
		{
			continue;
		}
		if (bRequireEditable && EditLayer->IsLocked())
		{
			OutError = FString::Printf(TEXT("Edit layer '%s' is locked"), *Wanted);
			return nullptr;
		}
		if (bRequireEditable && !EditLayer->SupportsEditingTools())
		{
			OutError = FString::Printf(TEXT("Edit layer '%s' does not support editing tools"), *Wanted);
			return nullptr;
		}
		return EditLayer;
	}

	OutError = FString::Printf(TEXT("Edit layer '%s' does not exist; this tool does not create layers implicitly"), *Wanted);
	return nullptr;
}

ULandscapeLayerInfoObject* UACFLandscapeToolset::FindTargetLayer(ULandscapeInfo* LandscapeInfo, const FString& LayerName, FString& OutError)
{
	if (!LandscapeInfo)
	{
		OutError = TEXT("LandscapeInfo is unavailable");
		return nullptr;
	}
	const FString Wanted = LayerName.TrimStartAndEnd();
	if (Wanted.IsEmpty())
	{
		OutError = TEXT("LayerName is required");
		return nullptr;
	}
	ULandscapeLayerInfoObject* LayerInfo = LandscapeInfo->GetLayerInfoByName(FName(*Wanted));
	if (!LayerInfo)
	{
		OutError = FString::Printf(TEXT("target layer '%s' does not exist"), *Wanted);
	}
	return LayerInfo;
}

ULandscapeLayerInfoObject* UACFLandscapeToolset::FindVisibilityLayer(ULandscapeInfo* LandscapeInfo)
{
	if (!LandscapeInfo)
	{
		return nullptr;
	}
	for (const FName LayerName : GetLandscapeTargetLayerNames(LandscapeInfo))
	{
		ULandscapeLayerInfoObject* LayerInfo = LandscapeInfo->GetLayerInfoByName(LayerName);
		if (LayerInfo && UE::Landscape::IsVisibilityLayer(LayerInfo))
		{
			return LayerInfo;
		}
	}
	return nullptr;
}

TArray<FACFLandscapeInfo> UACFLandscapeToolset::ListLandscapes()
{
	TArray<FACFLandscapeInfo> Result;
	UWorld* World = GetEditorWorld();
	if (!World)
	{
		return Result;
	}
	for (TActorIterator<ALandscape> It(World); It; ++It)
	{
		Result.Add(BuildLandscapeInfo(*It));
	}
	return Result;
}

FACFLandscapeInfo UACFLandscapeToolset::InspectLandscape(const FString& Landscape)
{
	return BuildLandscapeInfo(FindLandscapeChecked(Landscape));
}

TArray<FACFLandscapeComponentInfo> UACFLandscapeToolset::ListLandscapeComponents(const FString& Landscape)
{
	TArray<FACFLandscapeComponentInfo> Result;
	ALandscape* Found = FindLandscapeChecked(Landscape);
	ULandscapeInfo* LandscapeInfo = Found ? Found->GetLandscapeInfo() : nullptr;
	if (!LandscapeInfo)
	{
		UKismetSystemLibrary::RaiseScriptError(TEXT("LandscapeInfo is unavailable"));
		return Result;
	}

	TArray<FString> EditLayerNames;
	for (const ULandscapeEditLayerBase* EditLayer : Found->GetEditLayersConst())
	{
		if (EditLayer)
		{
			EditLayerNames.Add(EditLayer->GetName().ToString());
		}
	}

	LandscapeInfo->ForEachLandscapeProxy([&Result, &EditLayerNames, Found](ALandscapeProxy* Proxy)
	{
		if (!Proxy)
		{
			return true;
		}
		for (ULandscapeComponent* Component : Proxy->LandscapeComponents)
		{
			if (!Component)
			{
				continue;
			}
			FACFLandscapeComponentInfo Info;
			Info.Name = Component->GetName();
			Info.ObjectPath = Component->GetPathName();
			Info.ProxyPath = Proxy->GetPathName();
			Info.SectionBase = Component->GetSectionBase();
			Info.WorldBounds = Component->Bounds.GetBox();
			if (UTexture2D* Heightmap = Component->GetHeightmap(Found->GetEditingLayer()))
			{
				Info.HeightmapTexture = Heightmap->GetPathName();
			}
			if (ULandscapeHeightfieldCollisionComponent* Collision = Component->GetCollisionComponent())
			{
				Info.CollisionComponent = Collision->GetPathName();
			}
			Info.EditLayers = EditLayerNames;
			Result.Add(Info);
		}
		return true;
	});
	return Result;
}

TArray<FACFLandscapeEditLayerInfo> UACFLandscapeToolset::ListLandscapeEditLayers(const FString& Landscape)
{
	return BuildLandscapeInfo(FindLandscapeChecked(Landscape)).EditLayers;
}

TArray<FACFLandscapeLayerInfo> UACFLandscapeToolset::ListLandscapeLayers(const FString& Landscape)
{
	return BuildLandscapeInfo(FindLandscapeChecked(Landscape)).TargetLayers;
}

bool UACFLandscapeToolset::ComputeLocalBounds(ALandscapeProxy* Proxy, const FACFLandscapeRegion& Region, int32& OutMinX, int32& OutMinY, int32& OutMaxX, int32& OutMaxY, FString& OutError)
{
	if (!Proxy)
	{
		OutError = TEXT("Landscape proxy is unavailable");
		return false;
	}
	if (!FMath::IsFinite(Region.CenterWorld.X) || !FMath::IsFinite(Region.CenterWorld.Y)
		|| !FMath::IsFinite(Region.ExtentWorld.X) || !FMath::IsFinite(Region.ExtentWorld.Y)
		|| Region.ExtentWorld.X <= 0.0f || Region.ExtentWorld.Y <= 0.0f)
	{
		OutError = TEXT("Region center and extents must be finite, with positive X and Y extents");
		return false;
	}

	const FTransform WorldToLandscape = Proxy->LandscapeActorToWorld().Inverse();
	const float YawRadians = FMath::DegreesToRadians(Region.RotationDegrees);
	const FVector AxisX(FMath::Cos(YawRadians), FMath::Sin(YawRadians), 0.0);
	const FVector AxisY(-FMath::Sin(YawRadians), FMath::Cos(YawRadians), 0.0);
	const FVector Center = Region.CenterWorld;
	const FVector Corners[] =
	{
		Center + AxisX * Region.ExtentWorld.X + AxisY * Region.ExtentWorld.Y,
		Center + AxisX * Region.ExtentWorld.X - AxisY * Region.ExtentWorld.Y,
		Center - AxisX * Region.ExtentWorld.X + AxisY * Region.ExtentWorld.Y,
		Center - AxisX * Region.ExtentWorld.X - AxisY * Region.ExtentWorld.Y
	};

	float MinX = TNumericLimits<float>::Max();
	float MinY = TNumericLimits<float>::Max();
	float MaxX = TNumericLimits<float>::Lowest();
	float MaxY = TNumericLimits<float>::Lowest();
	for (const FVector& Corner : Corners)
	{
		const FVector Local = WorldToLandscape.TransformPosition(Corner);
		MinX = FMath::Min(MinX, Local.X);
		MinY = FMath::Min(MinY, Local.Y);
		MaxX = FMath::Max(MaxX, Local.X);
		MaxY = FMath::Max(MaxY, Local.Y);
	}
	OutMinX = FMath::FloorToInt(MinX);
	OutMinY = FMath::FloorToInt(MinY);
	OutMaxX = FMath::CeilToInt(MaxX);
	OutMaxY = FMath::CeilToInt(MaxY);

	ULandscapeInfo* LandscapeInfo = Proxy->GetLandscapeInfo();
	FIntRect Extent;
	if (!LandscapeInfo || !LandscapeInfo->GetLandscapeExtent(Extent))
	{
		OutError = TEXT("Landscape extents are unavailable");
		return false;
	}
	if (OutMinX < Extent.Min.X || OutMinY < Extent.Min.Y || OutMaxX > Extent.Max.X || OutMaxY > Extent.Max.Y)
	{
		OutError = FString::Printf(TEXT("Region [%d,%d]..[%d,%d] exceeds Landscape extent [%d,%d]..[%d,%d]"),
			OutMinX, OutMinY, OutMaxX, OutMaxY, Extent.Min.X, Extent.Min.Y, Extent.Max.X, Extent.Max.Y);
		return false;
	}
	const int64 SampleCount = static_cast<int64>(OutMaxX - OutMinX + 1) * static_cast<int64>(OutMaxY - OutMinY + 1);
	if (SampleCount <= 0 || SampleCount > MaxLandscapePatchSamples)
	{
		OutError = FString::Printf(TEXT("Region contains %lld samples; limit is %d"), SampleCount, MaxLandscapePatchSamples);
		return false;
	}
	return true;
}

float UACFLandscapeToolset::ComputeInfluence(const FACFLandscapeRegion& Region, const FVector& WorldPosition, float Falloff, float Strength)
{
	const FRotator Rotation(0.0f, Region.RotationDegrees, 0.0f);
	const FVector Delta = Rotation.UnrotateVector(WorldPosition - Region.CenterWorld);
	const float NormX = FMath::Abs(Delta.X) / FMath::Max(Region.ExtentWorld.X, 1.0f);
	const float NormY = FMath::Abs(Delta.Y) / FMath::Max(Region.ExtentWorld.Y, 1.0f);
	const float Distance = Region.bElliptical
		? FMath::Sqrt(FMath::Square(NormX) + FMath::Square(NormY))
		: FMath::Max(NormX, NormY);
	if (Distance > 1.0f)
	{
		return 0.0f;
	}
	const float FalloffStart = FMath::Clamp(Falloff, 0.0f, 0.999f);
	const float FalloffValue = Distance <= FalloffStart || FalloffStart >= 1.0f
		? 1.0f
		: 1.0f - FMath::SmoothStep(0.0f, 1.0f, (Distance - FalloffStart) / (1.0f - FalloffStart));
	return FMath::Clamp(FalloffValue * Strength, 0.0f, 1.0f);
}

TArray<ULandscapeComponent*> UACFLandscapeToolset::GetComponentsInBounds(ULandscapeInfo* LandscapeInfo, int32 MinX, int32 MinY, int32 MaxX, int32 MaxY)
{
	TArray<ULandscapeComponent*> Result;
	if (!LandscapeInfo)
	{
		return Result;
	}
	TSet<ULandscapeComponent*> Components;
	LandscapeInfo->GetComponentsInRegion(MinX, MinY, MaxX, MaxY, Components, true);
	Result.Reserve(Components.Num());
	for (ULandscapeComponent* Component : Components)
	{
		if (Component)
		{
			Result.Add(Component);
		}
	}
	Result.Sort([](const ULandscapeComponent& A, const ULandscapeComponent& B) { return A.GetPathName() < B.GetPathName(); });
	return Result;
}

bool UACFLandscapeToolset::ComputeMask(ULandscapeInfo* LandscapeInfo, const FGuid& EditLayerGuid, const TArray<uint16>& Heights, int32 MinX, int32 MinY, int32 SizeX, int32 SizeY, const FTransform& LocalToWorld, const FACFLandscapeMask& Mask, TArray<float>& OutMask, FString& OutError)
{
	const int32 SampleCount = SizeX * SizeY;
	if (Heights.Num() != SampleCount)
	{
		OutError = TEXT("height input does not cover the requested region");
		return false;
	}

	ULandscapeLayerInfoObject* MaskLayer = nullptr;
	TArray<uint8> WeightData;
	if (!Mask.LayerName.TrimStartAndEnd().IsEmpty())
	{
		MaskLayer = FindTargetLayer(LandscapeInfo, Mask.LayerName, OutError);
		if (!MaskLayer)
		{
			return false;
		}
		WeightData.AddZeroed(SampleCount);
		FLandscapeEditDataInterface ReadInterface(LandscapeInfo, EditLayerGuid);
		int32 ReadMinX = MinX;
		int32 ReadMinY = MinY;
		int32 ReadMaxX = MinX + SizeX - 1;
		int32 ReadMaxY = MinY + SizeY - 1;
		ReadInterface.GetWeightData(MaskLayer, ReadMinX, ReadMinY, ReadMaxX, ReadMaxY, WeightData.GetData(), 0);
	}

	OutMask.SetNum(SampleCount);
	for (int32 Y = 0; Y < SizeY; ++Y)
	{
		for (int32 X = 0; X < SizeX; ++X)
		{
			const int32 Index = Y * SizeX + X;
			float Value = 1.0f;
			const FVector WorldPosition = LocalToWorld.TransformPosition(
				FVector(MinX + X, MinY + Y, LandscapeDataAccess::GetLocalHeight(Heights[Index])));
			if (Mask.bUseWorldHeight
				&& (WorldPosition.Z < FMath::Min(Mask.MinWorldHeight, Mask.MaxWorldHeight)
					|| WorldPosition.Z > FMath::Max(Mask.MinWorldHeight, Mask.MaxWorldHeight)))
			{
				Value = 0.0f;
			}
			if (Value > 0.0f && MaskLayer)
			{
				const float LayerValue = static_cast<float>(WeightData[Index]) / 255.0f;
				if (LayerValue < FMath::Min(Mask.MinLayerValue, Mask.MaxLayerValue)
					|| LayerValue > FMath::Max(Mask.MinLayerValue, Mask.MaxLayerValue))
				{
					Value = 0.0f;
				}
			}
			OutMask[Index] = Mask.bInvert ? 1.0f - Value : Value;
		}
	}
	return true;
}

void UACFLandscapeToolset::AddObjectPackage(UObject* Object, TSet<UPackage*>& Packages)
{
	if (Object && Object->GetOutermost() && !Object->GetOutermost()->HasAnyFlags(RF_Transient))
	{
		Packages.Add(Object->GetOutermost());
	}
}

void UACFLandscapeToolset::CollectModifiedPackages(ULandscapeInfo* LandscapeInfo, ALandscape* Landscape, ULandscapeEditLayerBase* EditLayer, ULandscapeLayerInfoObject* TargetLayer, TArray<FString>& OutPackages)
{
	TSet<UPackage*> Packages;
	AddObjectPackage(Landscape, Packages);
	AddObjectPackage(EditLayer, Packages);
	AddObjectPackage(TargetLayer, Packages);
	if (LandscapeInfo)
	{
		LandscapeInfo->ForEachLandscapeProxy([&Packages](ALandscapeProxy* Proxy)
		{
			AddObjectPackage(Proxy, Packages);
			return true;
		});
		for (UPackage* Package : LandscapeInfo->GetModifiedPackages())
		{
			AddObjectPackage(Package, Packages);
		}
	}
	for (UPackage* Package : Packages)
	{
		OutPackages.Add(Package->GetName());
	}
	OutPackages.Sort();
}

void UACFLandscapeToolset::RaiseIfInvalid(const FACFLandscapeOperationReport& Report)
{
	if (!Report.bValid && !Report.Errors.IsEmpty())
	{
		UKismetSystemLibrary::RaiseScriptError(FString::Join(Report.Errors, TEXT("\n")));
	}
}

FACFLandscapeOperationReport UACFLandscapeToolset::SetLandscapeEditLayer(const FACFLandscapeLayerUpdate& Update)
{
	FACFLandscapeOperationReport Report;
	Report.bValid = true;
	FString Error;
	ALandscape* Landscape = FindLandscape(Update.Landscape, Error);
	ULandscapeEditLayerBase* EditLayer = Landscape ? FindEditLayer(Landscape, Update.LayerName, false, Error) : nullptr;
	if (!Landscape || !EditLayer)
	{
		Report.bValid = false;
		Report.Errors.Add(Error);
		RaiseIfInvalid(Report);
		return Report;
	}
	Report.LandscapePath = Landscape->GetPathName();
	Report.EditLayer = EditLayer->GetName().ToString();

	const bool bCanUnlockOnly = EditLayer->IsLocked() && Update.bSetLocked && !Update.bLocked
		&& !Update.bMakeActive && !Update.bSetVisible && !Update.bSetHeightmapAlpha && !Update.bSetWeightmapAlpha;
	if (EditLayer->IsLocked() && !bCanUnlockOnly)
	{
		Report.bValid = false;
		Report.Errors.Add(FString::Printf(TEXT("Edit layer '%s' is locked; unlock it in a separate call"), *Report.EditLayer));
		RaiseIfInvalid(Report);
		return Report;
	}
	if (Update.bSetHeightmapAlpha && (Update.HeightmapAlpha < -1.0f || Update.HeightmapAlpha > 1.0f))
	{
		Report.bValid = false;
		Report.Errors.Add(TEXT("HeightmapAlpha must be between -1 and 1"));
	}
	if (Update.bSetWeightmapAlpha && (Update.WeightmapAlpha < 0.0f || Update.WeightmapAlpha > 1.0f))
	{
		Report.bValid = false;
		Report.Errors.Add(TEXT("WeightmapAlpha must be between 0 and 1"));
	}
	if (!Report.bValid)
	{
		RaiseIfInvalid(Report);
		return Report;
	}

	FScopedTransaction Transaction(FText::FromString(TEXT("Edit Landscape Layer State")));
	Landscape->Modify();
	EditLayer->Modify();
	if (Update.bSetVisible)
	{
		EditLayer->SetVisible(Update.bVisible, true);
	}
	if (Update.bSetHeightmapAlpha)
	{
		EditLayer->SetAlphaForTargetType(ELandscapeToolTargetType::Heightmap, Update.HeightmapAlpha, true, EPropertyChangeType::ValueSet);
	}
	if (Update.bSetWeightmapAlpha)
	{
		EditLayer->SetAlphaForTargetType(ELandscapeToolTargetType::Weightmap, Update.WeightmapAlpha, true, EPropertyChangeType::ValueSet);
	}
	if (Update.bMakeActive)
	{
		Landscape->SetEditingLayer(EditLayer->GetGuid());
	}
	if (Update.bSetLocked)
	{
		EditLayer->SetLocked(Update.bLocked, true);
	}
	Landscape->MarkPackageDirty();
	CollectModifiedPackages(Landscape->GetLandscapeInfo(), Landscape, EditLayer, nullptr, Report.ModifiedPackages);
	Report.bChanged = true;
	return Report;
}

FACFLandscapeOperationReport UACFLandscapeToolset::CreateLandscapeEditLayer(const FString& LandscapeName, const FString& LayerName, bool bMakeActive)
{
	FACFLandscapeOperationReport Report;
	Report.bValid = true;
	FString Error;
	ALandscape* Landscape = FindLandscape(LandscapeName, Error);
	const FString Name = LayerName.TrimStartAndEnd();
	if (!Landscape)
	{
		Report.Errors.Add(Error);
	}
	else if (Name.IsEmpty())
	{
		Report.Errors.Add(TEXT("LayerName is required"));
	}
	else if (!Landscape->IsLayerNameUnique(FName(*Name)))
	{
		Report.Errors.Add(FString::Printf(TEXT("Edit layer '%s' already exists"), *Name));
	}
	else if (Landscape->IsMaxLayersReached())
	{
		Report.Errors.Add(TEXT("Landscape maximum edit layer count has been reached"));
	}
	if (!Report.Errors.IsEmpty())
	{
		Report.bValid = false;
		RaiseIfInvalid(Report);
		return Report;
	}

	FScopedTransaction Transaction(FText::FromString(TEXT("Create Landscape Edit Layer")));
	Landscape->Modify();
	const int32 Index = Landscape->CreateLayer(FName(*Name));
	if (Index == INDEX_NONE)
	{
		Report.bValid = false;
		Report.Errors.Add(TEXT("Landscape rejected the edit layer creation"));
		RaiseIfInvalid(Report);
		return Report;
	}
	ULandscapeEditLayerBase* EditLayer = Landscape->GetEditLayer(Index);
	if (bMakeActive && EditLayer)
	{
		Landscape->SetEditingLayer(EditLayer->GetGuid());
	}
	Landscape->MarkPackageDirty();
	CollectModifiedPackages(Landscape->GetLandscapeInfo(), Landscape, EditLayer, nullptr, Report.ModifiedPackages);
	Report.bValid = EditLayer != nullptr;
	Report.bChanged = EditLayer != nullptr;
	Report.LandscapePath = Landscape->GetPathName();
	Report.EditLayer = Name;
	if (!Report.bValid)
	{
		Report.Errors.Add(TEXT("layer was created but could not be resolved"));
		RaiseIfInvalid(Report);
	}
	return Report;
}

FACFLandscapeOperationReport UACFLandscapeToolset::RenameLandscapeEditLayer(const FString& LandscapeName, const FString& LayerName, const FString& NewLayerName)
{
	FACFLandscapeOperationReport Report;
	Report.bValid = true;
	FString Error;
	ALandscape* Landscape = FindLandscape(LandscapeName, Error);
	ULandscapeEditLayerBase* EditLayer = Landscape ? FindEditLayer(Landscape, LayerName, true, Error) : nullptr;
	const FString NewName = NewLayerName.TrimStartAndEnd();
	if (!Landscape || !EditLayer || NewName.IsEmpty() || !Landscape->IsLayerNameUnique(FName(*NewName)))
	{
		Report.bValid = false;
		Report.Errors.Add(!Error.IsEmpty() ? Error : TEXT("NewLayerName must be non-empty and unique"));
		RaiseIfInvalid(Report);
		return Report;
	}
	FScopedTransaction Transaction(FText::FromString(TEXT("Rename Landscape Edit Layer")));
	Landscape->Modify();
	EditLayer->SetName(FName(*NewName), true);
	Landscape->MarkPackageDirty();
	Report.LandscapePath = Landscape->GetPathName();
	Report.EditLayer = NewName;
	Report.bChanged = true;
	CollectModifiedPackages(Landscape->GetLandscapeInfo(), Landscape, EditLayer, nullptr, Report.ModifiedPackages);
	return Report;
}

FACFLandscapeOperationReport UACFLandscapeToolset::DeleteLandscapeEditLayer(const FString& LandscapeName, const FString& LayerName, bool bConfirmDelete)
{
	FACFLandscapeOperationReport Report;
	Report.bValid = true;
	FString Error;
	ALandscape* Landscape = FindLandscape(LandscapeName, Error);
	ULandscapeEditLayerBase* EditLayer = Landscape ? FindEditLayer(Landscape, LayerName, true, Error) : nullptr;
	if (!bConfirmDelete)
	{
		Report.Errors.Add(TEXT("bConfirmDelete must be true"));
	}
	if (!Landscape || !EditLayer)
	{
		Report.Errors.Add(Error);
	}
	else if (Landscape->GetEditLayersConst().Num() <= 1)
	{
		Report.Errors.Add(TEXT("the last edit layer cannot be deleted"));
	}
	if (!Report.Errors.IsEmpty())
	{
		Report.bValid = false;
		RaiseIfInvalid(Report);
		return Report;
	}
	const int32 Index = Landscape->GetLayerIndex(EditLayer->GetGuid());
	FScopedTransaction Transaction(FText::FromString(TEXT("Delete Landscape Edit Layer")));
	Landscape->Modify();
	const bool bDeleted = Landscape->DeleteLayer(Index);
	Landscape->MarkPackageDirty();
	Report.bValid = bDeleted;
	Report.bChanged = bDeleted;
	Report.LandscapePath = Landscape->GetPathName();
	Report.EditLayer = LayerName;
	if (!bDeleted)
	{
		Report.Errors.Add(TEXT("Landscape rejected the edit layer deletion"));
	}
	CollectModifiedPackages(Landscape->GetLandscapeInfo(), Landscape, nullptr, nullptr, Report.ModifiedPackages);
	RaiseIfInvalid(Report);
	return Report;
}

FACFLandscapeOperationReport UACFLandscapeToolset::MoveLandscapeEditLayer(const FString& LandscapeName, const FString& LayerName, int32 DestinationIndex)
{
	FACFLandscapeOperationReport Report;
	Report.bValid = true;
	FString Error;
	ALandscape* Landscape = FindLandscape(LandscapeName, Error);
	ULandscapeEditLayerBase* EditLayer = Landscape ? FindEditLayer(Landscape, LayerName, false, Error) : nullptr;
	const int32 SourceIndex = EditLayer ? Landscape->GetLayerIndex(EditLayer->GetGuid()) : INDEX_NONE;
	if (!Landscape || !EditLayer || SourceIndex == INDEX_NONE
		|| DestinationIndex < 0 || DestinationIndex >= Landscape->GetEditLayersConst().Num())
	{
		Report.bValid = false;
		Report.Errors.Add(!Error.IsEmpty() ? Error : TEXT("DestinationIndex is outside the edit layer array"));
		RaiseIfInvalid(Report);
		return Report;
	}
	FScopedTransaction Transaction(FText::FromString(TEXT("Move Landscape Edit Layer")));
	Landscape->Modify();
	const bool bMoved = Landscape->ReorderLayer(SourceIndex, DestinationIndex);
	Landscape->MarkPackageDirty();
	Report.bValid = bMoved;
	Report.bChanged = bMoved;
	Report.LandscapePath = Landscape->GetPathName();
	Report.EditLayer = LayerName;
	if (!bMoved)
	{
		Report.Errors.Add(TEXT("Landscape rejected the edit layer reorder"));
	}
	CollectModifiedPackages(Landscape->GetLandscapeInfo(), Landscape, EditLayer, nullptr, Report.ModifiedPackages);
	RaiseIfInvalid(Report);
	return Report;
}

FACFLandscapeHeightmap UACFLandscapeToolset::ReadLandscapeHeightmap(const FString& LandscapeName, const FString& EditLayerName, const FACFLandscapeRegion& Region)
{
	FACFLandscapeHeightmap Result;
	FString Error;
	ALandscape* Landscape = FindLandscape(LandscapeName, Error);
	ULandscapeEditLayerBase* EditLayer = Landscape ? FindEditLayer(Landscape, EditLayerName, false, Error) : nullptr;
	if (!Landscape || !EditLayer)
	{
		UKismetSystemLibrary::RaiseScriptError(Error);
		return Result;
	}
	int32 MinX = 0, MinY = 0, MaxX = 0, MaxY = 0;
	if (!ComputeLocalBounds(Landscape, Region, MinX, MinY, MaxX, MaxY, Error))
	{
		UKismetSystemLibrary::RaiseScriptError(Error);
		return Result;
	}
	const int32 SizeX = MaxX - MinX + 1;
	const int32 SizeY = MaxY - MinY + 1;
	Result.Landscape = Landscape->GetPathName();
	Result.EditLayer = EditLayer->GetName().ToString();
	Result.Min = FIntPoint(MinX, MinY);
	Result.Max = FIntPoint(MaxX, MaxY);
	Result.Samples.SetNumZeroed(SizeX * SizeY);
	TArray<uint16> NativeSamples;
	NativeSamples.SetNumZeroed(SizeX * SizeY);
	FLandscapeEditDataInterface ReadInterface(Landscape->GetLandscapeInfo(), EditLayer->GetGuid());
	int32 ReadMinX = MinX, ReadMinY = MinY, ReadMaxX = MaxX, ReadMaxY = MaxY;
	ReadInterface.GetHeightData(ReadMinX, ReadMinY, ReadMaxX, ReadMaxY, NativeSamples.GetData(), 0);
	uint16 MinHeight = TNumericLimits<uint16>::Max();
	uint16 MaxHeight = TNumericLimits<uint16>::Lowest();
	for (int32 Index = 0; Index < NativeSamples.Num(); ++Index)
	{
		const uint16 Sample = NativeSamples[Index];
		Result.Samples[Index] = Sample;
		MinHeight = FMath::Min(MinHeight, Sample);
		MaxHeight = FMath::Max(MaxHeight, Sample);
	}
	const FTransform LocalToWorld = Landscape->LandscapeActorToWorld();
	Result.WorldBounds += LocalToWorld.TransformPosition(FVector(MinX, MinY, LandscapeDataAccess::GetLocalHeight(MinHeight)));
	Result.WorldBounds += LocalToWorld.TransformPosition(FVector(MaxX, MinY, LandscapeDataAccess::GetLocalHeight(MinHeight)));
	Result.WorldBounds += LocalToWorld.TransformPosition(FVector(MinX, MaxY, LandscapeDataAccess::GetLocalHeight(MaxHeight)));
	Result.WorldBounds += LocalToWorld.TransformPosition(FVector(MaxX, MaxY, LandscapeDataAccess::GetLocalHeight(MaxHeight)));
	return Result;
}

FACFLandscapeWeightmap UACFLandscapeToolset::ReadLandscapeWeightmap(const FString& LandscapeName, const FString& EditLayerName, const FString& LayerName, const FACFLandscapeRegion& Region)
{
	FACFLandscapeWeightmap Result;
	FString Error;
	ALandscape* Landscape = FindLandscape(LandscapeName, Error);
	ULandscapeEditLayerBase* EditLayer = Landscape ? FindEditLayer(Landscape, EditLayerName, false, Error) : nullptr;
	ULandscapeLayerInfoObject* Layer = Landscape && Landscape->GetLandscapeInfo()
		? FindTargetLayer(Landscape->GetLandscapeInfo(), LayerName, Error)
		: nullptr;
	int32 MinX = 0, MinY = 0, MaxX = 0, MaxY = 0;
	if (!Landscape || !EditLayer || !Layer || !ComputeLocalBounds(Landscape, Region, MinX, MinY, MaxX, MaxY, Error))
	{
		UKismetSystemLibrary::RaiseScriptError(Error);
		return Result;
	}
	const int32 SizeX = MaxX - MinX + 1;
	const int32 SizeY = MaxY - MinY + 1;
	Result.Landscape = Landscape->GetPathName();
	Result.EditLayer = EditLayer->GetName().ToString();
	Result.LayerName = LayerName;
	Result.Min = FIntPoint(MinX, MinY);
	Result.Max = FIntPoint(MaxX, MaxY);
	Result.Samples.AddZeroed(SizeX * SizeY);
	FLandscapeEditDataInterface ReadInterface(Landscape->GetLandscapeInfo(), EditLayer->GetGuid());
	int32 ReadMinX = MinX, ReadMinY = MinY, ReadMaxX = MaxX, ReadMaxY = MaxY;
	ReadInterface.GetWeightData(Layer, ReadMinX, ReadMinY, ReadMaxX, ReadMaxY, Result.Samples.GetData(), 0);
	const FTransform LocalToWorld = Landscape->LandscapeActorToWorld();
	Result.WorldBounds += LocalToWorld.TransformPosition(FVector(MinX, MinY, 0.0f));
	Result.WorldBounds += LocalToWorld.TransformPosition(FVector(MaxX, MinY, 0.0f));
	Result.WorldBounds += LocalToWorld.TransformPosition(FVector(MinX, MaxY, 0.0f));
	Result.WorldBounds += LocalToWorld.TransformPosition(FVector(MaxX, MaxY, 0.0f));
	return Result;
}

FACFLandscapeOperationReport UACFLandscapeToolset::SculptLandscape(const FACFLandscapeSculptRequest& Request)
{
	FACFLandscapeOperationReport Report;
	Report.bValid = true;
	FString Error;
	ALandscape* Landscape = FindLandscape(Request.Landscape, Error);
	ULandscapeEditLayerBase* EditLayer = Landscape ? FindEditLayer(Landscape, Request.EditLayer, true, Error) : nullptr;
	int32 MinX = 0, MinY = 0, MaxX = 0, MaxY = 0;
	if (!Landscape || !EditLayer || !ComputeLocalBounds(Landscape, Request.Region, MinX, MinY, MaxX, MaxY, Error))
	{
		Report.bValid = false;
		Report.Errors.Add(Error);
		RaiseIfInvalid(Report);
		return Report;
	}
	if (Request.Operation == EACFLandscapeSculptOperation::Raise && Request.AmountWorld <= 0.0f)
	{
		Report.Errors.Add(TEXT("Raise requires a positive AmountWorld"));
	}
	if (Request.Operation == EACFLandscapeSculptOperation::Lower && Request.AmountWorld >= 0.0f)
	{
		Report.Errors.Add(TEXT("Lower requires a negative AmountWorld"));
	}
	if (Request.Strength < 0.0f || Request.Strength > 1.0f)
	{
		Report.Errors.Add(TEXT("Strength must be between 0 and 1"));
	}
	if (!Report.Errors.IsEmpty())
	{
		Report.bValid = false;
		RaiseIfInvalid(Report);
		return Report;
	}

	ULandscapeInfo* LandscapeInfo = Landscape->GetLandscapeInfo();
	const int32 SizeX = MaxX - MinX + 1;
	const int32 SizeY = MaxY - MinY + 1;
	TArray<uint16> Original;
	Original.AddZeroed(SizeX * SizeY);
	FLandscapeEditDataInterface ReadInterface(LandscapeInfo, EditLayer->GetGuid());
	int32 ReadMinX = MinX, ReadMinY = MinY, ReadMaxX = MaxX, ReadMaxY = MaxY;
	ReadInterface.GetHeightData(ReadMinX, ReadMinY, ReadMaxX, ReadMaxY, Original.GetData(), 0);

	TArray<float> Mask;
	if (!ComputeMask(LandscapeInfo, EditLayer->GetGuid(), Original, MinX, MinY, SizeX, SizeY,
		Landscape->LandscapeActorToWorld(), Request.Mask, Mask, Error))
	{
		Report.bValid = false;
		Report.Errors.Add(Error);
		RaiseIfInvalid(Report);
		return Report;
	}

	const FTransform LocalToWorld = Landscape->LandscapeActorToWorld();
	const FTransform WorldToLocal = LocalToWorld.Inverse();
	const float LocalDelta = Request.AmountWorld / FMath::Max(FMath::Abs(LocalToWorld.GetScale3D().Z), KINDA_SMALL_NUMBER);
	const FVector RampDelta = Request.RampEndWorld - Request.RampStartWorld;
	const float RampLengthSquared = FMath::Max(RampDelta.SizeSquared2D(), KINDA_SMALL_NUMBER);
	TArray<uint16> Updated = Original;
	int32 Affected = 0;
	for (int32 Y = 0; Y < SizeY; ++Y)
	{
		for (int32 X = 0; X < SizeX; ++X)
		{
			const int32 Index = Y * SizeX + X;
			const FVector WorldPosition = LocalToWorld.TransformPosition(
				FVector(MinX + X, MinY + Y, LandscapeDataAccess::GetLocalHeight(Original[Index])));
			const float Influence = ComputeInfluence(Request.Region, WorldPosition, Request.Falloff, Request.Strength) * Mask[Index];
			if (Influence <= 0.0f)
			{
				continue;
			}
			float OriginalLocalHeight = LandscapeDataAccess::GetLocalHeight(Original[Index]);
			float TargetLocalHeight = OriginalLocalHeight;
			switch (Request.Operation)
			{
			case EACFLandscapeSculptOperation::Raise:
			case EACFLandscapeSculptOperation::Lower:
				TargetLocalHeight += LocalDelta * Influence;
				break;
			case EACFLandscapeSculptOperation::Flatten:
				TargetLocalHeight = WorldToLocal.TransformPosition(FVector(WorldPosition.X, WorldPosition.Y, Request.TargetHeightWorld)).Z;
				break;
			case EACFLandscapeSculptOperation::Smooth:
			{
				float Sum = 0.0f;
				int32 Count = 0;
				for (int32 DY = -1; DY <= 1; ++DY)
				{
					for (int32 DX = -1; DX <= 1; ++DX)
					{
						const int32 NX = FMath::Clamp(X + DX, 0, SizeX - 1);
						const int32 NY = FMath::Clamp(Y + DY, 0, SizeY - 1);
						Sum += LandscapeDataAccess::GetLocalHeight(Original[NY * SizeX + NX]);
						++Count;
					}
				}
				TargetLocalHeight = FMath::Lerp(OriginalLocalHeight, Sum / static_cast<float>(Count), Influence);
				break;
			}
			case EACFLandscapeSculptOperation::Ramp:
			{
				const float Alpha = FMath::Clamp(FVector::DotProduct(WorldPosition - Request.RampStartWorld, RampDelta) / RampLengthSquared, 0.0f, 1.0f);
				const float TargetZ = FMath::Lerp(Request.RampStartWorld.Z, Request.RampEndWorld.Z, Alpha);
				TargetLocalHeight = FMath::Lerp(OriginalLocalHeight,
					WorldToLocal.TransformPosition(FVector(WorldPosition.X, WorldPosition.Y, TargetZ)).Z, Influence);
				break;
			}
			}
			Updated[Index] = LandscapeDataAccess::GetTexHeight(TargetLocalHeight);
			Affected += Updated[Index] != Original[Index] ? 1 : 0;
		}
	}
	Report.LandscapePath = Landscape->GetPathName();
	Report.EditLayer = EditLayer->GetName().ToString();
	Report.LocalRegion = FIntRect(MinX, MinY, MaxX + 1, MaxY + 1);
	Report.AffectedSamples = Affected;
	const TArray<ULandscapeComponent*> Components = GetComponentsInBounds(LandscapeInfo, MinX, MinY, MaxX, MaxY);
	Report.AffectedComponents = Components.Num();
	if (Affected == 0)
	{
		Report.Warnings.Add(TEXT("no height samples changed"));
		return Report;
	}

	FScopedTransaction Transaction(FText::FromString(TEXT("Sculpt Landscape Region")));
	Landscape->Modify();
	EditLayer->Modify();
	for (ULandscapeComponent* Component : Components)
	{
		Component->Modify();
		if (ALandscapeProxy* Proxy = Component->GetLandscapeProxy())
		{
			Proxy->Modify();
		}
	}
	FLandscapeEditDataInterface WriteInterface(LandscapeInfo, EditLayer->GetGuid());
	WriteInterface.SetHeightData(MinX, MinY, MaxX, MaxY, Updated.GetData(), 0, true, nullptr, nullptr, nullptr,
		false, nullptr, nullptr, true, true, true);
	WriteInterface.Flush();
	Landscape->MarkPackageDirty();
	Landscape->RequestLayersContentUpdate(ELandscapeLayerUpdateMode::Update_All);
	Report.bChanged = true;
	CollectModifiedPackages(LandscapeInfo, Landscape, EditLayer, nullptr, Report.ModifiedPackages);
	return Report;
}

FACFLandscapeOperationReport UACFLandscapeToolset::PaintLandscapeInternal(const FACFLandscapePaintRequest& Request, bool bVisibility)
{
	FACFLandscapeOperationReport Report;
	Report.bValid = true;
	FString Error;
	ALandscape* Landscape = FindLandscape(Request.Landscape, Error);
	ULandscapeEditLayerBase* EditLayer = Landscape ? FindEditLayer(Landscape, Request.EditLayer, true, Error) : nullptr;
	ULandscapeInfo* LandscapeInfo = Landscape ? Landscape->GetLandscapeInfo() : nullptr;
	ULandscapeLayerInfoObject* Layer = bVisibility ? FindVisibilityLayer(LandscapeInfo) : FindTargetLayer(LandscapeInfo, Request.LayerName, Error);
	if (!Landscape || !EditLayer || !Layer)
	{
		Report.bValid = false;
		Report.Errors.Add(Error.IsEmpty() ? TEXT("visibility target layer is unavailable") : Error);
		RaiseIfInvalid(Report);
		return Report;
	}
	if (bVisibility && !Request.LayerName.TrimStartAndEnd().IsEmpty()
		&& !Layer->GetLayerName().ToString().Equals(Request.LayerName.TrimStartAndEnd(), ESearchCase::IgnoreCase))
	{
		Report.bValid = false;
		Report.Errors.Add(TEXT("LayerName is not the Landscape visibility target layer"));
		RaiseIfInvalid(Report);
		return Report;
	}
	if (Request.Amount < 0.0f || Request.Amount > 1.0f || Request.Strength < 0.0f || Request.Strength > 1.0f)
	{
		Report.bValid = false;
		Report.Errors.Add(TEXT("Amount and Strength must be between 0 and 1"));
		RaiseIfInvalid(Report);
		return Report;
	}

	int32 MinX = 0, MinY = 0, MaxX = 0, MaxY = 0;
	if (!ComputeLocalBounds(Landscape, Request.Region, MinX, MinY, MaxX, MaxY, Error))
	{
		Report.bValid = false;
		Report.Errors.Add(Error);
		RaiseIfInvalid(Report);
		return Report;
	}
	const int32 SizeX = MaxX - MinX + 1;
	const int32 SizeY = MaxY - MinY + 1;
	TArray<uint16> Heights;
	Heights.AddZeroed(SizeX * SizeY);
	TArray<uint8> Current;
	Current.AddZeroed(SizeX * SizeY);
	FLandscapeEditDataInterface ReadInterface(LandscapeInfo, EditLayer->GetGuid());
	int32 ReadMinX = MinX, ReadMinY = MinY, ReadMaxX = MaxX, ReadMaxY = MaxY;
	ReadInterface.GetHeightData(ReadMinX, ReadMinY, ReadMaxX, ReadMaxY, Heights.GetData(), 0);
	ReadMinX = MinX;
	ReadMinY = MinY;
	ReadMaxX = MaxX;
	ReadMaxY = MaxY;
	ReadInterface.GetWeightData(Layer, ReadMinX, ReadMinY, ReadMaxX, ReadMaxY, Current.GetData(), 0);
	TArray<float> Mask;
	if (!ComputeMask(LandscapeInfo, EditLayer->GetGuid(), Heights, MinX, MinY, SizeX, SizeY,
		Landscape->LandscapeActorToWorld(), Request.Mask, Mask, Error))
	{
		Report.bValid = false;
		Report.Errors.Add(Error);
		RaiseIfInvalid(Report);
		return Report;
	}

	TArray<uint8> Updated = Current;
	int32 Affected = 0;
	const FTransform LocalToWorld = Landscape->LandscapeActorToWorld();
	for (int32 Y = 0; Y < SizeY; ++Y)
	{
		for (int32 X = 0; X < SizeX; ++X)
		{
			const int32 Index = Y * SizeX + X;
			const FVector WorldPosition = LocalToWorld.TransformPosition(
				FVector(MinX + X, MinY + Y, LandscapeDataAccess::GetLocalHeight(Heights[Index])));
			const float Influence = ComputeInfluence(Request.Region, WorldPosition, Request.Falloff, Request.Strength) * Mask[Index];
			if (Influence <= 0.0f)
			{
				continue;
			}
			float Value = static_cast<float>(Current[Index]) / 255.0f;
			switch (Request.Operation)
			{
			case EACFLandscapePaintOperation::Paint:
				Value += Request.Amount * Influence;
				break;
			case EACFLandscapePaintOperation::Erase:
				Value -= Request.Amount * Influence;
				break;
			case EACFLandscapePaintOperation::Set:
				Value = FMath::Lerp(Value, Request.Amount, Influence);
				break;
			case EACFLandscapePaintOperation::Smooth:
			{
				float Sum = 0.0f;
				int32 Count = 0;
				for (int32 DY = -1; DY <= 1; ++DY)
				{
					for (int32 DX = -1; DX <= 1; ++DX)
					{
						const int32 NX = FMath::Clamp(X + DX, 0, SizeX - 1);
						const int32 NY = FMath::Clamp(Y + DY, 0, SizeY - 1);
						Sum += static_cast<float>(Current[NY * SizeX + NX]) / 255.0f;
						++Count;
					}
				}
				Value = FMath::Lerp(Value, Sum / static_cast<float>(Count), Influence);
				break;
			}
			}
			Updated[Index] = static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(Value, 0.0f, 1.0f) * 255.0f));
			Affected += Updated[Index] != Current[Index] ? 1 : 0;
		}
	}
	Report.LandscapePath = Landscape->GetPathName();
	Report.EditLayer = EditLayer->GetName().ToString();
	Report.LocalRegion = FIntRect(MinX, MinY, MaxX + 1, MaxY + 1);
	Report.AffectedSamples = Affected;
	const TArray<ULandscapeComponent*> Components = GetComponentsInBounds(LandscapeInfo, MinX, MinY, MaxX, MaxY);
	Report.AffectedComponents = Components.Num();
	if (Affected == 0)
	{
		Report.Warnings.Add(TEXT("no weight samples changed"));
		return Report;
	}

	FScopedTransaction Transaction(FText::FromString(TEXT("Paint Landscape Region")));
	Landscape->Modify();
	EditLayer->Modify();
	Layer->Modify();
	for (ULandscapeComponent* Component : Components)
	{
		Component->Modify();
	}
	FLandscapeEditDataInterface WriteInterface(LandscapeInfo, EditLayer->GetGuid());
	WriteInterface.SetAlphaData(Layer, MinX, MinY, MaxX, MaxY, Updated.GetData(), 0, ELandscapeLayerPaintingRestriction::None);
	WriteInterface.Flush();
	Landscape->MarkPackageDirty();
	Landscape->RequestLayersContentUpdate(ELandscapeLayerUpdateMode::Update_All);
	Report.bChanged = true;
	CollectModifiedPackages(LandscapeInfo, Landscape, EditLayer, Layer, Report.ModifiedPackages);
	return Report;
}

FACFLandscapeOperationReport UACFLandscapeToolset::PaintLandscapeLayer(const FACFLandscapePaintRequest& Request)
{
	return PaintLandscapeInternal(Request, false);
}

FACFLandscapeOperationReport UACFLandscapeToolset::PaintLandscapeVisibility(const FACFLandscapePaintRequest& Request)
{
	return PaintLandscapeInternal(Request, true);
}

FACFLandscapeRaster UACFLandscapeToolset::ExportLandscapeRaster(const FString& LandscapeName, const FString& EditLayer, EACFLandscapeRasterType Type, const FString& LayerName, const FACFLandscapeRegion& Region)
{
	FACFLandscapeRaster Result;
	ALandscape* Landscape = FindLandscapeChecked(LandscapeName);
	if (!Landscape)
	{
		return Result;
	}
	Result.Type = Type;
	Result.LandscapeGuid = Landscape->GetLandscapeGuid().ToString(EGuidFormats::DigitsWithHyphens);
	Result.LayerName = LayerName;
	if (Type == EACFLandscapeRasterType::Heightmap)
	{
		const FACFLandscapeHeightmap Source = ReadLandscapeHeightmap(LandscapeName, EditLayer, Region);
		Result.Min = Source.Min;
		Result.Max = Source.Max;
		Result.Format = TEXT("uint16le");
		TArray<uint8> Bytes;
		Bytes.AddZeroed(Source.Samples.Num() * sizeof(uint16));
		for (int32 Index = 0; Index < Source.Samples.Num(); ++Index)
		{
			Bytes[Index * 2] = static_cast<uint8>(Source.Samples[Index] & 0xff);
			Bytes[Index * 2 + 1] = static_cast<uint8>(Source.Samples[Index] >> 8);
		}
		Result.Base64Samples = FBase64::Encode(Bytes);
	}
	else
	{
		FString ResolvedLayerName = LayerName;
		if (Type == EACFLandscapeRasterType::Visibility)
		{
			ULandscapeLayerInfoObject* Visibility = FindVisibilityLayer(Landscape->GetLandscapeInfo());
			if (!Visibility)
			{
				UKismetSystemLibrary::RaiseScriptError(TEXT("Landscape visibility target layer is unavailable"));
				return Result;
			}
			ResolvedLayerName = Visibility->GetLayerName().ToString();
		}
		const FACFLandscapeWeightmap Source = ReadLandscapeWeightmap(LandscapeName, EditLayer, ResolvedLayerName, Region);
		Result.LayerName = ResolvedLayerName;
		Result.Min = Source.Min;
		Result.Max = Source.Max;
		Result.Format = TEXT("uint8");
		Result.Base64Samples = FBase64::Encode(Source.Samples);
	}
	return Result;
}

FACFLandscapeOperationReport UACFLandscapeToolset::ImportLandscapeRaster(const FString& LandscapeName, const FString& EditLayerName, const FACFLandscapeRaster& Raster)
{
	FACFLandscapeOperationReport Report;
	Report.bValid = true;
	FString Error;
	ALandscape* Landscape = FindLandscape(LandscapeName, Error);
	ULandscapeEditLayerBase* EditLayer = Landscape ? FindEditLayer(Landscape, EditLayerName, true, Error) : nullptr;
	ULandscapeInfo* LandscapeInfo = Landscape ? Landscape->GetLandscapeInfo() : nullptr;
	ULandscapeLayerInfoObject* Layer = nullptr;
	if (!Landscape || !EditLayer)
	{
		Report.Errors.Add(Error);
	}
	if (Report.Errors.IsEmpty() && !Raster.LandscapeGuid.IsEmpty()
		&& !Raster.LandscapeGuid.Equals(Landscape->GetLandscapeGuid().ToString(EGuidFormats::DigitsWithHyphens), ESearchCase::IgnoreCase))
	{
		Report.Errors.Add(TEXT("raster LandscapeGuid does not match the target Landscape"));
	}
	if (Report.Errors.IsEmpty() && Raster.Type != EACFLandscapeRasterType::Heightmap)
	{
		Layer = Raster.Type == EACFLandscapeRasterType::Visibility
			? FindVisibilityLayer(LandscapeInfo)
			: FindTargetLayer(LandscapeInfo, Raster.LayerName, Error);
		if (!Layer)
		{
			Report.Errors.Add(Error);
		}
	}
	const int32 SizeX = Raster.Max.X - Raster.Min.X + 1;
	const int32 SizeY = Raster.Max.Y - Raster.Min.Y + 1;
	const int64 SampleCount = static_cast<int64>(SizeX) * static_cast<int64>(SizeY);
	FIntRect Extent;
	if (Report.Errors.IsEmpty() && (!LandscapeInfo->GetLandscapeExtent(Extent)
		|| SizeX <= 0 || SizeY <= 0 || Raster.Min.X < Extent.Min.X || Raster.Min.Y < Extent.Min.Y
		|| Raster.Max.X > Extent.Max.X || Raster.Max.Y > Extent.Max.Y || SampleCount > MaxLandscapePatchSamples))
	{
		Report.Errors.Add(TEXT("raster bounds are invalid or outside the target Landscape"));
	}
	TArray<uint8> Bytes;
	if (Report.Errors.IsEmpty() && !FBase64::Decode(Raster.Base64Samples, Bytes))
	{
		Report.Errors.Add(TEXT("Base64Samples is not valid base64"));
	}
	const int32 BytesPerSample = Raster.Type == EACFLandscapeRasterType::Heightmap ? 2 : 1;
	if (Report.Errors.IsEmpty() && Bytes.Num() != SampleCount * BytesPerSample)
	{
		Report.Errors.Add(FString::Printf(TEXT("raster contains %d bytes; expected %lld"), Bytes.Num(), SampleCount * BytesPerSample));
	}
	if (!Report.Errors.IsEmpty())
	{
		Report.bValid = false;
		RaiseIfInvalid(Report);
		return Report;
	}

	TArray<uint16> Heights;
	TArray<uint8> Weights;
	if (Raster.Type == EACFLandscapeRasterType::Heightmap)
	{
		Heights.SetNum(SampleCount);
		for (int32 Index = 0; Index < Heights.Num(); ++Index)
		{
			Heights[Index] = static_cast<uint16>(Bytes[Index * 2]) | (static_cast<uint16>(Bytes[Index * 2 + 1]) << 8);
		}
	}
	else
	{
		Weights = MoveTemp(Bytes);
	}
	const TArray<ULandscapeComponent*> Components = GetComponentsInBounds(LandscapeInfo, Raster.Min.X, Raster.Min.Y, Raster.Max.X, Raster.Max.Y);
	FScopedTransaction Transaction(FText::FromString(TEXT("Import Landscape Raster")));
	Landscape->Modify();
	EditLayer->Modify();
	if (Layer)
	{
		Layer->Modify();
	}
	for (ULandscapeComponent* Component : Components)
	{
		Component->Modify();
	}
	FLandscapeEditDataInterface WriteInterface(LandscapeInfo, EditLayer->GetGuid());
	if (Raster.Type == EACFLandscapeRasterType::Heightmap)
	{
		WriteInterface.SetHeightData(Raster.Min.X, Raster.Min.Y, Raster.Max.X, Raster.Max.Y, Heights.GetData(), 0, true,
			nullptr, nullptr, nullptr, false, nullptr, nullptr, true, true, true);
	}
	else
	{
		WriteInterface.SetAlphaData(Layer, Raster.Min.X, Raster.Min.Y, Raster.Max.X, Raster.Max.Y, Weights.GetData(), 0,
			ELandscapeLayerPaintingRestriction::None);
	}
	WriteInterface.Flush();
	Landscape->MarkPackageDirty();
	Landscape->RequestLayersContentUpdate(ELandscapeLayerUpdateMode::Update_All);
	Report.LandscapePath = Landscape->GetPathName();
	Report.EditLayer = EditLayer->GetName().ToString();
	Report.LocalRegion = FIntRect(Raster.Min.X, Raster.Min.Y, Raster.Max.X + 1, Raster.Max.Y + 1);
	Report.AffectedSamples = SampleCount;
	Report.AffectedComponents = Components.Num();
	Report.bChanged = true;
	CollectModifiedPackages(LandscapeInfo, Landscape, EditLayer, Layer, Report.ModifiedPackages);
	return Report;
}

FACFLandscapeOperationReport UACFLandscapeToolset::SelectLandscapeRegion(const FString& LandscapeName, const FACFLandscapeRegion& Region)
{
	FACFLandscapeOperationReport Report;
	Report.bValid = true;
	FString Error;
	ALandscape* Landscape = FindLandscape(LandscapeName, Error);
	int32 MinX = 0, MinY = 0, MaxX = 0, MaxY = 0;
	if (!Landscape || !ComputeLocalBounds(Landscape, Region, MinX, MinY, MaxX, MaxY, Error))
	{
		Report.bValid = false;
		Report.Errors.Add(Error);
		RaiseIfInvalid(Report);
		return Report;
	}
	const TArray<ULandscapeComponent*> Components = GetComponentsInBounds(Landscape->GetLandscapeInfo(), MinX, MinY, MaxX, MaxY);
	TSet<ULandscapeComponent*> ComponentSet;
	for (ULandscapeComponent* Component : Components)
	{
		ComponentSet.Add(Component);
	}
	FScopedTransaction Transaction(FText::FromString(TEXT("Select Landscape Region")));
	Landscape->GetLandscapeInfo()->Modify();
	Landscape->GetLandscapeInfo()->UpdateSelectedComponents(ComponentSet, false);
	Report.bValid = true;
	Report.bChanged = true;
	Report.LandscapePath = Landscape->GetPathName();
	Report.LocalRegion = FIntRect(MinX, MinY, MaxX + 1, MaxY + 1);
	Report.AffectedComponents = Components.Num();
	return Report;
}

FACFLandscapeSelection UACFLandscapeToolset::GetLandscapeSelection(const FString& LandscapeName)
{
	FACFLandscapeSelection Result;
	ALandscape* Landscape = FindLandscapeChecked(LandscapeName);
	ULandscapeInfo* LandscapeInfo = Landscape ? Landscape->GetLandscapeInfo() : nullptr;
	if (!LandscapeInfo)
	{
		return Result;
	}
	Result.Landscape = Landscape->GetPathName();
	int32 MinX = 0, MinY = 0, MaxX = 0, MaxY = 0;
	if (LandscapeInfo->GetSelectedExtent(MinX, MinY, MaxX, MaxY))
	{
		Result.LocalExtent = FIntRect(MinX, MinY, MaxX + 1, MaxY + 1);
	}
	for (ULandscapeComponent* Component : LandscapeInfo->GetSelectedComponents())
	{
		if (Component)
		{
			Result.ComponentPaths.Add(Component->GetPathName());
		}
	}
	Result.ComponentPaths.Sort();
	Result.ComponentCount = Result.ComponentPaths.Num();
	return Result;
}

FACFLandscapeOperationReport UACFLandscapeToolset::SaveLandscapePackages(const FString& LandscapeName, bool bSaveLayerInfoPackages, bool bAllowWorldPackageSave)
{
	FACFLandscapeOperationReport Report;
	Report.bValid = true;
	FString Error;
	ALandscape* Landscape = FindLandscape(LandscapeName, Error);
	ULandscapeInfo* LandscapeInfo = Landscape ? Landscape->GetLandscapeInfo() : nullptr;
	if (!Landscape || !LandscapeInfo)
	{
		Report.bValid = false;
		Report.Errors.Add(Error.IsEmpty() ? TEXT("LandscapeInfo is unavailable") : Error);
		RaiseIfInvalid(Report);
		return Report;
	}
	TSet<UPackage*> Packages;
	AddObjectPackage(Landscape, Packages);
	LandscapeInfo->ForEachLandscapeProxy([&Packages](ALandscapeProxy* Proxy)
	{
		AddObjectPackage(Proxy, Packages);
		return true;
	});
	for (ULandscapeEditLayerBase* EditLayer : Landscape->GetEditLayers())
	{
		AddObjectPackage(EditLayer, Packages);
	}
	if (bSaveLayerInfoPackages)
	{
		for (const FName LayerName : GetLandscapeTargetLayerNames(LandscapeInfo))
		{
			AddObjectPackage(LandscapeInfo->GetLayerInfoByName(LayerName), Packages);
		}
	}
	UPackage* WorldPackage = Landscape->GetWorld() ? Landscape->GetWorld()->GetOutermost() : nullptr;
	for (UPackage* Package : Packages)
	{
		if (!Package || !Package->IsDirty())
		{
			continue;
		}
		if (Package == WorldPackage && !bAllowWorldPackageSave)
		{
			Report.Warnings.Add(FString::Printf(TEXT("skipped world package %s; set bAllowWorldPackageSave explicitly"), *Package->GetName()));
			continue;
		}
		FString Filename;
		if (!FPackageName::TryConvertLongPackageNameToFilename(Package->GetName(), Filename, FPackageName::GetAssetPackageExtension()))
		{
			Report.Errors.Add(FString::Printf(TEXT("package '%s' has no filesystem mapping"), *Package->GetName()));
			continue;
		}
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		if (UPackage::SavePackage(Package, nullptr, *Filename, SaveArgs))
		{
			Report.SavedPackages.Add(Package->GetName());
		}
		else
		{
			Report.Errors.Add(FString::Printf(TEXT("failed to save package %s"), *Package->GetName()));
		}
	}
	Report.SavedPackages.Sort();
	Report.bValid = Report.Errors.IsEmpty();
	if (Report.SavedPackages.IsEmpty())
	{
		Report.Warnings.Add(TEXT("no dirty Landscape package was saved"));
	}
	RaiseIfInvalid(Report);
	return Report;
}

AInstancedFoliageActor* UACFLandscapeToolset::FindFoliageActor(const FString& ActorName, FString& OutError)
{
	UWorld* World = GetEditorWorld();
	if (!World)
	{
		OutError = TEXT("no editor world is loaded");
		return nullptr;
	}
	const FString Wanted = ActorName.TrimStartAndEnd();
	TArray<AInstancedFoliageActor*> Actors;
	for (TActorIterator<AInstancedFoliageActor> It(World); It; ++It)
	{
		Actors.Add(*It);
	}
	if (!Wanted.IsEmpty())
	{
		for (AInstancedFoliageActor* Actor : Actors)
		{
			if (Actor->GetPathName().Equals(Wanted, ESearchCase::IgnoreCase)
				|| Actor->GetName().Equals(Wanted, ESearchCase::IgnoreCase)
				|| Actor->GetActorLabel().Equals(Wanted, ESearchCase::IgnoreCase))
			{
				return Actor;
			}
		}
		OutError = FString::Printf(TEXT("instanced foliage actor '%s' is not loaded"), *Wanted);
		return nullptr;
	}
	if (Actors.Num() == 1)
	{
		return Actors[0];
	}
	TArray<FString> Names;
	for (AInstancedFoliageActor* Actor : Actors)
	{
		Names.Add(Actor->GetActorLabel());
	}
	OutError = Actors.IsEmpty()
		? TEXT("no instanced foliage actor is loaded")
		: FString::Printf(TEXT("multiple instanced foliage actors are loaded; specify one: %s"), *FString::Join(Names, TEXT(", ")));
	return nullptr;
}

bool UACFLandscapeToolset::MatchesAnyFilter(const FString& Name, const FString& Path, const TArray<FString>& Filters)
{
	for (const FString& Filter : Filters)
	{
		const FString Wanted = Filter.TrimStartAndEnd();
		if (!Wanted.IsEmpty() && (Name.Equals(Wanted, ESearchCase::IgnoreCase) || Path.Equals(Wanted, ESearchCase::IgnoreCase)))
		{
			return true;
		}
	}
	return false;
}

bool UACFLandscapeToolset::IsInsideFoliageSelection(const FACFFoliageSelection& Selection, const FVector& WorldLocation)
{
	if (WorldLocation.Z < FMath::Min(Selection.MinWorldZ, Selection.MaxWorldZ)
		|| WorldLocation.Z > FMath::Max(Selection.MinWorldZ, Selection.MaxWorldZ))
	{
		return false;
	}
	if (Selection.Region.ExtentWorld.X <= 0.0f || Selection.Region.ExtentWorld.Y <= 0.0f)
	{
		return false;
	}
	const FVector Delta = FRotator(0.0f, Selection.Region.RotationDegrees, 0.0f).UnrotateVector(WorldLocation - Selection.Region.CenterWorld);
	const float NormX = FMath::Abs(Delta.X) / Selection.Region.ExtentWorld.X;
	const float NormY = FMath::Abs(Delta.Y) / Selection.Region.ExtentWorld.Y;
	return Selection.Region.bElliptical
		? FMath::Square(NormX) + FMath::Square(NormY) <= 1.0f
		: NormX <= 1.0f && NormY <= 1.0f;
}

bool UACFLandscapeToolset::IsFoliageMeshSelected(const FACFFoliageSelection& Selection, const UFoliageType* FoliageType, const UInstancedStaticMeshComponent* Component)
{
	const UFoliageType_InstancedStaticMesh* TypedType = Cast<UFoliageType_InstancedStaticMesh>(FoliageType);
	UStaticMesh* Mesh = TypedType ? TypedType->GetStaticMesh() : nullptr;
	const FString MeshName = Mesh ? Mesh->GetName() : FString();
	const FString MeshPath = Mesh ? Mesh->GetPathName() : FString();
	if (!Selection.MeshFilters.IsEmpty() && !MatchesAnyFilter(MeshName, MeshPath, Selection.MeshFilters))
	{
		return false;
	}
	if (MatchesAnyFilter(MeshName, MeshPath, Selection.ExcludedMeshFilters))
	{
		return false;
	}
	const FString ComponentName = Component ? Component->GetName() : FString();
	const FString ComponentPath = Component ? Component->GetPathName() : FString();
	if (!Selection.ComponentFilters.IsEmpty() && !MatchesAnyFilter(ComponentName, ComponentPath, Selection.ComponentFilters))
	{
		return false;
	}
	return !MatchesAnyFilter(ComponentName, ComponentPath, Selection.ExcludedComponentFilters);
}

FACFFoliageMeshInfo UACFLandscapeToolset::BuildFoliageMeshInfo(const UFoliageType* FoliageType, const FFoliageInfo& FoliageInfo)
{
	FACFFoliageMeshInfo Info;
	Info.FoliageTypeName = FoliageType ? FoliageType->GetName() : FString();
	Info.FoliageTypePath = FoliageType ? FoliageType->GetPathName() : FString();
	if (const UFoliageType_InstancedStaticMesh* TypedType = Cast<UFoliageType_InstancedStaticMesh>(FoliageType))
	{
		if (UStaticMesh* Mesh = TypedType->GetStaticMesh())
		{
			Info.MeshName = Mesh->GetName();
			Info.MeshPath = Mesh->GetPathName();
		}
	}
	if (UInstancedStaticMeshComponent* Component = FoliageInfo.GetComponent())
	{
		Info.ComponentName = Component->GetName();
		Info.ComponentPath = Component->GetPathName();
		Info.ComponentInstanceCount = Component->GetInstanceCount();
	}
	Info.InternalInstanceCount = FoliageInfo.GetPlacedInstanceCount();
	return Info;
}

FACFFoliageOperationReport UACFLandscapeToolset::EvaluateFoliageSelection(const FACFFoliageSelection& Selection, TMap<FFoliageInfo*, TArray<int32>>& OutInstances, bool bRequireMeshFilters)
{
	FACFFoliageOperationReport Report;
	Report.bValid = true;
	Report.bDryRun = true;
	FString Error;
	AInstancedFoliageActor* Actor = FindFoliageActor(Selection.Actor, Error);
	if (!Actor)
	{
		Report.bValid = false;
		Report.Errors.Add(Error);
		return Report;
	}
	if (bRequireMeshFilters && Selection.MeshFilters.IsEmpty())
	{
		Report.bValid = false;
		Report.Errors.Add(TEXT("MeshFilters must explicitly list at least one mesh before foliage removal"));
		return Report;
	}
	if (Selection.Region.ExtentWorld.X <= 0.0f || Selection.Region.ExtentWorld.Y <= 0.0f)
	{
		Report.bValid = false;
		Report.Errors.Add(TEXT("foliage region extents must be positive"));
		return Report;
	}
	Report.ActorPath = Actor->GetPathName();
	Actor->ForEachFoliageInfo([&Selection, &Report, &OutInstances](UFoliageType* FoliageType, FFoliageInfo& Info)
	{
		UInstancedStaticMeshComponent* Component = Info.GetComponent();
		if (!IsFoliageMeshSelected(Selection, FoliageType, Component))
		{
			return true;
		}
		FACFFoliageMeshInfo MeshInfo = BuildFoliageMeshInfo(FoliageType, Info);
		TArray<int32> Matched;
		for (int32 Index = 0; Index < Info.Instances.Num(); ++Index)
		{
			if (IsInsideFoliageSelection(Selection, Info.Instances[Index].GetInstanceWorldTransform().GetLocation()))
			{
				Matched.Add(Index);
			}
		}
		if (!Matched.IsEmpty())
		{
			MeshInfo.MatchedInstanceCount = Matched.Num();
			Report.MatchedInstanceCount += Matched.Num();
			Report.Meshes.Add(MeshInfo);
			OutInstances.Add(&Info, MoveTemp(Matched));
		}
		return true;
	});
	if (Report.MatchedInstanceCount == 0)
	{
		Report.Warnings.Add(TEXT("no foliage instances matched the explicit filters and region"));
	}
	return Report;
}

TArray<FACFFoliageActorInfo> UACFLandscapeToolset::ListFoliageActors()
{
	TArray<FACFFoliageActorInfo> Result;
	UWorld* World = GetEditorWorld();
	if (!World)
	{
		return Result;
	}
	for (TActorIterator<AInstancedFoliageActor> It(World); It; ++It)
	{
		const FString Wanted = It->GetPathName();
		Result.Add(InspectFoliageActor(Wanted));
	}
	Result.Sort([](const FACFFoliageActorInfo& A, const FACFFoliageActorInfo& B) { return A.ActorPath < B.ActorPath; });
	return Result;
}

FACFFoliageActorInfo UACFLandscapeToolset::InspectFoliageActor(const FString& ActorName)
{
	FACFFoliageActorInfo Result;
	FString Error;
	AInstancedFoliageActor* Actor = FindFoliageActor(ActorName, Error);
	if (!Actor)
	{
		UKismetSystemLibrary::RaiseScriptError(Error);
		return Result;
	}
	Result.ActorPath = Actor->GetPathName();
	Result.Label = Actor->GetActorLabel();
	Result.Package = Actor->GetOutermost()->GetName();
	for (const TPair<UFoliageType*, TUniqueObj<FFoliageInfo>>& Pair : Actor->GetFoliageInfos())
	{
		FACFFoliageMeshInfo Info = BuildFoliageMeshInfo(Pair.Key, Pair.Value.Get());
		Result.InternalInstanceCount += Info.InternalInstanceCount;
		Result.Meshes.Add(MoveTemp(Info));
	}
	Result.Meshes.Sort([](const FACFFoliageMeshInfo& A, const FACFFoliageMeshInfo& B)
	{
		return A.MeshPath == B.MeshPath ? A.ComponentPath < B.ComponentPath : A.MeshPath < B.MeshPath;
	});
	Result.MeshEntryCount = Result.Meshes.Num();
	return Result;
}

FACFFoliageOperationReport UACFLandscapeToolset::CountFoliageInstances(const FACFFoliageSelection& Selection)
{
	TMap<FFoliageInfo*, TArray<int32>> Matches;
	FACFFoliageOperationReport Report = EvaluateFoliageSelection(Selection, Matches, false);
	Report.bDryRun = true;
	if (!Report.bValid)
	{
		UKismetSystemLibrary::RaiseScriptError(FString::Join(Report.Errors, TEXT("\n")));
	}
	return Report;
}

FACFFoliageOperationReport UACFLandscapeToolset::RemoveFoliageInstances(const FACFFoliageRemovalRequest& Request)
{
	if (!Request.bDryRun && !Request.bConfirmRemove)
	{
		FACFFoliageOperationReport Report;
		Report.bValid = false;
		Report.bDryRun = false;
		Report.Errors.Add(TEXT("bConfirmRemove must be true when bDryRun is false"));
		UKismetSystemLibrary::RaiseScriptError(FString::Join(Report.Errors, TEXT("\n")));
		return Report;
	}
	TMap<FFoliageInfo*, TArray<int32>> Matches;
	FACFFoliageOperationReport Report = EvaluateFoliageSelection(Request.Selection, Matches, true);
	Report.bDryRun = Request.bDryRun;
	if (!Report.bValid)
	{
		UKismetSystemLibrary::RaiseScriptError(FString::Join(Report.Errors, TEXT("\n")));
		return Report;
	}
	if (Request.bDryRun || Matches.IsEmpty())
	{
		return Report;
	}

	FString Error;
	AInstancedFoliageActor* Actor = FindFoliageActor(Request.Selection.Actor, Error);
	if (!Actor)
	{
		Report.bValid = false;
		Report.Errors.Add(Error);
		UKismetSystemLibrary::RaiseScriptError(Error);
		return Report;
	}
	FScopedTransaction Transaction(FText::FromString(TEXT("Remove Foliage Instances By Region")));
	Actor->Modify();
	for (const TPair<FFoliageInfo*, TArray<int32>>& Pair : Matches)
	{
		Pair.Key->RemoveInstances(Pair.Value, true);
		Report.RemovedInstanceCount += Pair.Value.Num();
	}
	for (FACFFoliageMeshInfo& MeshInfo : Report.Meshes)
	{
		MeshInfo.RemovedInstanceCount = MeshInfo.MatchedInstanceCount;
		MeshInfo.InternalInstanceCount = FMath::Max(0, MeshInfo.InternalInstanceCount - MeshInfo.MatchedInstanceCount);
		MeshInfo.ComponentInstanceCount = FMath::Max(0, MeshInfo.ComponentInstanceCount - MeshInfo.MatchedInstanceCount);
	}
	Actor->MarkPackageDirty();
	Report.ModifiedPackages.Add(Actor->GetOutermost()->GetName());
	Report.bDryRun = false;
	return Report;
}
