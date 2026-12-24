#include "UI/PangeaNotificationListWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

#include "ANSUIPlayerSubsystem.h"

namespace PangeaNotificationTiming
{
	constexpr float AppearSeconds = 0.25f;
	constexpr float FlashSeconds = 0.6f;
	constexpr float FadeSeconds = 0.45f;
	constexpr float SlideDistance = 90.0f;
} // namespace PangeaNotificationTiming

float UPangeaNotificationListWidget::GetReadingSeconds(const FText& Message, const float MinimumSeconds)
{
	// About 15 characters per second is a comfortable subtitle pace.
	const float CharactersPerSecond = 15.0f;
	const float NoticeSeconds = 1.5f;
	const float LongestSeconds = 14.0f;
	const float ReadingSeconds = NoticeSeconds + Message.ToString().Len() / CharactersPerSecond;
	return FMath::Clamp(ReadingSeconds, FMath::Min(MinimumSeconds, LongestSeconds), LongestSeconds);
}

void UPangeaNotificationListWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	List = WidgetTree->ConstructWidget<UVerticalBox>();
	WidgetTree->RootWidget = List;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UPangeaNotificationListWidget::NativeConstruct()
{
	Super::NativeConstruct();

	const UGameInstance* const GameInstance = GetGameInstance();
	if (UANSUIPlayerSubsystem* const UI = GameInstance != nullptr ? GameInstance->GetSubsystem<UANSUIPlayerSubsystem>() : nullptr)
	{
		UI->OnNotificationRequested.AddUniqueDynamic(this, &UPangeaNotificationListWidget::AddNotification);
	}
}

void UPangeaNotificationListWidget::NativeDestruct()
{
	const UGameInstance* const GameInstance = GetGameInstance();
	if (UANSUIPlayerSubsystem* const UI = GameInstance != nullptr ? GameInstance->GetSubsystem<UANSUIPlayerSubsystem>() : nullptr)
	{
		UI->OnNotificationRequested.RemoveDynamic(this, &UPangeaNotificationListWidget::AddNotification);
	}

	Super::NativeDestruct();
}

void UPangeaNotificationListWidget::AddNotification(const FText& Message, const float Duration)
{
	using namespace PangeaNotificationTiming;

	if (Message.IsEmpty() || List == nullptr)
	{
		return;
	}

	const float Lifetime = GetReadingSeconds(Message, Duration);
	for (FCard& Card : Cards)
	{
		const bool bFading = Card.Age > Card.Lifetime - FadeSeconds;
		if (!bFading && Card.Label.IsValid() && Card.Message.EqualTo(Message))
		{
			++Card.Count;
			Card.Age = AppearSeconds; // Stay in place, but flash again.
			Card.Lifetime = Lifetime;
			Card.Label->SetText(FText::Format(NSLOCTEXT("PangeaNotifications", "Repeated", "{0}  x{1}"), Message, FText::AsNumber(Card.Count)));
			return;
		}
	}

	UTextBlock* const Label = WidgetTree->ConstructWidget<UTextBlock>();
	FSlateFontInfo Font = Label->GetFont();
	Font.Size = FontSize;
	Label->SetFont(Font);
	Label->SetAutoWrapText(true);
	Label->SetText(Message);
	Label->SetShadowOffset(FVector2D(1.0, 1.0));

	UBorder* const Border = WidgetTree->ConstructWidget<UBorder>();
	const float CornerRadius = 6.0f;
	const float OutlineWidth = 1.5f;
	Border->SetBrush(FSlateRoundedBoxBrush(CardColor, CornerRadius, AccentColor, OutlineWidth));
	Border->SetPadding(FMargin(16.0f, 10.0f));
	Border->SetContent(Label);
	Border->SetRenderOpacity(0.0f);

	UVerticalBoxSlot* const CardSlot = List->AddChildToVerticalBox(Border);
	CardSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	CardSlot->SetHorizontalAlignment(HAlign_Fill);

	FCard& NewCard = Cards.AddDefaulted_GetRef();
	NewCard.Message = Message;
	NewCard.Border = Border;
	NewCard.Label = Label;
	NewCard.Lifetime = Lifetime;

	// Push the oldest cards out by moving them to the start of their fade.
	for (int32 Index = 0; Index < Cards.Num() - MaxCards; ++Index)
	{
		Cards[Index].Lifetime = FMath::Min(Cards[Index].Lifetime, Cards[Index].Age + FadeSeconds);
	}

	if (AppearSound != nullptr)
	{
		UGameplayStatics::PlaySound2D(this, AppearSound);
	}
}

void UPangeaNotificationListWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	using namespace PangeaNotificationTiming;

	Super::NativeTick(MyGeometry, InDeltaTime);

	for (int32 Index = Cards.Num() - 1; Index >= 0; --Index)
	{
		FCard& Card = Cards[Index];
		Card.Age += InDeltaTime;
		UBorder* const Border = Card.Border.Get();
		if (Border == nullptr || Card.Age >= Card.Lifetime)
		{
			if (Border != nullptr)
			{
				Border->RemoveFromParent();
			}

			Cards.RemoveAt(Index);
			continue;
		}

		const float Appear = FMath::InterpEaseOut(0.0f, 1.0f, FMath::Min(1.0f, Card.Age / AppearSeconds), 3.0f);
		const float Remain = FMath::Min(1.0f, (Card.Lifetime - Card.Age) / FadeSeconds);
		const float Flash = 1.0f - FMath::Min(1.0f, Card.Age / FlashSeconds);
		Border->SetRenderOpacity(Appear * Remain);
		Border->SetRenderTranslation(FVector2D((Appear - 1.0f) * SlideDistance, 0.0));
		Border->SetBrushColor(FMath::Lerp(FLinearColor::White, AccentColor * 6.0f, Flash));
	}
}
