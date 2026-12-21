/* Copyright (C) 2021 Hugo ATTAL - All Rights Reserved
* This plugin is downloadable from the Unreal Engine Marketplace
*/

#include "Colorizer.h"
#include "Interfaces/IPluginManager.h"
#include "ISettingsEditorModule.h"
#include "GraphEditorSettings.h"
#include "Popup/DNUpdatePopup.h"
#include "Styling/AppStyle.h"
#include "Styling/StyleColors.h"
#include "Misc/CoreDelegates.h"
#include "Runtime/Launch/Resources/Version.h"
#include "Settings/EditorStyleSettings.h"
#include "Lib/UserConfig.h"

DEFINE_LOG_CATEGORY(LogDarkerNodes);

namespace
{
	const EStyleColor ThemeStyleColors[] = {
		EStyleColor::Background,
		EStyleColor::Title,
		EStyleColor::WindowBorder,
		EStyleColor::Foldout,
		EStyleColor::Input,
		EStyleColor::InputOutline,
		EStyleColor::Recessed,
		EStyleColor::Panel,
		EStyleColor::Header,
		EStyleColor::Dropdown,
		EStyleColor::DropdownOutline,
		EStyleColor::Hover,
		EStyleColor::Hover2,
		EStyleColor::White25,
		EStyleColor::Highlight,
		EStyleColor::Primary,
		EStyleColor::PrimaryHover,
		EStyleColor::PrimaryPress,
		EStyleColor::Secondary,
		EStyleColor::Foreground,
		EStyleColor::ForegroundHover,
		EStyleColor::ForegroundInverted,
		EStyleColor::ForegroundHeader,
		EStyleColor::Select,
		EStyleColor::SelectInactive,
		EStyleColor::SelectParent,
		EStyleColor::SelectHover,
		EStyleColor::Notifications
	};
}

FColorizer::FColorizer()
{
	LoadDatabase();

	const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("DarkerNodes"));
	PluginDirectory = Plugin->GetBaseDir();
	CurrentPluginVersion = Plugin->GetDescriptor().VersionName;
	ThemeDirectory = PluginDirectory + FString("/Resources/Theme");
	FontsDirectory = PluginDirectory + FString("/Resources/Fonts");

	DNUserConfig::Initialize();
	GlobalSettingsFile = DNUserConfig::GetFilePath();

	DarkerNodesSettings = GetMutableDefault<UDarkerNodesSettings>();

	SettingChangedHandle = DarkerNodesSettings->OnSettingChanged().AddRaw(this, &FColorizer::Reload);
	PostEngineInitHandle = FCoreDelegates::GetOnPostEngineInit().AddLambda([this]()
	{
		if (DarkerNodesSettings->UpdateMaterials || DarkerNodesSettings->PluginVersionUpdate != CurrentPluginVersion)
		{
			DarkerNodesSettings->UpdateMaterials = false;
			DarkerNodesSettings->PluginVersionUpdate = CurrentPluginVersion;
			DarkerNodesSettings->SaveConfig();

			// The global settings are loaded on top of the project ones at startup, so they must hold the same version
			if (DarkerNodesSettings->UseGlobalSettings)
			{
				DarkerNodesSettings->SaveConfig(CPF_Config, *GlobalSettingsFile);
			}

			// Only recompile here: saving into the plugin folder at startup triggers source control and validation
			BrushDatabase->UpdateMaterials(false);
		}
	});

	AppStyle = static_cast<FSlateStyleSet*>(const_cast<ISlateStyle*>(&FAppStyle::Get()));
	CurrentTheme = const_cast<FStyleTheme*>(&USlateThemeManager::Get().GetCurrentTheme());

	if (DarkerNodesSettings->UseGlobalSettings && DNUserConfig::HasGlobalSettings(DarkerNodesSettings))
	{
		DarkerNodesSettings->LoadConfig(nullptr, *GlobalSettingsFile);
	}

	DefaultColors = CurrentTheme->LoadedDefaultColors;

	const UEditorStyleSettings* StyleSettings = GetDefault<UEditorStyleSettings>();
	DefaultSelectionColor = StyleSettings->SelectionColor;
	DefaultCommentColor = GetDefault<UGraphEditorSettings>()->DefaultCommentNodeTitleColor;

	ReloadStyle();
}

