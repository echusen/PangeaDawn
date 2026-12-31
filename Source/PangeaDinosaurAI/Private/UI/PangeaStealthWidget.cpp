#include "UI/PangeaStealthWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CanvasPanel.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

#include "ACFAIController.h"

namespace PangeaStealthMarks
{
	/** Once the fight is on, the mark only flashes: ACF's combat display takes over. */
	const float FlashSeconds = 1.2f;

	/** From here on an enemy knows that someone is there. */
	const float Sure = 0.5f;

	/** Thickness of the lines of a sign. */
	const float SignLine = 3.4f;

	/** Draws the lines of one mark around its center. */
	struct FBrush
	{
		FSlateWindowElementList& Elements;
		const FGeometry& Geometry;
		FVector2D Center;
		int32 Layer = 0;

		void Line(const TArray<FVector2D>& Offsets, const FLinearColor& Color, const float Thickness) const
		{
			TArray<FVector2D> Points;
			Points.Reserve(Offsets.Num());
			for (const FVector2D& Offset : Offsets)
			{
				Points.Add(Center + Offset);
			}

			const bool bAntialias = true;
			FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, bAntialias, Thickness);
		}

		/** Angles in radians, clockwise from the top. */
		void Arc(const FVector2D& Middle, const float Radius, const float From, const float To, const FLinearColor& Color, const float Thickness) const
		{
			const float SegmentsPerTurn = 40.0f;
			const int32 Segments = FMath::Max(2, FMath::CeilToInt(SegmentsPerTurn * FMath::Abs(To - From) / UE_TWO_PI));
			TArray<FVector2D> Offsets;
			Offsets.Reserve(Segments + 1);
			for (int32 Index = 0; Index <= Segments; ++Index)
			{
				const float Angle = FMath::Lerp(From, To, static_cast<float>(Index) / Segments);
				Offsets.Add(Middle + FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle)) * Radius);
			}

			Line(Offsets, Color, Thickness);
		}

		void Disc(const float Radius, const FLinearColor& Color) const
		{
			// Without a corner radius it rounds by half the height, which is a circle.
			static const FSlateRoundedBoxBrush Circle(FLinearColor::White);
			const FVector2D Extent(Radius, Radius);
			FSlateDrawElement::MakeBox(
				Elements, Layer, Geometry.ToPaintGeometry(2.0 * Extent, FSlateLayoutTransform(Center - Extent)), &Circle, ESlateDrawEffect::None, Color);
		}
	};

	/** The lids open from 0 to 1. */
	void DrawEye(const FBrush& Brush, const float Size, const float Open, const FLinearColor& Color)
	{
		const int32 Segments = 12;
		const float Height = Size * FMath::Lerp(0.12f, 0.62f, Open);
		TArray<FVector2D> Upper;
		TArray<FVector2D> Lower;
		for (int32 Index = 0; Index <= Segments; ++Index)
		{
			const float Share = static_cast<float>(Index) / Segments;
			const float X = FMath::Lerp(-Size, Size, Share);
			const float Y = Height * FMath::Sin(UE_PI * Share);
			Upper.Add(FVector2D(X, -Y));
			Lower.Add(FVector2D(X, Y));
		}

		Brush.Line(Upper, Color, SignLine);
		Brush.Line(Lower, Color, SignLine);
		Brush.Disc(FMath::Min(0.36f * Size, 0.8f * Height), Color);
	}

	/** Waves run outward from a dot. */
	void DrawSound(const FBrush& Brush, const float Size, const double Seconds, const FLinearColor& Color)
	{
		const int32 Waves = 3;
		const float HalfWidth = 0.85f;
		const FVector2D Source(-0.75f * Size, 0.0);
		const FBrush Dot{ Brush.Elements, Brush.Geometry, Brush.Center + Source, Brush.Layer };
		Dot.Disc(0.22f * Size, Color);
		for (int32 Index = 0; Index < Waves; ++Index)
		{
			const float Travel = static_cast<float>(FMath::Frac(0.8 * Seconds + static_cast<double>(Index) / Waves));
			const float Strength = FMath::Min(1.0f, 6.0f * Travel) * (1.0f - FMath::Cube(Travel));
			const FLinearColor Fading = Color.CopyWithNewOpacity(Color.A * Strength);
			Brush.Arc(Source, Size * FMath::Lerp(0.35f, 1.65f, Travel), UE_HALF_PI - HalfWidth, UE_HALF_PI + HalfWidth, Fading, SignLine);
		}
	}

	/** Three wisps that rise and sway. */
	void DrawScent(const FBrush& Brush, const float Size, const double Seconds, const FLinearColor& Color)
	{
		const int32 Segments = 10;
		for (int32 Wisp = -1; Wisp <= 1; ++Wisp)
		{
			const float Height = Size * (Wisp == 0 ? 0.95f : 0.7f);
			TArray<FVector2D> Offsets;
			for (int32 Index = 0; Index <= Segments; ++Index)
			{
				const float Share = static_cast<float>(Index) / Segments;
				const double Sway = 0.17 * Size * FMath::Sin(1.4 * UE_DOUBLE_PI * Share - 3.0 * Seconds + 0.6 * Wisp);
				Offsets.Add(FVector2D(0.52 * Size * Wisp + Sway, FMath::Lerp(Height, -Height, Share)));
			}

			Brush.Line(Offsets, Color, SignLine);
		}
	}

	void DrawLetter(const FBrush& Brush, const TCHAR* const Letter, const FLinearColor& Color)
	{
		const int32 FontSize = 22;
		const FVector2D LetterSize(13.0, 34.0);
		FSlateDrawElement::MakeText(Brush.Elements,
			Brush.Layer,
			Brush.Geometry.ToPaintGeometry(LetterSize, FSlateLayoutTransform(Brush.Center - LetterSize * 0.5)),
			FString(Letter),
			FCoreStyle::GetDefaultFontStyle("Bold", FontSize),
			ESlateDrawEffect::None,
			Color);
	}
} // namespace PangeaStealthMarks

void UPangeaStealthWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// An empty panel gives the widget its size; everything is painted.
	WidgetTree->RootWidget = WidgetTree->ConstructWidget<UCanvasPanel>();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UPangeaStealthWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	using namespace PangeaStealthMarks;
	const APlayerController* const Player = GetOwningPlayer();
	const UPangeaStealthComponent* const Stealth = Player != nullptr ? Player->FindComponentByClass<UPangeaStealthComponent>() : nullptr;
	const TArray<UPangeaStealthComponent::FWatcher> NoWatchers;
	const TArray<UPangeaStealthComponent::FWatcher>& Watchers = Stealth != nullptr ? Stealth->GetWatchers() : NoWatchers;
	for (const UPangeaStealthComponent::FWatcher& Watcher : Watchers)
	{
		const bool bKnown = Marks.ContainsByPredicate([&Watcher](const FMark& Mark) { return Mark.Controller == Watcher.Controller; });
		if (!bKnown && Watcher.Awareness >= ShownFrom)
		{
			FMark& Mark = Marks.AddDefaulted_GetRef();
			Mark.Controller = Watcher.Controller;
			Mark.Notice = Watcher.Notice;
			Mark.Pulse = 1.0f;
		}
	}

	const float PulsesPerSecond = 3.0f;
	const float FadesPerSecond = 5.0f;
	for (FMark& Mark : Marks)
	{
		const UPangeaStealthComponent::FWatcher* const Watcher =
			Watchers.FindByPredicate([&Mark](const UPangeaStealthComponent::FWatcher& Candidate) { return Candidate.Controller == Mark.Controller; });
		const float Goal = Watcher != nullptr ? Watcher->Awareness : 0.0f;
		const bool bAlert = Watcher != nullptr && Watcher->SecondsAlert >= 0.0f;
		const float Previous = Mark.Awareness;
		Mark.Awareness = FMath::FInterpTo(Mark.Awareness, Goal, InDeltaTime, FillSpeed);
		Mark.Pulse = FMath::Max(0.0f, Mark.Pulse - PulsesPerSecond * InDeltaTime);
		if (Watcher != nullptr && (Watcher->Notice != Mark.Notice || (Previous < Sure && Mark.Awareness >= Sure)))
		{
			Mark.Notice = Watcher->Notice;
			Mark.Pulse = 1.0f;
		}

		// A fight that was already on when the mark appeared does not flash again.
		if (!bAlert)
		{
			Mark.SecondsAlert = -1.0f;
		}
		else
		{
			Mark.SecondsAlert = Mark.SecondsAlert < 0.0f ? Watcher->SecondsAlert : Mark.SecondsAlert + InDeltaTime;
		}

		const bool bShown = Goal >= ShownFrom && Mark.SecondsAlert <= FlashSeconds;
		Mark.Opacity = FMath::FInterpConstantTo(Mark.Opacity, bShown ? 1.0f : 0.0f, InDeltaTime, FadesPerSecond);
	}

	Marks.RemoveAll([&Watchers](const FMark& Mark)
	{
		const bool bWatches =
			Watchers.ContainsByPredicate([&Mark](const UPangeaStealthComponent::FWatcher& Watcher) { return Watcher.Controller == Mark.Controller; });
		return !Mark.Controller.IsValid() || (!bWatches && Mark.Opacity <= 0.0f);
	});
}

