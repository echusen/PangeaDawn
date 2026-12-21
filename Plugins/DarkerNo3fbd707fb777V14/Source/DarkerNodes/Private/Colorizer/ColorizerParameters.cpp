/* Copyright (C) 2021 Hugo ATTAL - All Rights Reserved
* This plugin is downloadable from the Unreal Engine Marketplace
*/

#include "Colorizer.h"
#include "GraphEditorSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Settings/EditorStyleSettings.h"

namespace
{
	const FColor DefaultBlueprintBackgroundColor(38, 38, 38);
	const FLinearColor DefaultBlueprintGridLineColor(0.024f, 0.024f, 0.024f);
	const FLinearColor DefaultBlueprintGridRuleColor(0.010f, 0.010f, 0.010f);
	const FLinearColor DefaultBlueprintGridCenterColor(0.005f, 0.005f, 0.005f);
}

void FColorizer::ApplyEditorColors()
{
	UEditorStyleSettings* StyleSettings = GetMutableDefault<UEditorStyleSettings>();
	UGraphEditorSettings* GraphSettings = GetMutableDefault<UGraphEditorSettings>();
	const bool ApplyGlobalThemeColors = DarkerNodesSettings->ThemeColorScope == EThemeColorScope::EditorAndBlueprint;
	const bool ApplyBlueprintColors = DarkerNodesSettings->ThemeColorScope != EThemeColorScope::Disabled;

	if (ApplyBlueprintColors)
	{
		if (DarkerNodesSettings->ActivateBlueprintTheme)
		{
			AppStyle->Set("Graph.Panel.SolidBackground", SlateBrush("GreyDark"));
		}

		AppStyle->Set("Graph.Panel.GridLineColor", BrushDatabase->GetColor("GridLine").Get());
		AppStyle->Set("Graph.Panel.GridRuleColor", BrushDatabase->GetColor("GridRule").Get());
		AppStyle->Set("Graph.Panel.GridCenterColor", BrushDatabase->GetColor("GridCenter").Get());

		StyleSettings->SelectionColor = ApplyGlobalThemeColors
			? FLinearColor::FromSRGBColor(Primary)
			: DefaultSelectionColor;
		StyleSettings->RegularColor = BrushDatabase->GetColor("GridLine").Get();
		StyleSettings->RuleColor = BrushDatabase->GetColor("GridRule").Get();
		StyleSettings->CenterColor = BrushDatabase->GetColor("GridCenter").Get();

		GraphSettings->DefaultCommentNodeTitleColor = DarkerNodesSettings->KeepDefaultCommentColor
			? DefaultCommentColor
			: FLinearColor::FromSRGBColor(CommentColor);
	}
	else
	{
		BrushDatabase->GetDynamicMaterial("GreyDark")->SetVectorParameterValue("Color", FLinearColor::FromSRGBColor(DefaultBlueprintBackgroundColor));
		AppStyle->Set("Graph.Panel.SolidBackground", SlateBrush("GreyDark"));

		AppStyle->Set("Graph.Panel.GridLineColor", DefaultBlueprintGridLineColor);
		AppStyle->Set("Graph.Panel.GridRuleColor", DefaultBlueprintGridRuleColor);
		AppStyle->Set("Graph.Panel.GridCenterColor", DefaultBlueprintGridCenterColor);

		StyleSettings->SelectionColor = DefaultSelectionColor;
		StyleSettings->RegularColor = DefaultBlueprintGridLineColor;
		StyleSettings->RuleColor = DefaultBlueprintGridRuleColor;
		StyleSettings->CenterColor = DefaultBlueprintGridCenterColor;
		GraphSettings->DefaultCommentNodeTitleColor = DefaultCommentColor;
	}

	StyleSettings->PostEditChange();
	GraphSettings->PostEditChange();
	StyleSettings->SaveConfig();
}

