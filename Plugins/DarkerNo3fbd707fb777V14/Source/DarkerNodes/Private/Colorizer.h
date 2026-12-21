/* Copyright (C) 2021 Hugo ATTAL - All Rights Reserved
* This plugin is downloadable from the Unreal Engine Marketplace
*/

#pragma once

#include "CoreMinimal.h"

#include "DarkerNodesSettings.h"
#include "Lib/BrushDatabase.h"
#include "Styling/SlateStyle.h"

struct FStyleTheme;

DECLARE_LOG_CATEGORY_EXTERN(LogDarkerNodes, Log, All);

class FColorizer
{
public:
	FColorizer();
	void Color();
	void Shutdown();

private:
	void ReloadStyle();
	void ApplyFonts() const;

	// Colorizers
	void ColorText();
	void ColorGraph();

	static void ReloadTextureResources();

	// Inside Var
	FString PluginDirectory;
	FString ThemeDirectory;
	FString FontsDirectory;
	FString GlobalSettingsFile;
	FStyleTheme* CurrentTheme;
	FSlateStyleSet* AppStyle;

	FString CurrentPluginVersion;

	FDelegateHandle SettingChangedHandle;
	FDelegateHandle PostEngineInitHandle;

	// Utilities
	void LoadDatabase();
	void ApplyParameters();
	void ApplyEditorColors();
	void Reload(UObject* Object, struct FPropertyChangedEvent& Property);
	
	FColor MixColor(FColor Base, FColor Layer, float Alpha) const;

	void ApplyImageBrush(FSlateStyleSet* StyleSet, FName Name, FString Location, FVector2D Size) const;
	void ApplyImageBrush(FSlateStyleSet* StyleSet, FName Name, FString Location, FVector2D Size, FColor Color) const;

	void ApplyBoxBrush(FSlateStyleSet* StyleSet, FName Name, FString Location, FMargin Margin = 0.25, FColor Color = FColor::White) const;

	void ResetColors();
	static FColor InvertLight(FColor Color);
	static FColor ShiftLight(FColor Color, float Shift);
	static FColor ShiftSaturation(FColor Color, float Shift, float Hue);
	FSlateBrush* SlateBrush(FString Name) const;

	int32 GetFontSize(int32 BaseSize) const;

	// Icons

	FVector2D Icon8 = FVector2D(8, 8);
	FVector2D Icon16 = FVector2D(16, 16);

	// Colors

	TArray<FLinearColor> DefaultColors;
	FLinearColor DefaultSelectionColor;
	FLinearColor DefaultCommentColor;

	FColor DebugRed = FColor(255, 0, 0);

	FColor GreyDark = FColor(20, 20, 20);
	FColor GreyBase = FColor(40, 40, 40);
	FColor GreyLight = FColor(120, 120, 120);

	FColor Primary;
	FColor HoverDark;
	FColor HoverBase;
	FColor HoverBaseBright;

	FColor TextColor = FColor(200, 200, 200);
	FColor ScrollbarColor = FColor(20, 20, 20);
	FColor MainWindowColor = FColor(40, 40, 40);
	FColor ChildWindowColor = FColor(40, 40, 40);

	FColor GridLineColor;
	FColor GridRuleColor;
	FColor GridCenterColor;
	FColor CommentColor;

	FColor RegularNodeBackground;
	FColor RegularNodeBorder;
	FColor VarNodeBackground;
	FColor VarNodeBorder;

	FColor ImageColor = FColor(255, 255, 255);

	UBrushDatabase* BrushDatabase;
	UDarkerNodesSettings* DarkerNodesSettings;
};