void FColorizer::Shutdown()
{
	FCoreDelegates::GetOnPostEngineInit().Remove(PostEngineInitHandle);

	if (UObjectInitialized())
	{
		DarkerNodesSettings->OnSettingChanged().Remove(SettingChangedHandle);
	}
}

void FColorizer::LoadDatabase()
{
	BrushDatabase = NewObject<UBrushDatabase>();

	BrushDatabase->CreateSlateBrush("GreyBase", "SolidColor.SolidColor");
	BrushDatabase->CreateSlateBrush("GreyDark", "SolidColor.SolidColor");
	BrushDatabase->CreateSlateBrush("GreyLight", "SolidColor.SolidColor");
	BrushDatabase->CreateSlateBrush("Debug", "SolidColor.SolidColor");

	BrushDatabase->CreateSlateBrush("HoverDark", "SolidColor.SolidColor");
	BrushDatabase->CreateSlateBrush("HoverBase", "SolidColor.SolidColor");
	BrushDatabase->CreateSlateBrush("HoverBaseBright", "SolidColor.SolidColor");

	BrushDatabase->CreateSlateBrush("Primary", "SolidColor.SolidColor");
	BrushDatabase->CreateSlateColor("TextColor");
	BrushDatabase->CreateSlateBrush("ScrollbarColor", "SolidColor.SolidColor");
	BrushDatabase->CreateSlateBrush("MainWindowColor", "SolidColor.SolidColor");
	BrushDatabase->CreateSlateBrush("ChildWindowColor", "SolidColor.SolidColor");

	BrushDatabase->CreateSlateColor("GridLine");
	BrushDatabase->CreateSlateColor("GridRule");
	BrushDatabase->CreateSlateColor("GridCenter");

	BrushDatabase->CreateSlateBrush("RegularNode_body", "Box.Box");
	BrushDatabase->CreateSlateBrush("VarNode_body", "Box.Box");
	BrushDatabase->CreateSlateBrush("RegularNode_shadow_selected", "Box.Box");
	BrushDatabase->CreateSlateBrush("VarNode_shadow_selected", "Box.Box");
	BrushDatabase->CreateSlateBrush("RegularNode_color_spill", "HeaderBox.HeaderBox");

	BrushDatabase->CreateSlateBrush("PanelDark", "Panel.Panel");
}

void FColorizer::ResetColors()
{
	GreyDark = FColor(20, 20, 20);
	GreyBase = FColor(40, 40, 40);
	GreyLight = FColor(120, 120, 120);

	TextColor = FColor(200, 200, 200);
}

