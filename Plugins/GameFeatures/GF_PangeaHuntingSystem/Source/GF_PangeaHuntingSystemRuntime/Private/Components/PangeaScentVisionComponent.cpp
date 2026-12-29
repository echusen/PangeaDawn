#include "Components/PangeaScentVisionComponent.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"

#include "Actors/ACFCharacter.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/PangeaHunterSenseComponent.h"
#include "Game/ACFFunctionLibrary.h"
#include "Interfaces/ACFEntityInterface.h"
#include "Settings/PangeaHuntingSettings.h"
#include "Settings/PangeaSensesSettings.h"
#include "Skill/PangeaTrackingLibrary.h"
#include "Subsystems/PangeaSensesSubsystem.h"

namespace PangeaScentVision
{
	/** Cross sections of one ribbon. Two for every half second of scent, which lasts 14 seconds. */
	const int32 SectionsPerPoint = 2;
	const int32 Sections = 60;
	const int32 VerticesPerRibbon = 2 * Sections;
} // namespace PangeaScentVision

UPangeaScentVisionComponent::UPangeaScentVisionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SmokeMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/_Game/HuntingSystem/M_Pangea_ScentSmoke.M_Pangea_ScentSmoke")));
}

void UPangeaScentVisionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Smoke != nullptr)
	{
		Smoke->DestroyComponent();
		Smoke = nullptr;
	}

	Super::EndPlay(EndPlayReason);
}

bool UPangeaScentVisionComponent::CanSeeScent() const
{
	const APawn* const Hunter = Cast<APawn>(GetOwner());
	const UPangeaHunterSenseComponent* const Senses = Hunter != nullptr ? Hunter->FindComponentByClass<UPangeaHunterSenseComponent>() : nullptr;
	return Senses != nullptr && Hunter->IsLocallyControlled() && Senses->IsHuntingSenseActive()
		&& UPangeaTrackingLibrary::GetTrackingSkillOf(GetOwner()) >= GetDefault<UPangeaHuntingSettings>()->OwnScentSkill;
}

void UPangeaScentVisionComponent::TickComponent(const float DeltaTime, const ELevelTick TickType, FActorComponentTickFunction* const ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const float FadesPerSecond = 2.0f;
	Focus = FMath::FInterpConstantTo(Focus, CanSeeScent() ? 1.0f : 0.0f, DeltaTime, FadesPerSecond);
	if (Focus > 0.0f && EnsureSmoke())
	{
		const float SecondsBetweenChoices = 0.5f;
		SecondsToChoose -= DeltaTime;
		if (SecondsToChoose <= 0.0f)
		{
			SecondsToChoose = SecondsBetweenChoices;
			ChooseSources();
		}

		DrawScent(Focus);
		Smoke->SetVisibility(true);
	}
	else if (DrawnPlumes > 0)
	{
		DrawnPlumes = 0;
		SecondsToChoose = 0.0f;
		Smoke->SetVisibility(false);
	}
}

bool UPangeaScentVisionComponent::EnsureSmoke()
{
	if (Smoke != nullptr)
	{
		return true;
	}

	UMaterialInterface* const Material = SmokeMaterial.LoadSynchronous();
	if (Material == nullptr)
	{
		return false;
	}

	// Not attached: the scent stays in the world, whatever the hunter does.
	Smoke = NewObject<UProceduralMeshComponent>(GetOwner());
	Smoke->SetMaterial(0, Material);
	Smoke->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Smoke->SetCastShadow(false);
	Smoke->SetCanEverAffectNavigation(false);
	Smoke->bReceivesDecals = false;
	Smoke->RegisterComponent();
	return true;
}

