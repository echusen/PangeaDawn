#include "Subsystems/PangeaSensesSubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/WindDirectionalSourceComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/WindDirectionalSource.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

#include "Actors/ACFCharacter.h"
#include "Components/PangeaEvidenceComponent.h"
#include "Components/PangeaSensesComponent.h"
#include "Components/PangeaSenseZoneComponent.h"
#include "ACFGASStatisticsComponent.h"
#include "Components/PangeaStealthComponent.h"
#include "Definitions/PangeaSensesFragment.h"
#include "Game/ACFFunctionLibrary.h"
#include "Logic/PangeaSenseMath.h"
#include "Senses/PangeaNoiseLibrary.h"
#include "Settings/PangeaSensesSettings.h"

namespace PangeaSensesWorld
{
	const float RefreshSeconds = 0.5f;

	static TAutoConsoleVariable<bool> CVarRanges(
		TEXT("Pangea.Senses.Ranges"), false, TEXT("Draws how far every wild creature sees, hears, feels and smells the player right now, and the wind."), ECVF_Cheat);

	static TAutoConsoleVariable<bool> CVarLook(
		TEXT("Pangea.Senses.Look"), false, TEXT("Draws a line from the head of every wild creature to whom or what it looks at."), ECVF_Cheat);

	static TAutoConsoleVariable<bool> CVarShade(
		TEXT("Pangea.Senses.Shade"), false, TEXT("Creatures see everybody as if they stood in the shade."), ECVF_Cheat);
}

void UPangeaSensesSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	NoiseHandle = UPangeaNoiseLibrary::OnNoise().AddUObject(this, &UPangeaSensesSubsystem::HandleNoise);

	if (!IsRunningDedicatedServer())
	{
		FoliageWindCollection = GetDefault<UPangeaSensesSettings>()->FoliageWind.LoadSynchronous();
	}
}

void UPangeaSensesSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (!IsRunningDedicatedServer())
	{
		UNiagaraSystem* const Leaves = GetDefault<UPangeaSensesSettings>()->WindLeaves.LoadSynchronous();
		if (Leaves != nullptr)
		{
			WindLeaves = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, Leaves, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector, false, true, ENCPoolMethod::None, false);
		}
	}
}

void UPangeaSensesSubsystem::Deinitialize()
{
	UPangeaNoiseLibrary::OnNoise().Remove(NoiseHandle);
	Super::Deinitialize();
}

bool UPangeaSensesSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UPangeaSensesSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UPangeaSensesSubsystem, STATGROUP_Tickables);
}

void UPangeaSensesSubsystem::Tick(const float DeltaTime)
{
	Super::Tick(DeltaTime);

	WindPath += FVector(Wind.X, Wind.Y, 0.0) * DeltaTime;
	UpdateFoliageWind(DeltaTime);
	UpdateScentHeights();
	DrawRanges();
	SecondsToRefresh -= DeltaTime;
	if (SecondsToRefresh > 0.0f)
	{
		return;
	}

	SecondsToRefresh = PangeaSensesWorld::RefreshSeconds;
	RefreshCharacters();
	UpdateWind();
	UpdateTrails();
	UpdateScent();
}

void UPangeaSensesSubsystem::RefreshCharacters()
{
	Characters.Reset();
	for (AACFCharacter* const Character : TActorRange<AACFCharacter>(GetWorld()))
	{
		Characters.Add(Character);
	}

	Heroes.Reset();
	for (FConstPlayerControllerIterator Iterator = GetWorld()->GetPlayerControllerIterator(); Iterator; ++Iterator)
	{
		// While the player rides, the pawn is the mount.
		const APlayerController* const Player = Iterator->Get();
		const UPangeaStealthComponent* const Stealth = Player != nullptr ? Player->FindComponentByClass<UPangeaStealthComponent>() : nullptr;
		const AActor* Hero = Stealth != nullptr ? Stealth->GetHero() : nullptr;
		if (Hero == nullptr && Player != nullptr)
		{
			Hero = Player->GetPawn();
		}

		if (Hero != nullptr)
		{
			Heroes.AddUnique(Hero);
		}
	}

	for (auto Iterator = Places.CreateIterator(); Iterator; ++Iterator)
	{
		if (!Iterator.Key().IsValid())
		{
			Iterator.RemoveCurrent();
		}
	}

	FindSun();
}