void FColorizer::ReloadStyle()
{
	if (!DarkerNodesSettings->MasterActivate)
	{
		return;
	}

	ResetColors();

	FStyleTheme* ActiveTheme = const_cast<FStyleTheme*>(&USlateThemeManager::Get().GetCurrentTheme());
	if (CurrentTheme != ActiveTheme)
	{
		CurrentTheme = ActiveTheme;
		DefaultColors = CurrentTheme->LoadedDefaultColors;
	}

	const bool ApplyGlobalThemeColors = DarkerNodesSettings->ThemeColorScope == EThemeColorScope::EditorAndBlueprint;
	const bool ApplyBlueprintColors = DarkerNodesSettings->ThemeColorScope != EThemeColorScope::Disabled;
	
	if (ApplyBlueprintColors && DarkerNodesSettings->Preset != EPresets::SelectPreset)
	{
		switch (DarkerNodesSettings->Preset)
		{
		case EPresets::Coolest:
			DarkerNodesSettings->ThemeLuminosity = 0;
			DarkerNodesSettings->ThemeSaturation = 40;
			DarkerNodesSettings->ThemeHue = 220;
			break;
		case EPresets::Cooler:
			DarkerNodesSettings->ThemeLuminosity = 0;
			DarkerNodesSettings->ThemeSaturation = 25;
			DarkerNodesSettings->ThemeHue = 220;
			break;
		case EPresets::Cool:
			DarkerNodesSettings->ThemeLuminosity = 0;
			DarkerNodesSettings->ThemeSaturation = 10;
			DarkerNodesSettings->ThemeHue = 220;
			break;
		case EPresets::Default:
			DarkerNodesSettings->ThemeLuminosity = 0;
			DarkerNodesSettings->ThemeSaturation = 0;
			DarkerNodesSettings->ThemeHue = 220;
			break;
		case EPresets::Warm:
			DarkerNodesSettings->ThemeLuminosity = 0;
			DarkerNodesSettings->ThemeSaturation = 10;
			DarkerNodesSettings->ThemeHue = 30;
			break;
		case EPresets::Warmer:
			DarkerNodesSettings->ThemeLuminosity = 0;
			DarkerNodesSettings->ThemeSaturation = 25;
			DarkerNodesSettings->ThemeHue = 30;
			break;
		case EPresets::Warmest:
			DarkerNodesSettings->ThemeLuminosity = 0;
			DarkerNodesSettings->ThemeSaturation = 40;
			DarkerNodesSettings->ThemeHue = 30;
			break;
		case EPresets::CoolLight:
			DarkerNodesSettings->ThemeLuminosity = 30;
			DarkerNodesSettings->ThemeSaturation = 10;
			DarkerNodesSettings->ThemeHue = 220;
			break;
		case EPresets::DefaultLight:
			DarkerNodesSettings->ThemeLuminosity = 30;
			DarkerNodesSettings->ThemeSaturation = 0;
			DarkerNodesSettings->ThemeHue = 220;
			break;
		case EPresets::WarmLight:
			DarkerNodesSettings->ThemeLuminosity = 30;
			DarkerNodesSettings->ThemeSaturation = 10;
			DarkerNodesSettings->ThemeHue = 30;
			break;
		default:
			break;
		}

		DarkerNodesSettings->Preset = EPresets::SelectPreset;
		DarkerNodesSettings->SaveConfig();
	}

	const float Shift = FMath::Pow(FMath::Abs((float)DarkerNodesSettings->ThemeLuminosity / 100.0f), 2) * 0.8f * FMath::Sign(DarkerNodesSettings->ThemeLuminosity);
	TArray<FColor> ThemeColors;
	ThemeColors.SetNum(DefaultColors.Num());
	
	for (const auto Color: ThemeStyleColors)
	{
		const int32 ColorIndex = static_cast<int32>(Color);
		FColor ThemeColor = DefaultColors[ColorIndex].ToFColorSRGB();

		if (ApplyBlueprintColors)
		{
			if (Color != EStyleColor::Foreground || !DarkerNodesSettings->KeepForegroundLuminosity)
			{
				ThemeColor = ShiftLight(ThemeColor, Shift);
			}

			ThemeColor = ShiftSaturation(ThemeColor, DarkerNodesSettings->ThemeSaturation/100.0f, DarkerNodesSettings->ThemeHue);
			if (DarkerNodesSettings->LightTheme)
			{
				ThemeColor = InvertLight(ThemeColor);
			}
		}

		ThemeColors[ColorIndex] = ThemeColor;
		CurrentTheme->LoadedDefaultColors[ColorIndex] = ApplyGlobalThemeColors
			? ThemeColor
			: DefaultColors[ColorIndex];
		USlateThemeManager::Get().ResetActiveColorToDefault(Color);
	}

	const auto GetThemeColor = [&ThemeColors](EStyleColor Color) -> const FColor&
	{
		return ThemeColors[static_cast<int32>(Color)];
	};

	GreyDark = GetThemeColor(EStyleColor::Background);
	GreyBase = GetThemeColor(EStyleColor::Panel);
	GreyLight = GetThemeColor(EStyleColor::Header);
	Primary = GetThemeColor(EStyleColor::Primary);

	ScrollbarColor = GreyDark;
	MainWindowColor = GreyBase;
	ChildWindowColor = GreyBase;

	RegularNodeBackground = MixColor(FColor::Black, GreyDark, 0.5f).WithAlpha(255 * 0.75f);
	RegularNodeBorder = MixColor(FColor::Black, GreyDark, 0.5f);

	
	VarNodeBackground = GreyLight.WithAlpha(255 * DarkerNodesSettings->BlueprintVarNodeOpacity);
	VarNodeBorder = GreyLight;

	if (!DarkerNodesSettings->DisableUMGGrid)
	{
		GridLineColor = MixColor(GreyDark, GreyBase, 0.5f);
		GridRuleColor = GreyBase;
		GridCenterColor = MixColor(GreyBase, GreyLight, DarkerNodesSettings->OriginAxisOpacity);
	}
	else
	{
		GridLineColor = GreyDark;
		GridRuleColor = GreyDark;
		GridCenterColor = MixColor(GreyDark, GreyLight, DarkerNodesSettings->OriginAxisOpacity);
	}

	// Comment bubbles are tinted with this color, so it must stand out from the graph background
	CommentColor = MixColor(GreyBase, GreyLight, 0.5f);

	if (ApplyGlobalThemeColors && DarkerNodesSettings->UseColorCustomization)
	{
		TextColor = DarkerNodesSettings->TextColor;
	}

	if (ApplyGlobalThemeColors && DarkerNodesSettings->UseWindowCustomization)
	{
		MainWindowColor = DarkerNodesSettings->MainWindowColor;
		ChildWindowColor = DarkerNodesSettings->ChildWindowColor;
	}

	if (ApplyBlueprintColors && DarkerNodesSettings->UseBlueprintColorCustomization)
	{
		GridLineColor = DarkerNodesSettings->GridLineColor;
		GridRuleColor = DarkerNodesSettings->GridRuleColor;
		GridCenterColor = DarkerNodesSettings->GridCenterColor;

		RegularNodeBackground = DarkerNodesSettings->RegularNodeBackground;
		RegularNodeBorder = DarkerNodesSettings->RegularNodeBorder;
		VarNodeBackground = DarkerNodesSettings->VarNodeBackground;
		VarNodeBorder = DarkerNodesSettings->VarNodeBorder;
	}

	HoverDark = MixColor(GreyDark, Primary, 0.1f);
	HoverBase = MixColor(GreyBase, Primary, 0.1f);
	HoverBaseBright = MixColor(GreyBase, Primary, 0.5f);

	if (ApplyBlueprintColors && DarkerNodesSettings->OverwriteColors)
	{
		if (ApplyGlobalThemeColors && !DarkerNodesSettings->UseColorCustomization)
		{
			DarkerNodesSettings->TextColor = TextColor;
		}

		if (ApplyGlobalThemeColors && !DarkerNodesSettings->UseWindowCustomization)
		{
			DarkerNodesSettings->MainWindowColor = MainWindowColor;
			DarkerNodesSettings->ChildWindowColor = ChildWindowColor;
		}

		if (!DarkerNodesSettings->UseBlueprintColorCustomization)
		{
			DarkerNodesSettings->GridLineColor = GridLineColor;
			DarkerNodesSettings->GridRuleColor = GridRuleColor;
			DarkerNodesSettings->GridCenterColor = GridCenterColor;

			DarkerNodesSettings->RegularNodeBackground = RegularNodeBackground;
			DarkerNodesSettings->RegularNodeBorder = RegularNodeBorder;
			DarkerNodesSettings->VarNodeBackground = VarNodeBackground;
			DarkerNodesSettings->VarNodeBorder = VarNodeBorder;
		}
	}

	ApplyParameters();
}