void FColorizer::ApplyParameters()
{
	ApplyFonts();

	BrushDatabase->GetDynamicMaterial("GreyBase")->SetVectorParameterValue("Color", FLinearColor::FromSRGBColor(GreyBase));
	BrushDatabase->GetDynamicMaterial("GreyLight")->SetVectorParameterValue("Color", FLinearColor::FromSRGBColor(GreyLight));
	BrushDatabase->GetDynamicMaterial("GreyDark")->SetVectorParameterValue("Color", FLinearColor::FromSRGBColor(GreyDark));
	BrushDatabase->GetDynamicMaterial("Debug")->SetVectorParameterValue("Color", FLinearColor::FromSRGBColor(DebugRed));

	BrushDatabase->GetDynamicMaterial("HoverDark")->SetVectorParameterValue("Color", FLinearColor::FromSRGBColor(HoverDark));
	BrushDatabase->GetDynamicMaterial("HoverBase")->SetVectorParameterValue("Color", FLinearColor::FromSRGBColor(HoverBase));
	BrushDatabase->GetDynamicMaterial("HoverBaseBright")->SetVectorParameterValue("Color", FLinearColor::FromSRGBColor(HoverBaseBright));

	BrushDatabase->GetDynamicMaterial("Primary")->SetVectorParameterValue("Color", FLinearColor::FromSRGBColor(Primary));
	BrushDatabase->SetSlateColor("TextColor", FLinearColor::FromSRGBColor(TextColor));
	BrushDatabase->GetDynamicMaterial("ScrollbarColor")->SetVectorParameterValue("Color", FLinearColor::FromSRGBColor(ScrollbarColor));
	BrushDatabase->GetDynamicMaterial("MainWindowColor")->SetVectorParameterValue("Color", FLinearColor::FromSRGBColor(MainWindowColor));
	BrushDatabase->GetDynamicMaterial("ChildWindowColor")->SetVectorParameterValue("Color", FLinearColor::FromSRGBColor(ChildWindowColor));

	BrushDatabase->SetSlateColor("GridLine", FLinearColor::FromSRGBColor(GridLineColor));
	BrushDatabase->SetSlateColor("GridRule", FLinearColor::FromSRGBColor(GridRuleColor));
	BrushDatabase->SetSlateColor("GridCenter", FLinearColor::FromSRGBColor(GridCenterColor));

	ApplyEditorColors();

	BrushDatabase->GetDynamicMaterial("RegularNode_body")->SetVectorParameterValue("Background", FLinearColor::FromSRGBColor(RegularNodeBackground));
	BrushDatabase->GetDynamicMaterial("RegularNode_body")->SetVectorParameterValue("Border", FLinearColor::FromSRGBColor(RegularNodeBorder));
	BrushDatabase->GetDynamicMaterial("RegularNode_body")->SetScalarParameterValue("Radius", DarkerNodesSettings->BlueprintRegularNodeRadius);

	// The outline grows outward from the node body: the shadow brush is 10px bigger than the node on each side
	const int32 OutlineThickness = FMath::Clamp(DarkerNodesSettings->SelectionOutlineThickness, 1, 6);
	const float OutlineOffset = OutlineThickness - 1;

	BrushDatabase->GetDynamicMaterial("RegularNode_shadow_selected")->SetScalarParameterValue("BorderWidth", OutlineThickness);
	BrushDatabase->GetDynamicMaterial("VarNode_shadow_selected")->SetScalarParameterValue("BorderWidth", OutlineThickness);

	BrushDatabase->GetDynamicMaterial("RegularNode_shadow_selected")->SetScalarParameterValue("Radius", DarkerNodesSettings->BlueprintRegularNodeRadius + 2);
	BrushDatabase->GetDynamicMaterial("RegularNode_shadow_selected")->SetVectorParameterValue("Border", Primary);
	BrushDatabase->GetDynamicMaterial("RegularNode_shadow_selected")->SetVectorParameterValue("Background", Primary.WithAlpha(0.0f));

	BrushDatabase->GetDynamicMaterial("RegularNode_color_spill")->SetScalarParameterValue("Radius", DarkerNodesSettings->BlueprintRegularNodeRadius);
	BrushDatabase->GetDynamicMaterial("RegularNode_color_spill")->SetVectorParameterValue("Border", FLinearColor::FromSRGBColor(MixColor(FColor::Black, FColor::White, DarkerNodesSettings->BlueprintNodeHeaderSaturation)));
	BrushDatabase->GetDynamicMaterial("RegularNode_color_spill")->SetVectorParameterValue("Background", FLinearColor::FromSRGBColor(MixColor(FColor::Black, FColor::White, DarkerNodesSettings->BlueprintNodeHeaderSaturation)));
	BrushDatabase->GetDynamicMaterial("RegularNode_color_spill")->SetScalarParameterValue("Alpha", DarkerNodesSettings->BlueprintNodeHeaderOpacity);

	BrushDatabase->GetDynamicMaterial("PanelDark")->SetVectorParameterValue("Background", FLinearColor::FromSRGBColor(GreyDark));
	BrushDatabase->GetDynamicMaterial("PanelDark")->SetVectorParameterValue("Border", FLinearColor::FromSRGBColor(GreyBase));

	BrushDatabase->GetDynamicMaterial("VarNode_body")->SetVectorParameterValue("Background", FLinearColor::FromSRGBColor(VarNodeBackground));
	BrushDatabase->GetDynamicMaterial("VarNode_body")->SetVectorParameterValue("Border", FLinearColor::FromSRGBColor(VarNodeBorder));
	BrushDatabase->GetDynamicMaterial("VarNode_body")->SetScalarParameterValue("Radius", DarkerNodesSettings->BlueprintVarNodeRadius);

	BrushDatabase->GetDynamicMaterial("VarNode_shadow_selected")->SetScalarParameterValue("Radius", DarkerNodesSettings->BlueprintVarNodeRadius + 2);
	BrushDatabase->GetDynamicMaterial("VarNode_shadow_selected")->SetVectorParameterValue("Border", Primary);
	BrushDatabase->GetDynamicMaterial("VarNode_shadow_selected")->SetVectorParameterValue("Background", Primary.WithAlpha(0.0f));

	if (DarkerNodesSettings->ExtendNodeBody)
	{
		BrushDatabase->GetDynamicMaterial("RegularNode_body")->SetVectorParameterValue("Padding", FLinearColor(0, 0, 0, 0));
		BrushDatabase->GetDynamicMaterial("VarNode_body")->SetVectorParameterValue("Padding", FLinearColor(0, 0, 0, 0));
		BrushDatabase->GetDynamicMaterial("RegularNode_shadow_selected")->SetVectorParameterValue("Padding", FLinearColor(10, 10, 10, 10) - FLinearColor(OutlineOffset, OutlineOffset, OutlineOffset, OutlineOffset));
		BrushDatabase->GetDynamicMaterial("VarNode_shadow_selected")->SetVectorParameterValue("Padding", FLinearColor(10, 10, 10, 10) - FLinearColor(OutlineOffset, OutlineOffset, OutlineOffset, OutlineOffset));
		BrushDatabase->GetDynamicMaterial("RegularNode_color_spill")->SetVectorParameterValue("Padding", FLinearColor(1, 1, 0, 0));
	}
	else
	{
		BrushDatabase->GetDynamicMaterial("RegularNode_body")->SetVectorParameterValue("Padding", FLinearColor(4, 2, 4, 2));
		BrushDatabase->GetDynamicMaterial("VarNode_body")->SetVectorParameterValue("Padding", FLinearColor(4, 2, 4, 2));
		BrushDatabase->GetDynamicMaterial("RegularNode_shadow_selected")->SetVectorParameterValue("Padding", FLinearColor(14, 12, 14, 12) - FLinearColor(OutlineOffset, OutlineOffset, OutlineOffset, OutlineOffset));
		BrushDatabase->GetDynamicMaterial("VarNode_shadow_selected")->SetVectorParameterValue("Padding", FLinearColor(14, 12, 14, 12) - FLinearColor(OutlineOffset, OutlineOffset, OutlineOffset, OutlineOffset));
		BrushDatabase->GetDynamicMaterial("RegularNode_color_spill")->SetVectorParameterValue("Padding", FLinearColor(5, 3, 0, 0));
	}
}