void UPangeaSensesSubsystem::FindSun()
{
	// A day and night actor has a sun of its own, and only that one moves. A directional light beside it never sets.
	int32 BestRank = -1;
	Sun.Reset();
	for (const UDirectionalLightComponent* const Light : TObjectRange<UDirectionalLightComponent>())
	{
		if (Light->GetWorld() != GetWorld() || !Light->IsRegistered())
		{
			continue;
		}

		const bool bSun = Light->IsUsedAsAtmosphereSunLight() && Light->GetAtmosphereSunLightIndex() == 0;
		const bool bMoves = Light->GetOwner() != nullptr && !Light->GetOwner()->IsA<ADirectionalLight>();
		const int32 Rank = bSun ? (bMoves ? 2 : 1) : 0;
		if (Rank > BestRank)
		{
			Sun = Light;
			BestRank = Rank;
		}
	}
}

#pragma region Wind and light

void UPangeaSensesSubsystem::SetWind(const FVector NewWind)
{
	Wind = NewWind;
	bWindFixed = true;
}

void UPangeaSensesSubsystem::ClearWind()
{
	bWindFixed = false;
	UpdateWind();
}

void UPangeaSensesSubsystem::UpdateWind()
{
	if (bWindFixed)
	{
		return;
	}

	const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
	for (const AWindDirectionalSource* const Source : TActorRange<AWindDirectionalSource>(GetWorld()))
	{
		const UWindDirectionalSourceComponent* const Component = Source->GetComponent();
		if (Component != nullptr && Component->IsActive())
		{
			// The engine's default of 0.1 is a light breeze. Slower wind would keep the scent at the feet, faster wind outruns any animal.
			const float Speed = FMath::Max(Component->Strength, Component->Speed) * Settings->WindSpeedPerStrength;
			Wind = Source->GetActorForwardVector().GetSafeNormal2D() * FMath::Clamp(Speed, Settings->SlowestWind, FMath::Max(Settings->SlowestWind, Settings->FastestWind));
			return;
		}
	}

	// It turns by a quarter within a few minutes, so hunters can plan with it.
	const float TurnsPerSecond = 0.004f;
	const AGameStateBase* const GameState = GetWorld()->GetGameState();
	const double SharedSeconds = GameState != nullptr ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	const float Angle = UE_TWO_PI * FMath::PerlinNoise1D(static_cast<float>(SharedSeconds) * TurnsPerSecond + 0.37f);
	Wind = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Settings->BreezeSpeed;
}

void UPangeaSensesSubsystem::UpdateFoliageWind(const float DeltaTime)
{
	const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
	FoliageWind = FMath::VInterpTo(FoliageWind, Wind, DeltaTime, 1.0f / FMath::Max(0.1f, Settings->FoliageWindSeconds));
	if (FoliageWindCollection != nullptr)
	{
		UKismetMaterialLibrary::SetVectorParameterValue(this, FoliageWindCollection, TEXT("Wind"), PangeaSenseMath::GetFoliageWind(FoliageWind, WindPath));
		UKismetMaterialLibrary::SetScalarParameterValue(this, FoliageWindCollection, TEXT("GustSize"), FMath::Max(1.0f, Settings->GustSize));
	}

	const APlayerController* const Player = GetWorld()->GetFirstPlayerController();
	if (IsValid(WindLeaves) && Player != nullptr && Player->PlayerCameraManager != nullptr)
	{
		WindLeaves->SetWorldLocation(Player->PlayerCameraManager->GetCameraLocation());
		WindLeaves->SetVariableVec3(TEXT("Wind"), FoliageWind);
	}
}