FVector2D UPangeaStealthWidget::GetMarkPosition(const AActor& Enemy, const FVector2D& Size, FVector2D& OutPointer) const
{
	OutPointer = FVector2D::ZeroVector;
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
	const FVector2D FromMiddle = FVector2D(FMath::Sin(Direction) * Size.X, -FMath::Cos(Direction) * Size.Y) * Reach;
	OutPointer = FromMiddle.GetSafeNormal();
	return Size * 0.5 + FromMiddle;
}

int32 UPangeaStealthWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, const bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

	using namespace PangeaStealthMarks;
	const APlayerController* const Player = GetOwningPlayer();
	if (Player == nullptr || Player->PlayerCameraManager == nullptr)
	{
		return LayerId;
	}

	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const double Seconds = Args.GetCurrentTime();
	for (const FMark& Mark : Marks)
	{
		const APawn* const Enemy = Mark.Controller.IsValid() ? Mark.Controller->GetPawn() : nullptr;
		if (Enemy == nullptr || Mark.Opacity <= 0.0f)
		{
			continue;
		}

		const FLinearColor Yellow(1.0f, 0.72f, 0.12f);
		const FLinearColor Orange(1.0f, 0.36f, 0.06f);
		const FLinearColor Red(1.0f, 0.1f, 0.05f);
		const FLinearColor Scent(0.45f, 0.9f, 0.8f);
		const bool bAlert = Mark.SecondsAlert >= 0.0f;
		const float Certainty = FMath::Clamp((Mark.Awareness - Sure) / (1.0f - Sure), 0.0f, 1.0f);
		const FLinearColor Suspicion = IsHarmless(Mark.Notice) ? Scent : FMath::Lerp(Yellow, Orange, Certainty);
		const FLinearColor Warning = FMath::Lerp(FLinearColor::White, Suspicion, FMath::Min(1.0f, 2.0f * Mark.Awareness));
		const FLinearColor Color = (bAlert ? Red : Warning).CopyWithNewOpacity(Mark.Opacity);

		FVector2D Pointer;
		FBrush Brush{ OutDrawElements, AllottedGeometry, GetMarkPosition(*Enemy, Size, Pointer), LayerId + 1 };
		const float Burst = bAlert ? 0.8f * FMath::Square(FMath::Max(0.0f, 1.0f - Mark.SecondsAlert / FlashSeconds)) : 0.0f;
		const float Radius = RingRadius * (1.0f + Burst + 0.25f * FMath::Square(Mark.Pulse));

		// A dark disc keeps the sign readable against sky and leaves.
		Brush.Disc(Radius, FLinearColor(0.01f, 0.012f, 0.015f, 0.7f * Mark.Opacity));
		Brush.Arc(FVector2D::ZeroVector, Radius, 0.0f, UE_TWO_PI, FLinearColor(0.0f, 0.0f, 0.0f, 0.6f * Mark.Opacity), 6.5f);
		Brush.Layer = LayerId + 2;
		Brush.Arc(FVector2D::ZeroVector, Radius, 0.0f, UE_TWO_PI * FMath::Clamp(Mark.Awareness, 0.01f, 1.0f), Color, 4.0f);
		if (Mark.Pulse > 0.0f)
		{
			const float Ripple = Radius * FMath::Lerp(1.8f, 1.0f, Mark.Pulse);
			Brush.Arc(FVector2D::ZeroVector, Ripple, 0.0f, UE_TWO_PI, Color.CopyWithNewOpacity(0.6f * Mark.Pulse * Mark.Opacity), 1.5f);
		}

		if (!Pointer.IsNearlyZero())
		{
			const FVector2D Side(-Pointer.Y, Pointer.X);
			const FVector2D Base = Pointer * (Radius + 5.0);
			Brush.Line({ Base + Side * 6.0, Base + Pointer * 7.0, Base - Side * 6.0 }, Color, 2.5f);
		}

		// The sign says which sense gave the player away, so the player knows what to change.
		const float SignSize = 0.6f * Radius;
		if (bAlert)
		{
			DrawLetter(Brush, TEXT("!"), Color);
			continue;
		}

		switch (Mark.Notice)
		{
			case EPangeaNotice::Scent:
			case EPangeaNotice::CalmScent:
				DrawScent(Brush, SignSize, Seconds, Color);
				break;
			case EPangeaNotice::Sound:
			case EPangeaNotice::CalmSound:
				DrawSound(Brush, SignSize, Seconds, Color);
				break;
			case EPangeaNotice::Searching:
				DrawLetter(Brush, TEXT("?"), Color);
				break;
			default:
				DrawEye(Brush, SignSize, FMath::Min(1.0f, Mark.Awareness), Color);
				break;
		}
	}

	return LayerId + 2;
}
