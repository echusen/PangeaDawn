/* Copyright (C) 2021 Hugo ATTAL - All Rights Reserved
* This plugin is downloadable from the Unreal Engine Marketplace
*/

#pragma once

#include "CoreMinimal.h"

#include "SlateMaterialBrush.h"
#include "UObject/Object.h"
#include "BrushDatabase.generated.h"

UCLASS()
class DARKERNODES_API UBrushDatabase : public UObject
{
	GENERATED_BODY()

public:
	UBrushDatabase();
	void UpdateMaterials(bool bSave);
	UMaterialInstanceDynamic* GetDynamicMaterial(FString Name, FSlateBrush* Brush = nullptr);

	void CreateDynamicMaterial(FString Name, FString ParentName);

	void CreateSlateBrush(FString Name);
	void CreateSlateBrush(FString Name, FString MaterialName);
	FSlateBrush* GetSlateBrush(FString Name);
	void SetSlateBrushMaterial(FString Name, FString DynamicMaterialName);

	void CreateSlateColor(FString Name);
	void SetSlateColor(FString Name, FLinearColor Color);

	TSharedRef<FLinearColor> GetColor(FString Name);

private:
	UPROPERTY()
	TMap<FString, UMaterial*> Materials;

	UPROPERTY()
	TMap<FString, UMaterialInstanceDynamic*> DynamicMaterials;

	TMap<FString, FSlateBrush*> SlateBrushes;
	TMap<FString, FSlateColor*> SlateColors;
	TMap<FString, const TSharedRef<FLinearColor>> Colors;
};
