#include "Creator/SPangeaCreatorPanels.h"

#include "Editor.h"
#include "IDetailsView.h"
#include "Misc/MessageDialog.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "Styling/AppStyle.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Workflow/SWizard.h"

#include "Creator/PangeaCreatorLibrary.h"
#include "Creator/PangeaCreatorRequests.h"
#include "Creator/PangeaCreatorRules.h"
#include "Definitions/PangeaCreatureDefinition.h"

#define LOCTEXT_NAMESPACE "PangeaCreatorPanels"

namespace PangeaCreatorPanelsHelpers
{
/** Properties of Object. With a category, only that one. */
static TSharedRef<IDetailsView> MakeDetails(UObject* const Object, const FName Category = NAME_None)
{
	FDetailsViewArgs Settings;
	Settings.bAllowSearch = false;
	Settings.bHideSelectionTip = true;
	Settings.NameAreaSettings = FDetailsViewArgs::HideNameArea;

	const TSharedRef<IDetailsView> Details = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor")).CreateDetailView(Settings);
	if (!Category.IsNone())
	{
		Details->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda(
			[Category](const FPropertyAndParent& Property)
			{
				// Fields inside a struct or list have categories of their own; the outermost one decides.
				const FProperty& Outermost = Property.ParentProperties.IsEmpty() ? Property.Property : *Property.ParentProperties.Last();
				return Outermost.GetMetaData(TEXT("Category")) == Category.ToString();
			}));
	}

	Details->SetObject(Object);
	return Details;
}

static FText JoinLines(const TArray<FText>& Lines)
{
	FString Joined;
	for (const FText& Line : Lines)
	{
		Joined += TEXT("- ") + Line.ToString() + TEXT("\n");
	}

	return FText::FromString(Joined);
}

static TSharedRef<SWidget> MakeTitle(const FText& Text)
{
	return SNew(STextBlock).Text(Text).Font(FAppStyle::Get().GetFontStyle("HeadingExtraSmall"));
}

static void OpenAsset(UObject* const Asset)
{
	GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Asset);
}

/** Page after something was made: what is left to do, and placing it at once. */
static TSharedRef<SWidget> MakeDonePage(UObject& Asset, const TArray<FText>& Messages, UPangeaPlacement* const Placement, const FSimpleDelegate& OnStartOver)
{
	const TSharedRef<SVerticalBox> Page = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f)
		[
			MakeTitle(FText::Format(LOCTEXT("Made", "{0} is ready"), FText::FromString(Asset.GetName())))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f, 0.0f)
		[
			SNew(STextBlock).AutoWrapText(true).Text(JoinLines(Messages))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 4.0f, 0.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("OpenAsset", "Open it"))
				.OnClicked_Lambda([WeakAsset = TWeakObjectPtr<UObject>(&Asset)]()
					{
						if (WeakAsset.IsValid())
						{
							OpenAsset(WeakAsset.Get());
						}

						return FReply::Handled();
					})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton)
				.Text(LOCTEXT("StartOver", "Make another"))
				.OnClicked_Lambda([OnStartOver]()
					{
						OnStartOver.ExecuteIfBound();
						return FReply::Handled();
					})
			]
		];

	if (Placement != nullptr)
	{
		Page->AddSlot().FillHeight(1.0f)[SNew(SPangeaPlacePanel).Placement(Placement)];
	}

	return Page;
}
} // namespace PangeaCreatorPanelsHelpers

// ------------------------------------------------------------
// ----------------------- NEW CREATURE -----------------------
// ------------------------------------------------------------

void SPangeaNewCreatureWizard::Construct(const FArguments& Arguments)
{
	ChildSlot[SAssignNew(Content, SBox)];
	StartOver();
}

void SPangeaNewCreatureWizard::StartOver()
{
	Request.Reset(NewObject<UPangeaNewCreature>());
	Review();

	Content->SetContent(
		SNew(SWizard)
		.ShowPageList(true)
		.ShowCancelButton(false)
		.FinishButtonText(LOCTEXT("CreateCreature", "Create"))
		.FinishButtonToolTip_Lambda([this]()
			{
				return Problems.IsEmpty() ? LOCTEXT("CreateReady", "Make the creature.") : PangeaCreatorPanelsHelpers::JoinLines(Problems);
			})
		.CanFinish_Lambda([this]() { return Problems.IsEmpty(); })
		.OnFinished(this, &SPangeaNewCreatureWizard::Create)
		+ SWizard::Page().Name(LOCTEXT("StartPage", "1. Start"))
		[
			MakePage(LOCTEXT("StartPage", "1. Start"), LOCTEXT("StartHelp", "Pick a creature that is close to what you want. Everything you do not change stays as it is there."), TEXT("Start"))
		]
		+ SWizard::Page().Name(LOCTEXT("BodyPage", "2. Body"))
		[
			MakePage(LOCTEXT("BodyPage", "2. Body"), LOCTEXT("BodyHelp", "Pick another body, or keep the one of the template and change its materials. Capsule and bones are suggestions: check them."),
				TEXT("Body"))
		]
		+ SWizard::Page().Name(LOCTEXT("AnimationPage", "3. Animation"))
		[
			MakePage(LOCTEXT("AnimationPage", "3. Animation"), LOCTEXT("AnimationHelp", "Only for a body with another skeleton. The clips are found by their names: check them. A missing clip is fine, except idle and walk."),
				TEXT("Animation"))
		]
		+ SWizard::Page().Name(LOCTEXT("BehaviourPage", "4. Behaviour"))
		[
			MakePage(LOCTEXT("BehaviourPage", "4. Behaviour"), LOCTEXT("BehaviourHelp", "The most important values. Senses, taming and the rest are in the definition, which opens when the creature is ready."),
				TEXT("Behaviour"))
		]
		+ SWizard::Page().Name(LOCTEXT("ReviewPage", "5. Create")).OnEnter(this, &SPangeaNewCreatureWizard::Review)
		[
			MakeReviewPage()
		]);
}

