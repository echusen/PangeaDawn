/* Copyright (C) 2021 Hugo ATTAL - All Rights Reserved
* This plugin is downloadable from the Unreal Engine Marketplace
*/

#include "BrushDatabase.h"


#include "FileHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/SlateStyle.h"

UBrushDatabase::UBrushDatabase()
{
	AddToRoot();
}

void UBrushDatabase::UpdateMaterials(bool bSave)
{
	FlushShaderFileCache();

	TArray<UPackage*> PackagesToSave;

	for (auto& Material : Materials)
	{
		UPackage* Package = Material.Value->GetPackage();
		const bool bWasDirty = Package->IsDirty();

		Material.Value->PreEditChange(nullptr);
		Material.Value->PostEditChange();

		if (bSave)
		{
			PackagesToSave.Add(Package);
		}
		else if (!bWasDirty)
		{
			Package->SetDirtyFlag(false);
		}
	}

	if (bSave)
	{
		FEditorFileUtils::PromptForCheckoutAndSave(PackagesToSave, false, false);
	}
}

UMaterialInstanceDynamic* UBrushDatabase::GetDynamicMaterial(FString Name, FSlateBrush* Brush)
{
	if (DynamicMaterials.Contains(Name))
	{
		return DynamicMaterials[Name];
	}

	if (Brush == nullptr)
	{
		return nullptr;
	}

	UObject* Resource = Brush->GetResourceObject();
	UMaterialInterface* Material = Cast<UMaterialInterface>(Resource);

	if (Material)
	{
		UMaterialInstanceDynamic* DynamicMaterial = Cast<UMaterialInstanceDynamic>(Material);

		if (!DynamicMaterial)
		{
			DynamicMaterial = UMaterialInstanceDynamic::Create(Material, this);
			DynamicMaterials.Add(Name, DynamicMaterial);
			Brush->SetResourceObject(DynamicMaterial);
		}

		return DynamicMaterial;
	}

	return nullptr;
}

void UBrushDatabase::CreateDynamicMaterial(FString Name, FString ParentName)
{
	if (!Materials.Contains(ParentName))
	{
		const FString MaterialPath = "/DarkerNodes/Materials/" + ParentName;
		UMaterial* Material = LoadObject<UMaterial>(nullptr, *MaterialPath);
		Materials.Add(ParentName, Material);
	}

	UMaterialInstanceDynamic* DynamicMaterial = UMaterialInstanceDynamic::Create(Materials[ParentName], this);
	DynamicMaterials.Add(Name, DynamicMaterial);
}

void UBrushDatabase::CreateSlateBrush(FString Name)
{
	SlateBrushes.Add(Name, new FSlateBrush());
}

void UBrushDatabase::CreateSlateBrush(FString Name, FString MaterialName)
{
	CreateDynamicMaterial(Name, MaterialName);
	CreateSlateBrush(Name);
	SetSlateBrushMaterial(Name, Name);
}

FSlateBrush* UBrushDatabase::GetSlateBrush(FString Name)
{
	return SlateBrushes[Name];
}

void UBrushDatabase::SetSlateBrushMaterial(FString Name, FString DynamicMaterialName)
{
	SlateBrushes[Name]->SetResourceObject(DynamicMaterials[DynamicMaterialName]);
}

void UBrushDatabase::CreateSlateColor(FString Name)
{
	Colors.Add(Name, MakeShared<FLinearColor>());
	SlateColors.Add(Name, new FSlateColor(Colors[Name]));
}

void UBrushDatabase::SetSlateColor(FString Name, FLinearColor Color)
{
	Colors[Name].Get().R = Color.R;
	Colors[Name].Get().G = Color.G;
	Colors[Name].Get().B = Color.B;
	Colors[Name].Get().A = Color.A;
}

TSharedRef<FLinearColor> UBrushDatabase::GetColor(FString Name)
{
	return Colors[Name];
}