float UPangeaSensesSubsystem::GetSunlight(const AActor& Target) const
{
	if (!Sun.IsValid())
	{
		return 1.0f;
	}

	const FVector ToSun = -Sun->GetForwardVector();
	const float NightLight = GetDefault<UPangeaSensesSettings>()->NightLight;
	const float ShadeLight = GetDefault<UPangeaSensesSettings>()->ShadeLight;
	const FVector2f DuskToDay(-0.05f, 0.15f);
	const float Day = FMath::GetMappedRangeValueClamped(DuskToDay, FVector2f(NightLight, 1.0f), static_cast<float>(ToSun.Z));
	if (Day <= NightLight)
	{
		return NightLight;
	}

	const double SunDistance = 10000.0;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(PangeaSunlight), false, &Target);
	Query.AddIgnoredActor(Target.GetAttachParentActor());
	const FVector From = Target.GetActorLocation();
	const bool bShade = PangeaSensesWorld::CVarShade.GetValueOnGameThread()
		|| GetWorld()->LineTraceTestByChannel(From, From + ToSun * SunDistance, ECC_Visibility, Query);
	return bShade ? Day * ShadeLight : Day;
}

FPangeaPlace UPangeaSensesSubsystem::GetPlace(const AActor& Target)
{
	const float Now = static_cast<float>(GetWorld()->GetTimeSeconds());
	const float FreshSeconds = 0.5f;
	FCachedPlace& Cached = Places.FindOrAdd(&Target);
	if (Now - Cached.Time < FreshSeconds)
	{
		return Cached.Place;
	}

	Cached.Time = Now;
	Cached.Place = FPangeaPlace();
	float ZoneLight = -1.0f;
	for (const TWeakObjectPtr<UPangeaSenseZoneComponent>& Zone : Zones)
	{
		if (Zone.IsValid() && Zone->Contains(Target.GetActorLocation()))
		{
			Cached.Place.SightScale *= Zone->SightScale;
			Cached.Place.HearingScale *= Zone->HearingScale;
			ZoneLight = FMath::Max(ZoneLight, Zone->Light);
		}
	}

	Cached.Place.Light = ZoneLight >= 0.0f ? ZoneLight : GetSunlight(Target);
	return Cached.Place;
}

bool UPangeaSensesSubsystem::IsSearchAllowed(const FVector& Location) const
{
	return !Zones.ContainsByPredicate([&Location](const TWeakObjectPtr<UPangeaSenseZoneComponent>& Zone)
	{
		return Zone.IsValid() && Zone->bNoSearch && Zone->Contains(Location);
	});
}

#pragma endregion

#pragma region Scent and noise

bool UPangeaSensesSubsystem::IsHero(const AActor& Character) const
{
	return Heroes.Contains(&Character);
}

float UPangeaSensesSubsystem::GetScentStrength(const AACFCharacter& Character) const
{
	if (Character.GetCharacterMovement() != nullptr && Character.GetCharacterMovement()->IsSwimming())
	{
		return 0.0f;
	}

	float Strength = 1.0f;
	for (const TWeakObjectPtr<UPangeaSenseZoneComponent>& Zone : Zones)
	{
		if (Zone.IsValid() && Zone->Contains(Character.GetActorLocation()))
		{
			Strength *= Zone->SmellScale;
		}
	}

	if (const UPangeaSensesComponent* const Senses = Character.FindComponentByClass<UPangeaSensesComponent>(); Senses != nullptr && Senses->GetRules() != nullptr)
	{
		Strength *= Senses->GetRules()->OwnScent;
	}

	const UACFGASStatisticsComponent* const Statistics = Character.GetStatisticsComponent();
	const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
	const bool bBleeding =
		Statistics != nullptr && Statistics->GetNormalizedValueForStatitstic(UACFFunctionLibrary::GetHealthTag()) < Settings->BleedingHealth;
	return Strength * (bBleeding ? Settings->BloodScent : 1.0f);
}