TSharedRef<SWidget> SPangeaNewCreatureWizard::MakePage(const FText& Title, const FText& Help, const FName Category)
{
	const TSharedRef<IDetailsView> Details = PangeaCreatorPanelsHelpers::MakeDetails(Request.Get(), Category);
	Details->OnFinishedChangingProperties().AddSPLambda(this, [this](const FPropertyChangedEvent&) { Review(); });

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f, 8.0f, 8.0f, 0.0f)
		[
			PangeaCreatorPanelsHelpers::MakeTitle(Title)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f)
		[
			SNew(STextBlock).AutoWrapText(true).Text(Help)
		]
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			Details
		];
}

TSharedRef<SWidget> SPangeaNewCreatureWizard::MakeReviewPage()
{
	return SNew(SScrollBox)
		+ SScrollBox::Slot().Padding(8.0f, 8.0f, 8.0f, 0.0f)
		[
			PangeaCreatorPanelsHelpers::MakeTitle(LOCTEXT("ReviewPage", "5. Create"))
		]
		+ SScrollBox::Slot().Padding(8.0f)
		[
			SNew(STextBlock)
			.Font(FAppStyle::Get().GetFontStyle("HeadingExtraSmall"))
			.Text_Lambda([this]()
				{
					return Problems.IsEmpty() ? LOCTEXT("Ready", "Ready. Press Create.") : LOCTEXT("NotReady", "Fix this first");
				})
		]
		+ SScrollBox::Slot().Padding(8.0f, 0.0f)
		[
			SNew(STextBlock)
			.AutoWrapText(true)
			.ColorAndOpacity(FAppStyle::Get().GetSlateColor("Colors.Error"))
			.Text_Lambda([this]() { return PangeaCreatorPanelsHelpers::JoinLines(Problems); })
		]
		+ SScrollBox::Slot().Padding(8.0f)
		[
			SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]() { return PangeaCreatorPanelsHelpers::JoinLines(Hints); })
		];
}

void SPangeaNewCreatureWizard::Review()
{
	UPangeaCreatorLibrary::ReviewNewCreature(Request.Get(), Problems, Hints);
}

void SPangeaNewCreatureWizard::Create()
{
	TArray<FText> Messages;
	UPangeaCreatureDefinition* const Creature = UPangeaCreatorLibrary::CreateCreature(Request.Get(), Messages);
	if (Creature == nullptr)
	{
		// Stay in the wizard: the answers are kept, and the last page shows what went wrong.
		Problems = Messages;
		return;
	}

	UPangeaPlacement* const Placement = NewObject<UPangeaPlacement>();
	Placement->Kind = Request->Temper == EPangeaCreatureTemper::Hostile ? EPangeaPlaceKind::CreatureGroup : EPangeaPlaceKind::Creature;
	Placement->Asset = Creature;
	Content->SetContent(PangeaCreatorPanelsHelpers::MakeDonePage(*Creature, Messages, Placement, FSimpleDelegate::CreateSP(this, &SPangeaNewCreatureWizard::StartOver)));
	PangeaCreatorPanelsHelpers::OpenAsset(Creature);
}

// ------------------------------------------------------------
// -------------------- NEW FROM TEMPLATE ---------------------
// ------------------------------------------------------------

void SPangeaNewFromTemplatePanel::Construct(const FArguments& Arguments)
{
	ChildSlot[SAssignNew(Content, SBox)];
	StartOver();
}

void SPangeaNewFromTemplatePanel::StartOver()
{
	Request.Reset(NewObject<UPangeaNewFromTemplate>());
	Message = LOCTEXT("TemplateHelp", "Copies something that works already. Then you only change what is different.");

	Content->SetContent(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			PangeaCreatorPanelsHelpers::MakeDetails(Request.Get())
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f)
		[
			SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]() { return Message; })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f).HAlign(HAlign_Left)
		[
			SNew(SButton)
			.Text(LOCTEXT("CreateFromTemplate", "Create"))
			.OnClicked_Lambda([this]()
				{
					Create();
					return FReply::Handled();
				})
		]);
}