void UPangeaScentVisionComponent::ChooseSources()
{
	Sources.Reset();
	const UPangeaSensesSubsystem* const World = GetWorld()->GetSubsystem<UPangeaSensesSubsystem>();
	if (World == nullptr)
	{
		return;
	}

	const AActor* const Hunter = GetOwner();
	Sources.Add({ Hunter, OwnColor.ToFColor(false) });
	if (UPangeaTrackingLibrary::GetTrackingSkillOf(Hunter) < GetDefault<UPangeaHuntingSettings>()->OtherScentSkill)
	{
		return;
	}

	// The people of the camp and tamed animals would only fill the picture.
	const FVector Here = Hunter->GetActorLocation();
	const double Reach = ViewDistance + World->GetScentReach();
	const FGameplayTag OwnTeam = IACFEntityInterface::Execute_GetEntityCombatTeam(Hunter);
	for (const TWeakObjectPtr<AACFCharacter>& Other : World->GetCharacters())
	{
		const AACFCharacter* const Character = Other.Get();
		if (Character == nullptr || Character == Hunter || FVector::DistSquared(Character->GetActorLocation(), Here) > FMath::Square(Reach))
		{
			continue;
		}

		const APDDinosaurBase* const Animal = Cast<APDDinosaurBase>(Character);
		const bool bEnemy = UACFFunctionLibrary::AreEnemyTeams(this, IACFEntityInterface::Execute_GetEntityCombatTeam(Character), OwnTeam);
		if (bEnemy || (Animal != nullptr && !Animal->IsTamed()))
		{
			Sources.Add({ Character, (bEnemy ? EnemyColor : AnimalColor).ToFColor(false) });
		}
	}

	Sources.Sort([&Here](const FSource& First, const FSource& Second)
	{
		return FVector::DistSquared(First.Actor->GetActorLocation(), Here) < FVector::DistSquared(Second.Actor->GetActorLocation(), Here);
	});
	Sources.SetNum(FMath::Min(Sources.Num(), MaxPlumes));
}

void UPangeaScentVisionComponent::DrawScent(const float Opacity)
{
	using namespace PangeaScentVision;

	const UPangeaSensesSubsystem* const World = GetWorld()->GetSubsystem<UPangeaSensesSubsystem>();
	const APlayerController* const Player = Cast<APlayerController>(Cast<APawn>(GetOwner())->GetController());
	if (World == nullptr || Player == nullptr)
	{
		return;
	}

	FVector Eye;
	FRotator View;
	Player->GetPlayerViewPoint(Eye, View);

	Vertices.Reset();
	Coordinates.Reset();
	Colors.Reset();
	DrawnPlumes = 0;

	// Many animals together must not turn the air into fog.
	const float ClearPlumes = 3.0f;
	const float CrowdOpacity = Opacity * FMath::Min(1.0f, ClearPlumes / FMath::Max(1, Sources.Num()));
	for (const FSource& Source : Sources)
	{
		if (Source.Actor.IsValid() && World->GetPlume(*Source.Actor, Plume) && Plume.Num() > 1)
		{
			AddRibbon(Plume, Source.Color, Eye, Source.Actor == GetOwner() ? Opacity : CrowdOpacity);
			++DrawnPlumes;
		}
	}

	const bool bGrow = DrawnPlumes > Capacity;
	Capacity = FMath::Max(Capacity, DrawnPlumes);

	// The mesh keeps its size, because only then can it be updated without being built again. Spare vertices lie on one spot.
	const FVector Spare = Vertices.IsEmpty() ? Eye : Vertices[0];
	while (Vertices.Num() < Capacity * VerticesPerRibbon)
	{
		Vertices.Add(Spare);
		Coordinates.Add(FVector2D::ZeroVector);
		Colors.Add(FColor::Transparent);
	}

	const TArray<FVector> NoNormals;
	const TArray<FProcMeshTangent> NoTangents;
	if (!bGrow)
	{
		Smoke->UpdateMeshSection(0, Vertices, NoNormals, Coordinates, Colors, NoTangents);
		return;
	}

	TArray<int32> Triangles;
	for (int32 Ribbon = 0; Ribbon < Capacity; ++Ribbon)
	{
		for (int32 Section = 0; Section < Sections - 1; ++Section)
		{
			const int32 First = Ribbon * VerticesPerRibbon + 2 * Section;
			Triangles.Append({ First, First + 1, First + 2, First + 2, First + 1, First + 3 });
		}
	}

	const bool bCollision = false;
	Smoke->CreateMeshSection(0, Vertices, Triangles, NoNormals, Coordinates, Colors, NoTangents, bCollision);
}

