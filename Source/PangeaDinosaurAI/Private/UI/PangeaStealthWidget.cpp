#include "UI/PangeaStealthWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CanvasPanel.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

#include "ACFAIController.h"
#include "Components/PangeaStealthComponent.h"

void UPangeaStealthWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// An empty panel gives the widget its size; everything is painted.
	WidgetTree->RootWidget = WidgetTree->ConstructWidget<UCanvasPanel>();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

FVector2D UPangeaStealthWidget::GetMarkPosition(const AActor& Enemy, const FVector2D& Size) const
{
	const APlayerController* const Player = GetOwningPlayer();

	// The body only: other components, for example interaction spheres, reach far above the head.
	const ACharacter* const Character = Cast<ACharacter>(&Enemy);
	const FVector Center = Enemy.GetActorLocation();
	const double Top = Character != nullptr && Character->GetMesh() != nullptr ? Character->GetMesh()->Bounds.GetBox().Max.Z : Center.Z;
	const double HeadRoom = 25.0;
	const FVector Head(Center.X, Center.Y, Top + HeadRoom);

	const double Margin = 40.0;
	FVector2D Position;
	const bool bInFront = UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Player, Head, Position, false);
	const bool bInside = Position.X > Margin && Position.Y > Margin && Position.X < Size.X - Margin && Position.Y < Size.Y - Margin;
	if (bInFront && bInside)
	{
		return Position;
	}

	// Out of view: on an ellipse around the middle, up for ahead and right for right.
	const FVector ToEnemy = Player->PlayerCameraManager->GetCameraRotation().UnrotateVector(Center - Player->PlayerCameraManager->GetCameraLocation());
	const double Direction = FMath::Atan2(ToEnemy.Y, ToEnemy.X);
	const double Reach = 0.38;
	return Size * 0.5 + FVector2D(FMath::Sin(Direction) * Size.X, -FMath::Cos(Direction) * Size.Y) * Reach;
}

int32 UPangeaStealthWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, const bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	const APlayerController* const Player = GetOwningPlayer();
	const UPangeaStealthComponent* const Stealth = Player != nullptr ? Player->FindComponentByClass<UPangeaStealthComponent>() : nullptr;
	if (Stealth == nullptr || Player->PlayerCameraManager == nullptr)
	{
		return LayerId;
	}

	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const auto DrawArc = [&](const FVector2D& Center, const float Radius, const float Share, const float Thickness, const FLinearColor& Color, const int32 Layer)
	{
		const int32 FullSegments = 40;
		const int32 Segments = FMath::Max(1, FMath::CeilToInt(FullSegments * Share));
		TArray<FVector2D> Points;
		Points.Reserve(Segments + 1);
		for (int32 Index = 0; Index <= Segments; ++Index)
		{
			const float Angle = UE_TWO_PI * Share * Index / Segments;
			Points.Add(Center + FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle)) * Radius);
		}
		FSlateDrawElement::MakeLines(OutDrawElements, Layer, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Thickness);
	};

	for (const UPangeaStealthComponent::FWatcher& Watcher : Stealth->GetWatchers())
	{
		// Once the fight is on, the mark only flashes: ACF's combat display takes over.
		const float FlashSeconds = 1.2f;
		const bool bAlert = Watcher.SecondsAlert >= 0.0f;
		const APawn* const Enemy = Watcher.Controller.IsValid() ? Watcher.Controller->GetPawn() : nullptr;
		if (Enemy == nullptr || Watcher.Awareness < ShownFrom || Watcher.SecondsAlert > FlashSeconds)
		{
			continue;
		}

		const FVector2D Center = GetMarkPosition(*Enemy, Size);
		const FLinearColor Yellow(1.0f, 0.75f, 0.1f);
		const FLinearColor Red(1.0f, 0.12f, 0.05f);
		const FLinearColor Scent(0.45f, 0.9f, 0.8f);
		const bool bCalm = Watcher.Notice == EPangeaNotice::CalmScent || Watcher.Notice == EPangeaNotice::Shy;
		const bool bSmells = !bAlert && (Watcher.Notice == EPangeaNotice::Scent || Watcher.Notice == EPangeaNotice::CalmScent);
		const FLinearColor Suspicion = bCalm ? Scent : Yellow;
		const FLinearColor Color = bAlert ? Red : FMath::Lerp(FLinearColor::White, Suspicion, FMath::Min(1.0f, 1.5f * Watcher.Awareness));
		const float Burst = bAlert ? 1.0f + 0.8f * FMath::Square(1.0f - Watcher.SecondsAlert / FlashSeconds) : 1.0f;
		const float Radius = RingRadius * Burst;

		DrawArc(Center, Radius, 1.0f, 6.0f, FLinearColor(0.0f, 0.0f, 0.0f, 0.55f), LayerId + 1);
		DrawArc(Center, Radius, Watcher.Awareness, 3.5f, Color, LayerId + 2);

		// An exclamation mark for a fight, a wave while it only smells the player, a question mark while it wonders.
		const FString Sign = bAlert ? TEXT("!") : (bSmells ? TEXT("~") : TEXT("?"));
		const int32 FontSize = 13;
		const FVector2D SignSize(8.0, 20.0);
		FSlateDrawElement::MakeText(OutDrawElements,
			LayerId + 2,
			AllottedGeometry.ToPaintGeometry(SignSize, FSlateLayoutTransform(Center - SignSize * 0.5)),
			Sign,
			FCoreStyle::GetDefaultFontStyle("Bold", FontSize),
			ESlateDrawEffect::None,
			Color);
	}

	return LayerId + 2;
}