void SPangeaNewFromTemplatePanel::Create()
{
	TArray<FText> Messages;
	UObject* const Asset = UPangeaCreatorLibrary::CreateFromTemplate(Request.Get(), Messages);
	if (Asset == nullptr)
	{
		Message = PangeaCreatorPanelsHelpers::JoinLines(Messages);
		return;
	}

	UPangeaPlacement* Placement = nullptr;
	if (const TOptional<EPangeaPlaceKind>& Kind = PangeaCreatorRules::Get(Request->Kind).Placement)
	{
		Placement = NewObject<UPangeaPlacement>();
		Placement->Kind = *Kind;
		Placement->Asset = Asset;
		Placement->Count = *Kind == EPangeaPlaceKind::ItemPickup ? 1 : Placement->Count;
	}

	Content->SetContent(PangeaCreatorPanelsHelpers::MakeDonePage(*Asset, Messages, Placement, FSimpleDelegate::CreateSP(this, &SPangeaNewFromTemplatePanel::StartOver)));
	PangeaCreatorPanelsHelpers::OpenAsset(Asset);
}

// ------------------------------------------------------------
// ------------------------- PLACEMENT ------------------------
// ------------------------------------------------------------

void SPangeaPlacePanel::Construct(const FArguments& Arguments)
{
	Request.Reset(Arguments._Placement != nullptr ? Arguments._Placement : NewObject<UPangeaPlacement>());
	Message = LOCTEXT("PlaceHelp", "Point the middle of the level view at the ground where it should stand, then press Place.");

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f)
		[
			PangeaCreatorPanelsHelpers::MakeTitle(LOCTEXT("PlaceTitle", "Place in the level"))
		]
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			PangeaCreatorPanelsHelpers::MakeDetails(Request.Get())
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f)
		[
			SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]() { return Message; })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f).HAlign(HAlign_Left)
		[
			SNew(SButton)
			.Text(LOCTEXT("PlaceButton", "Place"))
			.OnClicked_Lambda([this]()
				{
					Place();
					return FReply::Handled();
				})
		]
	];
}

void SPangeaPlacePanel::Place()
{
	FVector Ground = FVector::ZeroVector;
	if (!UPangeaCreatorLibrary::FindGroundInView(Ground))
	{
		Message = LOCTEXT("NoGround", "There is no ground in the middle of the level view.");
		return;
	}

	UPangeaCreatorLibrary::Place(Request.Get(), Ground, Message);
}

// ------------------------------------------------------------
// -------------------------- REMOVAL -------------------------
// ------------------------------------------------------------

void SPangeaRemovePanel::Construct(const FArguments& Arguments)
{
	Request.Reset(NewObject<UPangeaRemoval>());
	const TSharedRef<IDetailsView> Details = PangeaCreatorPanelsHelpers::MakeDetails(Request.Get());
	Details->OnFinishedChangingProperties().AddSPLambda(this, [this](const FPropertyChangedEvent&) { Review(); });
	Review();

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			Details
		]
		+ SVerticalBox::Slot().FillHeight(1.0f).Padding(8.0f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]() { return Message; })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(8.0f).HAlign(HAlign_Left)
		[
			SNew(SButton)
			.Text(LOCTEXT("RemoveButton", "Remove..."))
			.IsEnabled_Lambda([this]() { return bCanRemove; })
			.OnClicked_Lambda([this]()
				{
					Remove();
					return FReply::Handled();
				})
		]
	];
}

void SPangeaRemovePanel::Review()
{
	bCanRemove = false;
	if (Request->Asset == nullptr)
	{
		Message = LOCTEXT("RemoveHelp", "Pick something the Pangea menu made. You see what goes with it before anything is removed.");
		return;
	}

	TArray<FText> Parts;
	TArray<FText> Problems;
	UPangeaCreatorLibrary::ReviewRemoval(FSoftObjectPath(Request->Asset), Parts, Problems);
	bCanRemove = Problems.IsEmpty();
	Message = bCanRemove
		? FText::Format(LOCTEXT("RemoveParts", "This goes:\n{0}\nModels, textures and animations stay."), PangeaCreatorPanelsHelpers::JoinLines(Parts))
		: FText::Format(LOCTEXT("RemoveProblems", "It cannot be removed yet:\n{0}"), PangeaCreatorPanelsHelpers::JoinLines(Problems));
}

void SPangeaRemovePanel::Remove()
{
	// The level or the asset may have changed since it was picked.
	Review();
	if (!bCanRemove || FMessageDialog::Open(EAppMsgType::YesNo, EAppReturnType::No, Message, LOCTEXT("RemoveTitle", "Remove this content?")) != EAppReturnType::Yes)
	{
		return;
	}

	// The page must not hold the asset, or the Editor counts that as a use.
	const FSoftObjectPath Path(Request->Asset);
	Request->Asset = nullptr;
	TArray<FText> Messages;
	UPangeaCreatorLibrary::RemoveContent(Path, Messages);
	bCanRemove = false;
	Message = PangeaCreatorPanelsHelpers::JoinLines(Messages);
}

#undef LOCTEXT_NAMESPACE