void UPangeaSensesSubsystem::UpdateScent()
{
	const float Now = static_cast<float>(GetWorld()->GetTimeSeconds());
	for (auto Iterator = Scents.CreateIterator(); Iterator; ++Iterator)
	{
		Iterator.Value().Puffs.RemoveAll([Now](const FScentPuff& Puff) { return Now - Puff.Time > GetDefault<UPangeaSensesSettings>()->ScentSeconds; });
		if (!Iterator.Key().IsValid() || Iterator.Value().Puffs.IsEmpty())
		{
			Iterator.RemoveCurrent();
		}
	}

	for (const TWeakObjectPtr<AACFCharacter>& Character : Characters)
	{
		const float Strength = Character.IsValid() && Character->IsAlive() ? GetScentStrength(*Character) : 0.0f;
		if (Strength > 0.0f)
		{
			FScentPuff& Puff = Scents.FindOrAdd(Character.Get()).Puffs.AddDefaulted_GetRef();
			Puff.Origin = Character->GetActorLocation();
			Puff.StartPath = WindPath;
			Puff.Time = Now;
			Puff.Strength = Strength;
			Puff.HeightTime = Now;
			Puff.OldHeight = Puff.Origin.Z;
			Puff.Height = Puff.Origin.Z;
		}
	}
}

void UPangeaSensesSubsystem::UpdateScentHeights()
{
	const float Now = static_cast<float>(GetWorld()->GetTimeSeconds());
	const double NearPlayer = 8000.0;
	const double HeightAboveGround = 90.0;
	const FVector Probe(0.0, 0.0, 500.0);
	const FCollisionObjectQueryParams Ground(ECC_WorldStatic);

	// Two plumes per frame spread the traces. The oldest come first, so that everyone gets a turn in a crowd.
	const int32 PlumesPerFrame = 2;
	for (int32 Index = 0; Index < PlumesPerFrame; ++Index)
	{
		FScentPlume* Oldest = nullptr;
		for (TPair<TWeakObjectPtr<const AActor>, FScentPlume>& Scent : Scents)
		{
			const AActor* const Source = Scent.Key.Get();
			const bool bDue = Source != nullptr && Now - Scent.Value.HeightTime >= PangeaSensesWorld::RefreshSeconds;
			if (!bDue || (Oldest != nullptr && Oldest->HeightTime <= Scent.Value.HeightTime))
			{
				continue;
			}

			const bool bNear = Heroes.ContainsByPredicate([Source, NearPlayer](const TWeakObjectPtr<const AActor>& Hero)
			{
				return Hero.IsValid() && FVector::DistSquared(Hero->GetActorLocation(), Source->GetActorLocation()) < FMath::Square(NearPlayer);
			});
			if (bNear)
			{
				Oldest = &Scent.Value;
			}
		}

		if (Oldest == nullptr)
		{
			return;
		}

		for (FScentPuff& Puff : Oldest->Puffs)
		{
			const FVector Place = GetPuffLocation(Puff);
			FHitResult Hit;
			Puff.OldHeight = Place.Z;
			Puff.HeightTime = Now;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, Place + Probe, Place - Probe, Ground) && !Hit.bStartPenetrating)
			{
				// It flows up a slope, but not over trees and walls.
				const double SteepestRise = 200.0;
				const double Height = Hit.ImpactPoint.Z + HeightAboveGround;
				Puff.Height = Height < Place.Z + SteepestRise ? Height : Place.Z;
			}
		}

		Oldest->HeightTime = Now;
	}
}

FVector UPangeaSensesSubsystem::GetPuffLocation(const FScentPuff& Puff) const
{
	const double Blend = FMath::Clamp((GetWorld()->GetTimeSeconds() - Puff.HeightTime) / PangeaSensesWorld::RefreshSeconds, 0.0, 1.0);
	const FVector Drift = WindPath - Puff.StartPath;
	return FVector(Puff.Origin.X + Drift.X, Puff.Origin.Y + Drift.Y, FMath::Lerp(Puff.OldHeight, Puff.Height, Blend));
}

float UPangeaSensesSubsystem::SmellAt(const AActor& Source, const FVector& Location, FVector& OutOrigin) const
{
	const FScentPlume* const Plume = Scents.Find(&Source);
	if (Plume == nullptr)
	{
		return 0.0f;
	}

	const float Now = static_cast<float>(GetWorld()->GetTimeSeconds());
	const double HeightShare = 0.3;
	float Best = 0.0f;
	for (const FScentPuff& Puff : Plume->Puffs)
	{
		FVector Offset = GetPuffLocation(Puff) - Location;
		Offset.Z *= HeightShare;
		const float Age = Now - Puff.Time;
		const float Scent = PangeaSenseMath::GetScentInPuff(
			PangeaSenseMath::GetPuffStrength(Puff.Strength, Age), PangeaSenseMath::GetPuffRadius(Age), static_cast<float>(Offset.Size()));
		if (Scent > Best)
		{
			Best = Scent;
			OutOrigin = Puff.Origin;
		}
	}

	return Best;
}