void FColorizer::Color()
{
	if (!DarkerNodesSettings->MasterActivate)
	{
		return;
	}

	if (!FApp::HasProjectName())
	{
		return;
	}

	if (DarkerNodesSettings->ActivatePopupOnUpdate)
	{
		DNUpdatePopup::Register();
	}

	ColorText();
	ColorGraph();

	ReloadTextureResources();
}


void FColorizer::ReloadTextureResources()
{
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().GetRenderer()->ReloadTextureResources();
	}
}

void FColorizer::Reload(UObject* Object, struct FPropertyChangedEvent& Property)
{
	const FName PropertyName = Property.GetPropertyName();

	if (DarkerNodesSettings->ReloadDefaultStyle)
	{
		UE_LOG(LogDarkerNodes, Log, TEXT("Reloading default style..."));
		UEditorStyleSettings* StyleSettings = GetMutableDefault<UEditorStyleSettings>();
		StyleSettings->SelectionColor = FLinearColor(0.728f, 0.364f, 0.003f);
		StyleSettings->RegularColor = FLinearColor(0.035f, 0.035f, 0.035f);
		StyleSettings->RuleColor = FLinearColor(0.008f, 0.008f, 0.008f);
		StyleSettings->CenterColor = FLinearColor::Black;
		StyleSettings->bUseGrid = true;
		StyleSettings->SaveConfig();
		UE_LOG(LogDarkerNodes, Log, TEXT("Default style reloaded"));

		DarkerNodesSettings->ReloadDefaultStyle = false;
	}

	if (PropertyName == "UseGlobalSettings")
	{
		if (DarkerNodesSettings->UseGlobalSettings)
		{
			if (DNUserConfig::HasGlobalSettings(DarkerNodesSettings))
			{
				DarkerNodesSettings->LoadConfig(nullptr, *GlobalSettingsFile);
			}
			else
			{
				DarkerNodesSettings->SaveConfig(CPF_Config, *GlobalSettingsFile);
			}
		}
	}

	if (DarkerNodesSettings->LoadGlobalSettings)
	{
		DNUserConfig::ReloadFromDisk();
		if (DNUserConfig::HasGlobalSettings(DarkerNodesSettings))
		{
			DarkerNodesSettings->LoadConfig(nullptr, *GlobalSettingsFile);
		}
		DarkerNodesSettings->LoadGlobalSettings = false;
	}

	if (DarkerNodesSettings->ReloadTextureResources)
	{
		DarkerNodesSettings->ReloadTextureResources = false;
		ReloadTextureResources();
	}

	if (DarkerNodesSettings->UpdateMaterials)
	{
		DarkerNodesSettings->UpdateMaterials = false;
		BrushDatabase->UpdateMaterials(true);
	}

	if (!DarkerNodesSettings->MasterActivate)
	{
		return;
	}

	ReloadStyle();

	ISettingsEditorModule* SettingsEditorModule = FModuleManager::GetModulePtr<ISettingsEditorModule>("SettingsEditor");
	if (SettingsEditorModule)
	{
		UEditorStyleSettings* StyleSettings = GetMutableDefault<UEditorStyleSettings>();
		StyleSettings->bUseGrid = !DarkerNodesSettings->DisableBlueprintGrid;
		StyleSettings->SaveConfig();

		if (PropertyName == "FontSize" || PropertyName == "FontFamily"
			|| PropertyName == "ActivateBlueprintTheme" || PropertyName == "BlueprintVarNodeLine")
		{
			SettingsEditorModule->OnApplicationRestartRequired();
		}
	}

	DarkerNodesSettings->SaveConfig();

	if (DarkerNodesSettings->UseGlobalSettings)
	{
		DarkerNodesSettings->SaveConfig(CPF_Config, *GlobalSettingsFile);
	}
}

FColor FColorizer::MixColor(FColor Base, FColor Layer, float Alpha) const
{
	Base.R = FMath::Lerp(Base.R, Layer.R, Alpha);
	Base.G = FMath::Lerp(Base.G, Layer.G, Alpha);
	Base.B = FMath::Lerp(Base.B, Layer.B, Alpha);
	return Base;
}