void UPangeaScentVisionComponent::AddRibbon(TArray<FPangeaScentPoint>& Points, const FColor& Color, const FVector& Eye, const float Opacity)
{
	using namespace PangeaScentVision;

	// Nothing joins two ends that a swim or a teleport has torn apart.
	const float LongestPause = 1.5f;
	const double LongestStep = 1500.0;
	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		if (Points[Index].Time - Points[Index - 1].Time > LongestPause || FVector::DistSquared(Points[Index].Location, Points[Index - 1].Location) > FMath::Square(LongestStep))
		{
			Points[Index].Strength = 0.0f;
			Points[Index - 1].Strength = 0.0f;
		}
	}

	// Whole tiles can be left out without a visible jump; small numbers keep the texture sharp.
	const float SecondsPerTile = 5.0f;
	const float Now = static_cast<float>(GetWorld()->GetTimeSeconds());
	const float FirstTile = FMath::Floor(Now / SecondsPerTile);
	const int32 Last = Points.Num() - 1;
	const auto GetLocation = [&Points, Last](const int32 Index)
	{
		return Points[FMath::Clamp(Index, 0, Last)].Location;
	};

	FVector OldSide = FVector::ZeroVector;
	for (int32 Section = 0; Section < Sections; ++Section)
	{
		// A curve through the points, so that turns of the wind do not show as corners.
		const float Place = FMath::Min(static_cast<float>(Section) / SectionsPerPoint, static_cast<float>(Last));
		const int32 Index = FMath::Min(FMath::FloorToInt(Place), Last - 1);
		const float Share = Place - Index;
		const FVector StartTangent = (GetLocation(Index + 1) - GetLocation(Index - 1)) * 0.5;
		const FVector EndTangent = (GetLocation(Index + 2) - GetLocation(Index)) * 0.5;
		const FVector Location = FMath::CubicInterp(GetLocation(Index), StartTangent, GetLocation(Index + 1), EndTangent, Share);
		const FVector Along = FMath::CubicInterpDerivative(GetLocation(Index), StartTangent, GetLocation(Index + 1), EndTangent, Share).GetSafeNormal();

		// Across the line of sight. Looking along the ribbon that gets vague, and the neighbour keeps it from twisting.
		const double Distance = FVector::Dist(Eye, Location);
		FVector Side = Along ^ ((Eye - Location) / FMath::Max(1.0, Distance));
		Side = (Side | OldSide) < 0.0 ? -Side : Side;
		const double Steadiness = 0.25;
		Side = (Side + OldSide * Steadiness).GetSafeNormal(UE_SMALL_NUMBER, FVector::RightVector);
		OldSide = Side;

		const float Radius = FMath::Lerp(Points[Index].Radius, Points[Index + 1].Radius, Share);
		const float Strength = FMath::Lerp(Points[Index].Strength, Points[Index + 1].Strength, Share);
		const float Time = FMath::Lerp(Points[Index].Time, Points[Index + 1].Time, Share);

		// Only the core of the scent, close to the ground: enough to read the wind, not enough to hide the prey.
		const float CoreShare = 0.22f;
		const FVector HalfWidth = Side * (CoreShare * Radius);

		// Older smoke sways more. The waves travel with the smoke, so it drifts instead of trembling.
		const float Age = FMath::Max(0.0f, Now - Time);
		const double Sway = 0.4 * CoreShare * Radius * FMath::Min(1.0f, 0.3f * Age);
		const FVector Across = FVector(-Along.Y, Along.X, 0.0).GetSafeNormal();
		const FVector Drift = Across * FMath::Sin(2.1 * Time + 0.5 * Now) + FVector::UpVector * 0.6 * FMath::Sin(3.3 * Time - 0.7 * Now);
		const FVector Middle = Location - FVector(0.0, 0.0, 30.0) + Drift * Sway;

		// Clear at the eye and at the body, gone at the edge of view.
		const double Near = FMath::Clamp((Distance - 150.0) / 350.0, 0.0, 1.0);
		const double Far = FMath::Clamp(4.0 * (1.0 - Distance / ViewDistance), 0.0, 1.0);
		const float Rise = FMath::Min(1.0f, Age);

		// Thins out before the scent ends. Seen along its length a ribbon is only a wall of color.
		const float LifeSeconds = GetDefault<UPangeaSensesSettings>()->ScentSeconds;
		const float Tail = FMath::Clamp((LifeSeconds - Age) / 4.0f, 0.0f, 1.0f);
		const double Turned = FMath::Clamp(2.5 * (Along ^ ((Eye - Location) / FMath::Max(1.0, Distance))).Size(), 0.0, 1.0);
		const bool bSpare = Section > Last * SectionsPerPoint;
		FColor Look = Color;
		Look.A = bSpare ? 0 : static_cast<uint8>(255.0 * FMath::Min(1.0f, Strength) * Near * Far * Rise * Tail * Turned * Opacity);

		const double Tile = Time / SecondsPerTile - FirstTile;
		Vertices.Add(Middle - HalfWidth);
		Vertices.Add(Middle + HalfWidth);
		Coordinates.Add(FVector2D(Tile, 0.0));
		Coordinates.Add(FVector2D(Tile, 1.0));
		Colors.Add(Look);
		Colors.Add(Look);
	}
}