float UPangeaSensesSubsystem::GetScentReach() const
{
	const float ScentSeconds = GetDefault<UPangeaSensesSettings>()->ScentSeconds;
	return static_cast<float>(Wind.Size2D()) * ScentSeconds + PangeaSenseMath::GetPuffRadius(ScentSeconds);
}

bool UPangeaSensesSubsystem::GetPlume(const AActor& Source, TArray<FPangeaScentPoint>& OutPoints) const
{
	OutPoints.Reset();
	const FScentPlume* const Plume = Scents.Find(&Source);
	if (Plume == nullptr || Plume->Puffs.IsEmpty())
	{
		return false;
	}

	const float Now = static_cast<float>(GetWorld()->GetTimeSeconds());
	for (const FScentPuff& Puff : Plume->Puffs)
	{
		const float Age = Now - Puff.Time;
		OutPoints.Add({ GetPuffLocation(Puff), PangeaSenseMath::GetPuffRadius(Age), PangeaSenseMath::GetPuffStrength(Puff.Strength, Age), Puff.Time });
	}

	// The newest puff has already drifted off; the scent still begins at the body.
	const FScentPuff& Newest = Plume->Puffs.Last();
	const float StillSmells = 1.5f * PangeaSensesWorld::RefreshSeconds;
	if (Now - Newest.Time < StillSmells)
	{
		OutPoints.Add({ Source.GetActorLocation(), PangeaSenseMath::GetPuffRadius(0.0f), Newest.Strength, Now });
	}

	return true;
}

void UPangeaSensesSubsystem::UpdateTrails()
{
	const float TrailSeconds = GetDefault<UPangeaSensesSettings>()->TrailSeconds;
	const float MarkDistance = 200.0f;
	const float Now = static_cast<float>(GetWorld()->GetTimeSeconds());
	for (auto Iterator = Trails.CreateIterator(); Iterator; ++Iterator)
	{
		Iterator.Value().RemoveAll([Now, TrailSeconds](const FScentMark& Mark) { return Now - Mark.Time > TrailSeconds; });
		if (!Iterator.Key().IsValid() || Iterator.Value().IsEmpty())
		{
			Iterator.RemoveCurrent();
		}
	}

	for (const TWeakObjectPtr<AACFCharacter>& Character : Characters)
	{
		// A rider leaves no trail; the mount does.
		if (!Character.IsValid() || !Character->IsAlive() || Character->GetAttachParentActor() != nullptr)
		{
			continue;
		}

		TArray<FScentMark>& Trail = Trails.FindOrAdd(Character.Get());
		const FVector Location = Character->GetActorLocation();
		if (Trail.IsEmpty() || FVector::DistSquared(Trail.Last().Location, Location) > FMath::Square(MarkDistance))
		{
			Trail.Add({ Location, Now });
		}
	}
}

bool UPangeaSensesSubsystem::FollowTrail(
	const AActor& Target, const FVector& From, const float Reach, const float SinceTime, FVector& OutPoint, float& OutTime) const
{
	const AActor* const Carrier = Target.GetAttachParentActor();
	const TArray<FScentMark>* const Trail = Trails.Find(Carrier != nullptr ? Carrier : &Target);
	if (Trail == nullptr)
	{
		return false;
	}

	for (int32 Index = Trail->Num() - 1; Index >= 0 && (*Trail)[Index].Time > SinceTime; --Index)
	{
		if (FVector::DistSquared((*Trail)[Index].Location, From) < FMath::Square(Reach))
		{
			OutPoint = (*Trail)[Index].Location;
			OutTime = (*Trail)[Index].Time;
			return true;
		}
	}

	return false;
}

