// Fill out your copyright notice in the Description page of Project Settings.

#include "UI/TamingWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "TimerManager.h"

#include "ANSUIPlayerSubsystem.h"
#include "CommonInputSubsystem.h"

namespace PangeaTamingWidgetNames
{
	static const FName Bar(TEXT("ProgressBar_323"));
	static const FName Label(TEXT("TextBlock_97"));
} // namespace PangeaTamingWidgetNames

void UTamingWidget::NativeConstruct()
{
	Super::NativeConstruct();

	BuildBar();
}

void UTamingWidget::BuildBar()
{
	UWidget* const Bar = GetWidgetFromName(PangeaTamingWidgetNames::Bar);
	UCanvasPanel* const Canvas = Bar != nullptr ? Cast<UCanvasPanel>(Bar->GetParent()) : nullptr;
	if (Canvas == nullptr || ZoneImage != nullptr)
	{
		return;
	}

	// Lie on top of the Blueprint's bar and follow its size: anchors inside its horizontal span place both parts.
	const FAnchorData BarLayout = CastChecked<UCanvasPanelSlot>(Bar->Slot)->GetLayout();
	const auto AddPart = [this, Canvas, &BarLayout](const FLinearColor& Color, const float ExtraHeight)
	{
		UImage* const Part = WidgetTree->ConstructWidget<UImage>();
		Part->SetColorAndOpacity(Color);
		UCanvasPanelSlot* const PartSlot = Canvas->AddChildToCanvas(Part);
		FAnchorData Layout = BarLayout;
		Layout.Offsets.Top -= ExtraHeight;
		Layout.Offsets.Bottom += 2.0f * ExtraHeight;
		PartSlot->SetLayout(Layout);
		return Part;
	};
	ZoneImage = AddPart(FLinearColor(0.25f, 0.75f, 0.3f, 0.9f), 2.0f);
	MarkerImage = AddPart(FLinearColor::White, 8.0f);
}

void UTamingWidget::StartRound(const FPangeaTamingRound& InRound, const float Seconds, const FText& InTitle)
{
	Round = InRound;
	Round.PlaceZone(FMath::FRand());
	Title = InTitle;

	GetWorld()->GetTimerManager().SetTimer(TimerHandle, this, &UTamingWidget::OnTimeExpired, FMath::Max(0.1f, Seconds), false);
}

bool UTamingWidget::IsRunning() const
{
	const UWorld* const World = GetWorld();
	return World != nullptr && World->GetTimerManager().IsTimerActive(TimerHandle);
}

void UTamingWidget::Finish(const bool bSuccess)
{
	// Clear the timer first: the listener closes this page, and closing a running page reports a failure.
	if (const UWorld* const World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(TimerHandle);
	}

	OnResult.Broadcast(bSuccess);
}

void UTamingWidget::NativeOnDeactivated()
{
	const bool bWasRunning = IsRunning();
	Super::NativeOnDeactivated();

	if (bWasRunning)
	{
		Finish(false);
	}
}

void UTamingWidget::NativeDestruct()
{
	const bool bWasRunning = IsRunning();
	Super::NativeDestruct();

	if (bWasRunning)
	{
		Finish(false);
	}
}

void UTamingWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const APlayerController* const PC = GetOwningPlayer();
	if (PC == nullptr || !IsRunning())
	{
		return;
	}

	UANSUIPlayerSubsystem* const UI = GetGameInstance()->GetSubsystem<UANSUIPlayerSubsystem>();
	TArray<FKey> ConfirmKeys;
	TArray<FKey> CancelKeys;

	if (UI != nullptr)
	{
		UI->TryGetKeysForAction(FUIActionTag::TryConvert(FGameplayTag::RequestGameplayTag(TEXT("UI.Action.Confirm"))), ConfirmKeys);
		UI->TryGetKeysForAction(FUIActionTag::TryConvert(FGameplayTag::RequestGameplayTag(TEXT("UI.Action.Cancel"))), CancelKeys);
	}

	if (ConfirmKeys.IsEmpty())
	{
		ConfirmKeys.Add(EKeys::E);
		ConfirmKeys.Add(EKeys::Gamepad_FaceButton_Bottom);
	}

	if (CancelKeys.IsEmpty())
	{
		CancelKeys.Add(EKeys::Escape);
		CancelKeys.Add(EKeys::Gamepad_FaceButton_Right);
	}

	const auto WasJustPressed = [PC](const FKey& Key) { return PC->WasInputKeyJustPressed(Key); };
	if (CancelKeys.ContainsByPredicate(WasJustPressed))
	{
		Finish(false);
		return;
	}

	Round.Advance(InDeltaTime);
	UpdateBar(InDeltaTime);

	// Name the key of the device in use; the list holds the keys of all devices.
	const UCommonInputSubsystem* const Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	const bool bGamepad = Input != nullptr && Input->GetCurrentInputType() == ECommonInputType::Gamepad;
	const FKey* const ShownKey = ConfirmKeys.FindByPredicate([bGamepad](const FKey& Key) { return Key.IsGamepadKey() == bGamepad; });
	UpdateLabel((ShownKey != nullptr ? *ShownKey : ConfirmKeys[0]).GetDisplayName());

	// The key that opened the page may be the confirm key too; that press must not count as a mistake.
	const float ReadySeconds = 0.3f;
	if (GetWorld()->GetTimerManager().GetTimerElapsed(TimerHandle) > ReadySeconds && ConfirmKeys.ContainsByPredicate(WasJustPressed))
	{
		Press();
	}
}

void UTamingWidget::Press()
{
	if (!IsRunning())
	{
		return;
	}

	bLastPressHit = Round.Press(FMath::FRand());
	PressFlash = 1.0f;

	if (Round.IsWon() || Round.IsLost())
	{
		Finish(Round.IsWon());
	}
}

void UTamingWidget::UpdateBar(const float InDeltaTime)
{
	UProgressBar* const Bar = Cast<UProgressBar>(GetWidgetFromName(PangeaTamingWidgetNames::Bar));
	if (Bar == nullptr || ZoneImage == nullptr || MarkerImage == nullptr)
	{
		return;
	}

	Bar->SetPercent(0.0f);

	const FAnchors BarAnchors = CastChecked<UCanvasPanelSlot>(Bar->Slot)->GetAnchors();
	const auto Place = [&BarAnchors](const UImage& Part, const float Start, const float End, const float Width)
	{
		UCanvasPanelSlot* const PartSlot = CastChecked<UCanvasPanelSlot>(Part.Slot);
		const float Left = FMath::Lerp(BarAnchors.Minimum.X, BarAnchors.Maximum.X, Start);
		const float Right = FMath::Lerp(BarAnchors.Minimum.X, BarAnchors.Maximum.X, End);
		PartSlot->SetAnchors(FAnchors(Left, BarAnchors.Minimum.Y, Right, BarAnchors.Maximum.Y));
		FMargin Offsets = PartSlot->GetOffsets();
		Offsets.Left = -0.5f * Width;
		// Equal anchors make the right offset a width; a span makes it an inset.
		Offsets.Right = Start < End ? 0.0f : Width;
		PartSlot->SetOffsets(Offsets);
	};
	Place(*ZoneImage, Round.GetZoneStart(), Round.GetZoneStart() + Round.ZoneSize, 0.0f);
	const float MarkerWidth = 6.0f;
	Place(*MarkerImage, Round.GetMarker(), Round.GetMarker(), MarkerWidth);

	const float FlashSeconds = 0.35f;
	PressFlash = FMath::Max(0.0f, PressFlash - InDeltaTime / FlashSeconds);
	const FLinearColor FlashColor = bLastPressHit ? FLinearColor(0.3f, 1.0f, 0.35f) : FLinearColor(1.0f, 0.15f, 0.1f);
	MarkerImage->SetColorAndOpacity(FMath::Lerp(FLinearColor::White, FlashColor, PressFlash));

	// The whole bar jumps on a mistake and swells on a hit, so the result is felt without reading.
	const float Shake = bLastPressHit ? 0.0f : FMath::Sin(PressFlash * 30.0f) * PressFlash * 10.0f;
	const float Swell = bLastPressHit ? 1.0f + 0.6f * PressFlash : 1.0f;
	for (UWidget* const Part : TArray<UWidget*>{ Bar, ZoneImage, MarkerImage })
	{
		Part->SetRenderTranslation(FVector2D(Shake, 0.0));
		Part->SetRenderScale(FVector2D(1.0, Swell));
	}
}

void UTamingWidget::UpdateLabel(const FText& ConfirmKeyName)
{
	if (UTextBlock* const Label = Cast<UTextBlock>(GetWidgetFromName(PangeaTamingWidgetNames::Label)))
	{
		const float SecondsLeft = GetWorld()->GetTimerManager().GetTimerRemaining(TimerHandle);
		Label->SetText(FText::Format(
			NSLOCTEXT("PangeaUI", "TamingRound", "{0}\nPress {1} while the marker is in the green\nCalmed {2}/{3}   Mistakes {4}/{5}   {6}s"),
			Title,
			ConfirmKeyName,
			FText::AsNumber(Round.GetHits()),
			FText::AsNumber(Round.HitsNeeded),
			FText::AsNumber(Round.GetMisses()),
			FText::AsNumber(Round.MissesAllowed),
			FText::AsNumber(FMath::Max(0, FMath::CeilToInt(SecondsLeft)))));
	}
}

void UTamingWidget::OnTimeExpired()
{
	Finish(false);
}