void UPangeaSensesSubsystem::HandleNoise(const UWorld& NoiseWorld, AActor* const Source, const FVector& Location, const float Range)
{
	if (&NoiseWorld != GetWorld())
	{
		return;
	}

	for (const TWeakObjectPtr<UPangeaSensesComponent>& Creature : Creatures)
	{
		if (Creature.IsValid())
		{
			Creature->HearNoise(Source, Location, Range);
		}
	}
}

#pragma endregion

#pragma region Registry

bool UPangeaSensesSubsystem::UseTraces(const int32 Count)
{
	if (TraceFrame != GFrameCounter)
	{
		TraceFrame = GFrameCounter;
		TracesUsed = 0;
	}

	const int32 TracesPerFrame = 120;
	if (TracesUsed + Count > TracesPerFrame)
	{
		return false;
	}

	TracesUsed += Count;
	return true;
}

void UPangeaSensesSubsystem::AddCreature(UPangeaSensesComponent* const Creature)
{
	Creatures.AddUnique(Creature);
}

void UPangeaSensesSubsystem::RemoveCreature(UPangeaSensesComponent* const Creature)
{
	Creatures.Remove(Creature);
}

void UPangeaSensesSubsystem::AddZone(UPangeaSenseZoneComponent* const Zone)
{
	Zones.AddUnique(Zone);
}

void UPangeaSensesSubsystem::RemoveZone(UPangeaSenseZoneComponent* const Zone)
{
	Zones.Remove(Zone);
}

void UPangeaSensesSubsystem::AddEvidence(UPangeaEvidenceComponent* const Component)
{
	Evidence.AddUnique(Component);
}

void UPangeaSensesSubsystem::RemoveEvidence(UPangeaEvidenceComponent* const Component)
{
	Evidence.Remove(Component);
}

void UPangeaSensesSubsystem::DrawRanges() const
{
#if ENABLE_DRAW_DEBUG
	const bool bRanges = PangeaSensesWorld::CVarRanges.GetValueOnGameThread();
	const bool bLook = PangeaSensesWorld::CVarLook.GetValueOnGameThread();
	const APlayerController* const Viewer = bRanges || bLook ? GEngine->GetFirstLocalPlayerController(GetWorld()) : nullptr;
	if (Viewer == nullptr)
	{
		return;
	}

	FVector Camera;
	FRotator CameraRotation;
	Viewer->GetPlayerViewPoint(Camera, CameraRotation);
	const double ReadableDistance = 8000.0;
	const AACFCharacter* const Hero = Heroes.IsEmpty() ? nullptr : Cast<AACFCharacter>(Heroes[0].Get());
	for (const TWeakObjectPtr<UPangeaSensesComponent>& Creature : Creatures)
	{
		if (!Creature.IsValid() || FVector::DistSquared(Camera, Creature->GetOwner()->GetActorLocation()) >= FMath::Square(ReadableDistance))
		{
			continue;
		}

		if (bRanges)
		{
			Creature->DrawRanges(Hero);
		}

		if (bLook)
		{
			Creature->DrawLook();
		}
	}

	if (Hero == nullptr || !bRanges)
	{
		return;
	}

	// The fainter the scent, the darker the ring. A good nose notices what a weak one misses.
	TArray<FPangeaScentPoint> Plume;
	GetPlume(*Hero, Plume);
	for (const FPangeaScentPoint& Point : Plume)
	{
		const int32 Segments = 24;
		const FColor Color = (FLinearColor(FColor::Purple) * FMath::Clamp(Point.Strength, 0.0f, 1.0f)).ToFColor(true);
		DrawDebugCircle(GetWorld(), Point.Location, Point.Radius, Segments, Color, false, -1.0f, SDPG_Foreground, 2.0f,
			FVector::ForwardVector, FVector::RightVector, false);
	}

	// As long as the way the scent drifts in one second.
	const FVector Start = Hero->GetActorLocation();
	DrawDebugDirectionalArrow(GetWorld(), Start, Start + Wind, 60.0f, FColor::White, false, -1.0f, SDPG_Foreground, 4.0f);
#endif
}

#pragma endregion
