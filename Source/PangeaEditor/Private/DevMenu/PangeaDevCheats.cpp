#include "DevMenu/PangeaDevCheats.h"

#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Editor.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameplayTagsManager.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/OutputDeviceNull.h"
#include "Misc/PackageName.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "UnrealEngine.h"
#include "WorldPartition/WorldPartition.h"
#include "WorldPartition/WorldPartitionActorDescInstance.h"
#include "WorldPartition/WorldPartitionHelpers.h"

#include "ACFCheatManager.h"
#include "ACFGASStatisticsComponent.h"
#include "ACFMountableComponent.h"
#include "ACFRiderComponent.h"
#include "ALSLoadAndSaveSubsystem.h"
#include "AQSQuestManagerComponent.h"
#include "Actors/ACFCharacter.h"
#include "Attributes/PangeaAttributeSet.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/ACFCurrencyComponent.h"
#include "Components/PangeaCompanionCommandComponent.h"
#include "Components/PangeaStealthComponent.h"
#include "Definitions/PangeaCreatureDefinition.h"
#include "Game/ACFDamageType.h"
#include "Game/ACFFunctionLibrary.h"
#include "Interfaces/PDTameableInterface.h"
#include "WorldState/PangeaWorldStateSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaDevMenu, Log, All);

namespace PangeaDevCheatsHelpers
{
static const TCHAR* const SensesClass = TEXT("/Script/PangeaSensesSystem.PangeaSensesComponent");
static const TCHAR* const SensesSubsystemClass = TEXT("/Script/PangeaSensesSystem.PangeaSensesSubsystem");
static const TCHAR* const DayActorClass = TEXT("/Script/DaySequence.DaySequenceActor");
static const TCHAR* const BreedableClass = TEXT("/Script/PangeaBreedingSystem.PangeaBreedableComponent");
static const TCHAR* const EggClass = TEXT("/Script/PangeaBreedingSystem.PangeaEggActor");
static const TCHAR* const StableActorClass = TEXT("/Script/PangeaBreedingSystem.PangeaBreedingStableActor");
static const TCHAR* const StableClass = TEXT("/Script/PangeaBreedingSystem.PangeaBreedingStableComponent");
static const TCHAR* const MiningSiteClass = TEXT("/Script/GF_PangeaMiningSystemRuntime.MiningSiteComponent");
static const TCHAR* const VillageClass = TEXT("/Script/PangeaBaseUpgradeSystem.PangeaUpgradeSystemComponent");
static const TCHAR* const WeaponTraceClass = TEXT("/Script/CollisionsManager.ACMCollisionManagerComponent");

// What the test setups use.
static const TCHAR* const KorroPath = TEXT("/Game/_Game/Characters/Dinosaurs/Korro/CD_Korro.CD_Korro");
static const TCHAR* const CeratoPath = TEXT("/Game/_Game/Characters/Dinosaurs/Cerato/CD_Pangea_Ceratosaurus.CD_Pangea_Ceratosaurus");
static const TCHAR* const TriceratopsPath = TEXT("/Game/_Game/Characters/Dinosaurs/Triceratops/CD_Triceratops.CD_Triceratops");
static const TCHAR* const FruitPath = TEXT("/Game/_Game/Items/BP_Pangea_Item_Fruit.BP_Pangea_Item_Fruit_C");

/** Own slot, so the menu never overwrites a real save. */
static const TCHAR* const SaveSlot = TEXT("PangeaDevMenu");

static const FPangeaDevCall Calls[] = {
	{TEXT("Breeding"), TEXT("Hatch all eggs"), TEXT("Hatches every incubating egg now."), EggClass, TEXT("Hatch"), false},
	{TEXT("Breeding"), TEXT("Grow up all young"), TEXT("Every hatchling becomes an adult."), BreedableClass, TEXT("Grow 1000000"), false},
	{TEXT("Breeding"), TEXT("End fertility waits"), TEXT("Every creature can breed again."), BreedableClass, TEXT("EndFertilityCooldown"), false},
	{TEXT("Mining"), TEXT("Establish site"), TEXT("Establishes the nearest mining site for free."), MiningSiteClass, TEXT("EstablishSite"), true},
	{TEXT("Mining"), TEXT("Upgrade site"), TEXT("Upgrades the nearest mining site for free."), MiningSiteClass, TEXT("UpgradeSite"), true},
	{TEXT("Mining"), TEXT("Produce 1 hour"), TEXT("The nearest site produces one hour of ore, up to its storage limit."), MiningSiteClass,
		TEXT("ProduceForElapsedSeconds 3600"), true},
	{TEXT("Mining"), TEXT("Send shipment"), TEXT("The nearest site sends a shipment now, if it has cargo."), MiningSiteClass, TEXT("TryAutoShipment"), true},
	{TEXT("Mining"), TEXT("Lose a worker"), TEXT("One worker of the nearest site dies."), MiningSiteClass, TEXT("RecordWorkerDeath"), true},
	{TEXT("Mining"), TEXT("Upgrade village"),
		TEXT("Tries the next level of the nearest village. Its requirements and costs still count: give yourself the items first."),
		VillageClass, TEXT("TryUpgradeChecked"), true},
};

static const FPangeaDevVariable Variables[] = {
	{TEXT("Debug views"), TEXT("Creature senses"), TEXT("What every wild creature believes, and why."), TEXT("Pangea.Senses.Debug"), 1},
	{TEXT("Debug views"), TEXT("Sense ranges"),
		TEXT("Draws how far each wild creature senses you right now. Green: sight, from the head. Blue: hearing. Orange: running steps. Purple: your scent. "
			 "White arrow: wind. Thick lines: it notices somebody."),
		TEXT("Pangea.Senses.Ranges"), 1},
	{TEXT("Debug views"), TEXT("Look lines"),
		TEXT("A yellow line from the head of each wild creature to whom or what it looks at. No line: nothing holds its attention."),
		TEXT("Pangea.Senses.Look"), 1},
	{TEXT("Debug views"), TEXT("Mining debug buttons"), TEXT("Sync and advance-day buttons in the mining site menu. Open the menu again to see them."),
		TEXT("Pangea.Mining.ShowDebugButtons"), 1},
	{TEXT("Debug views"), TEXT("Character movement"), TEXT("Speed, acceleration and movement mode of each character."), TEXT("p.VisualizeMovement"), 1},
	{TEXT("Debug views"), TEXT("Motion warping"), TEXT("Draws the warp targets of attacks."), TEXT("a.MotionWarping.Debug"), 2},
	{TEXT("Time of day"), TEXT("Always in the shade"), TEXT("By day, creatures see everybody as if they stood in the shade. In the dark it changes nothing."),
		TEXT("Pangea.Senses.Shade"), 1},
};

/** Every object of the class in the world: actors, or components of actors. */
static TArray<UObject*> FindAll(const TCHAR* const ClassPath)
{
	TArray<UObject*> Found;
	UWorld* const World = FPangeaDevCheats::GetWorld();
	UClass* const Class = FindObject<UClass>(nullptr, ClassPath);
	if (World == nullptr || Class == nullptr)
	{
		return Found;
	}

	for (AActor* const Actor : TActorRange<AActor>(World))
	{
		if (Actor->IsA(Class))
		{
			Found.Add(Actor);
		}
		else if (UActorComponent* const Component = Actor->FindComponentByClass(Class))
		{
			Found.Add(Component);
		}
	}

	return Found;
}

static FVector GetPlace(const UObject* const Object)
{
	const AActor* const Actor = Object->IsA<AActor>() ? Cast<AActor>(Object) : Object->GetTypedOuter<AActor>();
	return Actor != nullptr ? Actor->GetActorLocation() : FVector::ZeroVector;
}

static const UClass* GetNativeClass(const AActor& Actor)
{
	const UClass* Class = Actor.GetClass();
	while (!Class->HasAnyClassFlags(CLASS_Native))
	{
		Class = Class->GetSuperClass();
	}

	return Class;
}

static IPDTameableInterface* GetTameable(const AActor& Creature)
{
	return Cast<IPDTameableInterface>(Creature.FindComponentByInterface(UPDTameableInterface::StaticClass()));
}

/** Fills everything that is not full. Health only on request: it belongs to god mode. */
static void Refill(const AACFCharacter& Character, const bool bHealth, const bool bOthers)
{
	UACFGASStatisticsComponent* const Statistics = Character.GetStatisticsComponent();
	if (Statistics == nullptr || !Character.IsAlive())
	{
		return;
	}

	const FGameplayTag Health = UACFFunctionLibrary::GetHealthTag();
	const FGameplayTag Root = FGameplayTag::RequestGameplayTag(TEXT("RPG.Statistics"), false);
	for (const FGameplayTag& Stat : UGameplayTagsManager::Get().RequestGameplayTagChildren(Root))
	{
		const bool bWanted = Stat == Health ? bHealth : bOthers;
		if (bWanted && Statistics->HasValidStatistic(Stat)
			&& Statistics->GetCurrentValueForStatitstic(Stat) < Statistics->GetMaxValueForStatitstic(Stat))
		{
			Statistics->RefillStat(Stat);
		}
	}
}

static FString GetName(const AACFCharacter& Character)
{
	const FString Name = Character.GetCharacterName().ToString();
	return Name.IsEmpty() ? Character.GetActorNameOrLabel() : Name;
}

/** Moves Place to the ground there. Ignores characters, so nobody ends up on somebody's head. */
static bool FindGround(const UWorld& World, FVector& Place, const AActor* const Ignored)
{
	// The low start finds the floor below a roof or a tree. The high one finds a hillside that rises above it.
	for (const double Height : {1000.0, 20000.0})
	{
		FHitResult Ground;
		const FCollisionQueryParams Query(SCENE_QUERY_STAT(PangeaDevMenuGround), false, Ignored);
		if (World.LineTraceSingleByObjectType(Ground, Place + FVector(0.0, 0.0, Height), Place - FVector(0.0, 0.0, 3.0 * Height),
				FCollisionObjectQueryParams(ECC_WorldStatic), Query))
		{
			Place = Ground.ImpactPoint;
			return true;
		}
	}

	return false;
}

/** Moves Place down to where creatures walk, so that nothing lands on a fence or a roof. Outside the navigation mesh any ground will do. */
static bool FindWalkableGround(UWorld& World, FVector& Place)
{
	const FVector Reach(200.0, 200.0, 1000.0);
	const UNavigationSystemV1* const Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
	FNavLocation Walkable;
	if (Navigation != nullptr && Navigation->ProjectPointToNavigation(Place, Walkable, Reach))
	{
		Place = Walkable.Location;
		return true;
	}

	return FindGround(World, Place, nullptr);
}

/** Spawns a creature on the ground at Place. Null without ground there, or when the definition has no creature class. */
static APDDinosaurBase* Spawn(const FString& DefinitionPath, FVector Place, const double Yaw)
{
	UWorld* const World = FPangeaDevCheats::GetWorld();
	UPangeaCreatureDefinition* const Definition = LoadObject<UPangeaCreatureDefinition>(nullptr, *DefinitionPath);
	UClass* const CreatureClass = Definition != nullptr ? Definition->CreatureClass.LoadSynchronous() : nullptr;
	if (World == nullptr || CreatureClass == nullptr || !CreatureClass->IsChildOf<APDDinosaurBase>() || !FindWalkableGround(*World, Place))
	{
		return nullptr;
	}

	const float HalfHeight = GetDefault<APDDinosaurBase>(CreatureClass)->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FTransform Transform(FRotator(0.0, Yaw, 0.0), Place + FVector(0.0, 0.0, HalfHeight + 10.0));

	// The definition must be in place before the creature initializes itself.
	APDDinosaurBase* const Creature = World->SpawnActorDeferred<APDDinosaurBase>(
		CreatureClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (Creature != nullptr)
	{
		Creature->SetCreatureDefinition_Implementation(Definition);
		// Most creature Blueprints get a mind only when they are placed in the level.
		Creature->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
		Creature->FinishSpawning(Transform);
	}

	return Creature;
}

/** Spawns a creature in front of the hero, looking the way the hero does or back at the hero. */
static APDDinosaurBase* SpawnAhead(const FString& DefinitionPath, const double Distance, const bool bFacingHero)
{
	const AACFCharacter* const Hero = FPangeaDevCheats::GetHero();
	return Hero != nullptr ? Spawn(DefinitionPath, Hero->GetActorLocation() + Hero->GetActorForwardVector() * Distance,
								 Hero->GetActorRotation().Yaw + (bFacingHero ? 180.0 : 0.0))
						   : nullptr;
}

/** Calls Action after Seconds of game time, unless the creature is gone by then. */
static void RunLater(APDDinosaurBase& Creature, const float Seconds, TFunction<void(APDDinosaurBase&)> Action)
{
	FTimerHandle Timer;
	Creature.GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(&Creature, [&Creature, Action = MoveTemp(Action)]() { Action(Creature); }),
		Seconds, false);
}

/** Puts the player, or the mount it rides, on the ground at Spot. Leaves it where it was when there is no ground or no room. */
static bool MovePlayer(FVector Spot, const double Yaw)
{
	APlayerController* const Player = FPangeaDevCheats::GetPlayer();
	APawn* const Pawn = Player != nullptr ? Player->GetPawn() : nullptr;
	if (Pawn == nullptr)
	{
		return false;
	}

	// The ground there may not be loaded yet. Go there, wait for it, then stand on it.
	UWorld* const World = Pawn->GetWorld();
	const FScopedConditionalWorldSwitcher GameWorld(World);
	const FVector Start = Pawn->GetActorLocation();
	const FRotator Facing(0.0, Yaw, 0.0);
	Pawn->SetActorLocation(Spot, false, nullptr, ETeleportType::TeleportPhysics);
	World->BlockTillLevelStreamingCompleted();

	const bool bGround = FindGround(*World, Spot, Pawn);
	Spot.Z += Pawn->GetSimpleCollisionHalfHeight() + 10.0;
	if (bGround && Pawn->TeleportTo(Spot, Facing))
	{
		Player->SetControlRotation(Facing);
		return true;
	}

	Pawn->SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
	World->BlockTillLevelStreamingCompleted();
	return false;
}
} // namespace PangeaDevCheatsHelpers

using namespace PangeaDevCheatsHelpers;

FPangeaDevCheats::FPangeaDevCheats()
{
	PlayEndedHandle = FEditorDelegates::EndPIE.AddRaw(this, &FPangeaDevCheats::HandlePlayEnded);
}

FPangeaDevCheats::~FPangeaDevCheats()
{
	FEditorDelegates::EndPIE.Remove(PlayEndedHandle);
}

TConstArrayView<FPangeaDevCall> FPangeaDevCheats::GetCalls()
{
	return Calls;
}

TConstArrayView<FPangeaDevVariable> FPangeaDevCheats::GetVariables()
{
	return Variables;
}

TConstArrayView<const TCHAR*> FPangeaDevCheats::GetSetupAssets()
{
	static const TCHAR* const Paths[] = {KorroPath, CeratoPath, TriceratopsPath, FruitPath};
	return Paths;
}

bool FPangeaDevCheats::Tick(const float DeltaTime)
{
	if (TogglesOn.IsEmpty() || GetWorld() == nullptr)
	{
		return true;
	}

	// Walking over every character each frame is not needed; only the hero's own cheats must never lapse.
	SecondsSinceSlowPass += DeltaTime;
	const bool bSlowPass = SecondsSinceSlowPass >= 0.25f;
	if (bSlowPass)
	{
		SecondsSinceSlowPass = 0.0f;
	}

	for (const EPangeaDevToggle Toggle : TogglesOn)
	{
		if (bSlowPass || Toggle == EPangeaDevToggle::God || Toggle == EPangeaDevToggle::EndlessStats)
		{
			Apply(Toggle, true);
		}
	}

	return true;
}

void FPangeaDevCheats::HandlePlayEnded(const bool bIsSimulating)
{
	// A forgotten god mode in the next session would hide real bugs.
	TogglesOn.Empty();
	ProtectedMount.Reset();
	Kept.Reset();
	LastResult.Empty();
}

void FPangeaDevCheats::Report(const FString& Result)
{
	LastResult = Result;
	UE_LOG(LogPangeaDevMenu, Display, TEXT("%s"), *Result);
}

// ------------------------------------------------------------
// ------------------------- LOOKUP ---------------------------
// ------------------------------------------------------------

UWorld* FPangeaDevCheats::GetWorld()
{
	return GEditor != nullptr ? GEditor->PlayWorld.Get() : nullptr;
}

APlayerController* FPangeaDevCheats::GetPlayer()
{
	const UWorld* const World = GetWorld();
	return World != nullptr ? World->GetFirstPlayerController() : nullptr;
}

AACFCharacter* FPangeaDevCheats::GetHero()
{
	const APlayerController* const Player = GetPlayer();
	APawn* const Pawn = Player != nullptr ? Player->GetPawn() : nullptr;
	const UACFMountableComponent* const Mount = Pawn != nullptr ? Pawn->FindComponentByClass<UACFMountableComponent>() : nullptr;
	if (Mount != nullptr && Mount->GetRider() != nullptr)
	{
		return Cast<AACFCharacter>(Mount->GetRider());
	}

	return Cast<AACFCharacter>(Pawn);
}

AACFCharacter* FPangeaDevCheats::GetTarget() const
{
	const APlayerController* const Player = GetPlayer();
	if (Player == nullptr)
	{
		return nullptr;
	}

	// Not while the player rides it: Kill or Remove would hit the own mount.
	if (Kept.IsValid() && Kept != Player->GetPawn())
	{
		return Kept.Get();
	}

	// The free camera is a controller of its own.
	const ULocalPlayer* const LocalPlayer = GetWorld()->GetFirstLocalPlayerFromController();
	const APlayerController* const Viewer = LocalPlayer != nullptr ? ToRawPtr(LocalPlayer->PlayerController) : Player;
	FVector ViewLocation;
	FRotator ViewRotation;
	Viewer->GetPlayerViewPoint(ViewLocation, ViewRotation);

	const AACFCharacter* const Hero = GetHero();
	const float MaxDistance = 15000.0f;
	AACFCharacter* Best = nullptr;
	float BestAim = FMath::Cos(FMath::DegreesToRadians(15.0f));
	for (AACFCharacter* const Character : TActorRange<AACFCharacter>(GetWorld()))
	{
		const FVector ToCharacter = Character->GetActorLocation() - ViewLocation;
		const float Aim = ToCharacter.GetSafeNormal() | ViewRotation.Vector();
		const bool bSelectable = Character != Hero && Character != Player->GetPawn() && !Character->IsHidden();
		if (bSelectable && Aim > BestAim && ToCharacter.SizeSquared() < FMath::Square(MaxDistance))
		{
			Best = Character;
			BestAim = Aim;
		}
	}

	return Best;
}

UAQSQuestManagerComponent* FPangeaDevCheats::GetQuests()
{
	const APlayerController* const Player = GetPlayer();
	return Player != nullptr ? Player->FindComponentByClass<UAQSQuestManagerComponent>() : nullptr;
}

UPangeaWorldStateSubsystem* FPangeaDevCheats::GetWorldState()
{
	const UWorld* const World = GetWorld();
	const UGameInstance* const GameInstance = World != nullptr ? World->GetGameInstance() : nullptr;
	return GameInstance != nullptr ? GameInstance->GetSubsystem<UPangeaWorldStateSubsystem>() : nullptr;
}

UACFCheatManager* FPangeaDevCheats::GetCheatManager()
{
	APlayerController* const Player = GetPlayer();
	if (Player == nullptr)
	{
		return nullptr;
	}

	if (Cast<UACFCheatManager>(Player->CheatManager) == nullptr)
	{
		Player->CheatManager = nullptr;
		Player->CheatClass = UACFCheatManager::StaticClass();
		Player->AddCheats(true);
	}

	return Cast<UACFCheatManager>(Player->CheatManager);
}

UObject* FPangeaDevCheats::GetSenses()
{
	UClass* const Class = FindObject<UClass>(nullptr, SensesSubsystemClass);
	const UWorld* const World = GetWorld();
	return World != nullptr && Class != nullptr ? World->GetSubsystemBase(Class) : nullptr;
}

FString FPangeaDevCheats::DescribeTarget() const
{
	const AACFCharacter* const Target = GetTarget();
	if (Target == nullptr)
	{
		return TEXT("Look at a character in the game to select it.");
	}

	FString Text = GetName(*Target);
	if (const UACFGASStatisticsComponent* const Statistics = Target->GetStatisticsComponent())
	{
		const FGameplayTag Health = UACFFunctionLibrary::GetHealthTag();
		Text += FString::Printf(TEXT("  |  level %d  |  health %.0f / %.0f"), Statistics->GetCurrentLevel(), Statistics->GetCurrentValueForStatitstic(Health),
			Statistics->GetMaxValueForStatitstic(Health));
	}

	if (const APDDinosaurBase* const Creature = Cast<APDDinosaurBase>(Target); Creature != nullptr && Creature->IsTamed())
	{
		Text += FString::Printf(TEXT("  |  tamed, affection %.0f"), Creature->GetAffection());
	}

	UClass* const Class = FindObject<UClass>(nullptr, SensesClass);
	UActorComponent* const Senses = Class != nullptr ? Target->FindComponentByClass(Class) : nullptr;
	if (UFunction* const Explain = Senses != nullptr ? Senses->FindFunction(TEXT("Explain")) : nullptr)
	{
		struct
		{
			FString ReturnValue;
		} Parameters;
		Senses->ProcessEvent(Explain, &Parameters);
		Text += TEXT("\n") + Parameters.ReturnValue;
	}

	return Text;
}

// ------------------------------------------------------------
// ------------------------- TOGGLES --------------------------
// ------------------------------------------------------------

bool FPangeaDevCheats::IsOn(const EPangeaDevToggle Toggle) const
{
	// Unticks by itself when the kept character is gone.
	return Toggle == EPangeaDevToggle::KeepSelected ? Kept.IsValid() : TogglesOn.Contains(Toggle);
}

void FPangeaDevCheats::SetOn(const EPangeaDevToggle Toggle, const bool bOn)
{
	if (GetWorld() == nullptr)
	{
		return;
	}

	if (Toggle == EPangeaDevToggle::KeepSelected)
	{
		Kept = bOn ? GetTarget() : nullptr;
		return;
	}

	if (bOn)
	{
		TogglesOn.Add(Toggle);
	}
	else
	{
		TogglesOn.Remove(Toggle);
	}

	Apply(Toggle, bOn);
}

void FPangeaDevCheats::Apply(const EPangeaDevToggle Toggle, const bool bOn)
{
	AACFCharacter* const Hero = GetHero();
	const APlayerController* const Player = GetPlayer();
	AACFCharacter* const Pawn = Player != nullptr ? Cast<AACFCharacter>(Player->GetPawn()) : nullptr;

	switch (Toggle)
	{
		case EPangeaDevToggle::KeepSelected:
			break;

		case EPangeaDevToggle::God:
			if (ProtectedMount.IsValid() && ProtectedMount != Pawn)
			{
				ProtectedMount->SetIsImmortal(false);
			}
			ProtectedMount = bOn && Pawn != Hero ? Pawn : nullptr;

			// The mount too: a dead mount throws the rider off.
			for (AACFCharacter* const Character : {Hero, Pawn})
			{
				if (Character != nullptr && Character->GetDamageHandlerComponent() != nullptr)
				{
					Character->SetIsImmortal(bOn);

					// Some damage, for example poison, ignores immortality.
					Refill(*Character, bOn, false);
				}
			}
			break;

		case EPangeaDevToggle::EndlessStats:
			for (const AACFCharacter* const Character : {Hero, Pawn})
			{
				if (Character != nullptr && bOn)
				{
					Refill(*Character, false, true);
				}
			}
			break;

		case EPangeaDevToggle::Unnoticed:
			for (UObject* const Object : FindAll(SensesClass))
			{
				UActorComponent* const Senses = CastChecked<UActorComponent>(Object);
				if (bOn && Senses->IsComponentTickEnabled())
				{
					FOutputDeviceNull Ignored;
					Senses->CallFunctionByNameWithArguments(TEXT("Forget"), Ignored, Hero, true);
				}
				Senses->SetComponentTickEnabled(!bOn);
			}

			if (UPangeaStealthComponent* const Stealth = Player != nullptr ? Player->FindComponentByClass<UPangeaStealthComponent>() : nullptr)
			{
				Stealth->SetComponentTickEnabled(!bOn);
			}
			break;

		case EPangeaDevToggle::FreezeOthers:
			for (AACFCharacter* const Character : TActorRange<AACFCharacter>(GetWorld()))
			{
				if (Character != Hero && Character != Pawn)
				{
					// Not zero: game code divides by the frame time.
					Character->CustomTimeDilation = bOn ? 0.001f : 1.0f;
				}
			}
			break;

		case EPangeaDevToggle::WeaponTraces:
			for (UObject* const Object : FindAll(WeaponTraceClass))
			{
				// ACF keeps this setting protected, for the Blueprint defaults only.
				if (const FProperty* const Setting = Object->GetClass()->FindPropertyByName(TEXT("ShowDebugInfo")))
				{
					Setting->ImportText_InContainer(bOn ? TEXT("EShowInfoDuringSwing") : TEXT("EDontShowDebugInfos"), Object, Object, PPF_None);
				}
			}
			break;
	}
}

// ------------------------------------------------------------
// ------------------------- ACTIONS --------------------------
// ------------------------------------------------------------

void FPangeaDevCheats::Call(const FPangeaDevCall& DevCall)
{
	TArray<UObject*> Objects = FindAll(DevCall.ClassPath);
	const AACFCharacter* const Hero = GetHero();
	if (DevCall.bNearestOnly && Hero != nullptr && Objects.Num() > 1)
	{
		const FVector Center = Hero->GetActorLocation();
		Objects.Sort([&Center](const UObject& Left, const UObject& Right)
			{ return FVector::DistSquared(GetPlace(&Left), Center) < FVector::DistSquared(GetPlace(&Right), Center); });
		Objects.SetNum(1);
	}

	int32 NumCalled = 0;
	for (UObject* const Object : Objects)
	{
		// An earlier call may have destroyed it.
		FStringOutputDevice Errors;
		if (IsValid(Object) && Object->CallFunctionByNameWithArguments(DevCall.Command, Errors, GetPlayer(), true))
		{
			++NumCalled;
		}
	}

	Report(FString::Printf(TEXT("%s: called on %d object(s). Refusals are in the Output Log."), DevCall.Label, NumCalled));
}

void FPangeaDevCheats::RunConsoleCommand(const FString& Command)
{
	// Cheats go straight to the player's cheat manager: in the free camera the console no longer reaches it.
	FOutputDeviceNull Ignored;
	UACFCheatManager* const Cheats = GetCheatManager();
	const bool bCheat = Cheats != nullptr && Cheats->CallFunctionByNameWithArguments(*Command, Ignored, nullptr);
	ULocalPlayer* const LocalPlayer = GetWorld() != nullptr ? GetWorld()->GetFirstLocalPlayerFromController() : nullptr;
	if (!bCheat && LocalPlayer != nullptr)
	{
		LocalPlayer->ConsoleCommand(Command);
	}

	Report(Command);
}

void FPangeaDevCheats::RefillStats(AACFCharacter* const Character)
{
	if (Character == nullptr)
	{
		Report(TEXT("Nobody selected."));
		return;
	}

	Refill(*Character, true, true);
	Report(FString::Printf(TEXT("%s: all stats full."), *GetName(*Character)));
}

void FPangeaDevCheats::LevelUp(AACFCharacter* const Character)
{
	UACFGASStatisticsComponent* const Statistics = Character != nullptr ? Character->GetStatisticsComponent() : nullptr;
	if (Statistics == nullptr)
	{
		Report(TEXT("Nobody selected."));
		return;
	}

	// Through experience, so rewards and announcements of a real level-up run.
	Statistics->AddExp(FMath::Max(1, Statistics->GetTotaleExpToNextLevel() - Statistics->GetCurrentExp()));
	Report(FString::Printf(TEXT("%s: level %d."), *GetName(*Character), Statistics->GetCurrentLevel()));
}

void FPangeaDevCheats::Kill(AACFCharacter* const Character)
{
	if (Character == nullptr)
	{
		Report(TEXT("Nobody selected."));
		return;
	}

	AACFCharacter* const Hero = GetHero();
	if (Hero != nullptr && Character != Hero)
	{
		// A real hit: without one, creatures that die as a ragdoll stay standing.
		const FVector Direction = (Character->GetActorLocation() - Hero->GetActorLocation()).GetSafeNormal();
		const FHitResult Hit(Character, Character->GetMesh(), Character->GetActorLocation(), -Direction);
		UGameplayStatics::ApplyPointDamage(Character, 1000000.0f, Direction, Hit, GetPlayer(), Hero, UMeleeDamageType::StaticClass());
	}

	if (Character->IsAlive())
	{
		Character->KillCharacter();
	}

	Report(FString::Printf(TEXT("%s: killed."), *GetName(*Character)));
}

void FPangeaDevCheats::Revive(AACFCharacter* const Character)
{
	if (Character == nullptr || Character->IsAlive())
	{
		Report(TEXT("Nobody dead to revive."));
		return;
	}

	// A downed companion is packed away and has its own way back.
	APDDinosaurBase* const Creature = Cast<APDDinosaurBase>(Character);
	if (Creature != nullptr && Creature->IsPacked())
	{
		Creature->Unpack(Creature->GetActorLocation());
	}
	else
	{
		Character->ReviveCharacter(1.0f);
	}

	Report(FString::Printf(TEXT("%s: revived."), *GetName(*Character)));
}

void FPangeaDevCheats::AddSkillPoints(const int32 Amount)
{
	const AACFCharacter* const Hero = GetHero();
	if (UACFGASStatisticsComponent* const Statistics = Hero != nullptr ? Hero->GetStatisticsComponent() : nullptr)
	{
		Statistics->SetAvailablePerks(Statistics->GetAvailablePerks() + Amount);
		Report(FString::Printf(TEXT("Skill points: %d."), Statistics->GetAvailablePerks()));
	}
}

void FPangeaDevCheats::AddCurrency(const float Amount)
{
	const AACFCharacter* const Hero = GetHero();
	if (UACFCurrencyComponent* const Currency = Hero != nullptr ? Hero->FindComponentByClass<UACFCurrencyComponent>() : nullptr)
	{
		Currency->AddCurrency(Amount);
		Report(FString::Printf(TEXT("Currency: %.0f."), Currency->GetCurrentCurrencyAmount()));
	}
}

void FPangeaDevCheats::RaisePangeaAttributes(const float Amount)
{
	const AACFCharacter* const Hero = GetHero();
	UAbilitySystemComponent* const Abilities = Hero != nullptr ? Hero->FindComponentByClass<UAbilitySystemComponent>() : nullptr;
	if (Abilities == nullptr)
	{
		return;
	}

	int32 NumRaised = 0;
	for (TFieldIterator<FProperty> It(UPangeaAttributeSet::StaticClass(), EFieldIteratorFlags::ExcludeSuper); It; ++It)
	{
		const FGameplayAttribute Attribute(*It);
		if (FGameplayAttribute::IsGameplayAttributeDataProperty(*It) && Abilities->HasAttributeSetForAttribute(Attribute))
		{
			Abilities->SetNumericAttributeBase(Attribute, FMath::Max(0.0f, Abilities->GetNumericAttributeBase(Attribute) + Amount));
			++NumRaised;
		}
	}

	Report(FString::Printf(TEXT("%d Pangea stats changed by %.0f."), NumRaised, Amount));
}

void FPangeaDevCheats::GiveItem(const FString& ClassPath, const int32 Quantity)
{
	UACFCheatManager* const Cheats = GetCheatManager();
	if (Cheats == nullptr || ClassPath.IsEmpty() || GetHero() != GetPlayer()->GetPawn())
	{
		Report(TEXT("Pick an item first, and dismount: the item would go to the mount."));
		return;
	}

	Cheats->GiveItemByBlueprint(ClassPath, Quantity);
	Report(FString::Printf(TEXT("Gave %d x %s."), Quantity, *FPackageName::ObjectPathToObjectName(ClassPath)));
}

void FPangeaDevCheats::SetGameSpeed(const float Speed)
{
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), Speed);
	Report(FString::Printf(TEXT("Game speed: %.2f."), Speed));
}

void FPangeaDevCheats::Tame(AACFCharacter& Creature)
{
	if (IPDTameableInterface* const Tameable = GetTameable(Creature))
	{
		Tameable->BecomeTame(GetHero());
	}
}

void FPangeaDevCheats::SpawnCreature(const FString& DefinitionPath, const bool bTamed)
{
	APDDinosaurBase* const Creature = SpawnAhead(DefinitionPath, 800.0, true);
	if (Creature == nullptr)
	{
		Report(TEXT("Pick a creature with a creature class first, and look where there is ground."));
		return;
	}

	Report(FString::Printf(TEXT("Spawned %s."), *FPackageName::ObjectPathToObjectName(DefinitionPath)));
	if (bTamed)
	{
		TameSoon(*Creature, [](APDDinosaurBase&) {});
	}
}

void FPangeaDevCheats::TameSoon(APDDinosaurBase& Creature, TFunction<void(APDDinosaurBase&)> Then)
{
	// Its taming rules arrive with the ACF initialization, shortly after the spawn.
	const float InitializationSeconds = 0.3f;
	RunLater(Creature, InitializationSeconds, [Then = MoveTemp(Then)](APDDinosaurBase& Spawned)
		{
			Tame(Spawned);
			Then(Spawned);
		});
}

bool FPangeaDevCheats::CanSetUp()
{
	const AACFCharacter* const Hero = GetHero();
	const bool bReady = Hero != nullptr && Hero->IsAlive() && Hero == GetPlayer()->GetPawn();
	if (!bReady)
	{
		Report(TEXT("Get off your mount first."));
	}

	return bReady;
}

APDDinosaurBase* FPangeaDevCheats::SpawnForSetup(const TCHAR* const DefinitionPath, const double Distance)
{
	if (!CanSetUp())
	{
		return nullptr;
	}

	APDDinosaurBase* const Creature = SpawnAhead(DefinitionPath, Distance, false);
	if (Creature == nullptr)
	{
		Report(TEXT("No ground ahead. Turn, or go to open ground."));
	}

	return Creature;
}

void FPangeaDevCheats::SetUpTaming()
{
	const UPangeaCompanionCommandComponent* const Commander = UPangeaCompanionCommandComponent::FindCommander(GetWorld());
	if (Commander != nullptr && !Commander->HasFreeCompanionSlot())
	{
		Report(TEXT("You have no free companion place, so the game refuses taming. Send one to the stable first."));
		return;
	}

	if (APDDinosaurBase* const Creature = SpawnForSetup(KorroPath, 1200.0))
	{
		GiveItem(FruitPath, 5);
		Kept = Creature;
		Report(TEXT("Taming: a calm Korro ahead, 5 fruit in your bag. Crouch and walk up to it."));
	}
}

void FPangeaDevCheats::SetUpHunt()
{
	if (APDDinosaurBase* const Creature = SpawnForSetup(CeratoPath, 5000.0))
	{
		const double WindSpeed = 500.0;
		SetTimeOfDay(0.0f);
		SetWind((GetHero()->GetActorLocation() - Creature->GetActorLocation()).GetSafeNormal2D() * WindSpeed);
		Kept = Creature;
		Report(TEXT("Hunt: midnight, a Cerato 50 m ahead, and the wind blows from it to you. Level wind and Morning end it."));
	}
}

void FPangeaDevCheats::SetUpRiding()
{
	APDDinosaurBase* const Creature = SpawnForSetup(KorroPath, 400.0);
	if (Creature == nullptr)
	{
		return;
	}

	Report(TEXT("Riding: a tamed Korro arrives."));
	TameSoon(*Creature, [this](APDDinosaurBase& Mount)
		{
			// The tamed creature gets another controller first.
			const float ControllerSeconds = 0.5f;
			RunLater(Mount, ControllerSeconds, [this](APDDinosaurBase& Ready)
				{
					const AACFCharacter* const Hero = GetHero();
					UACFRiderComponent* const Rider = Hero != nullptr ? Hero->FindComponentByClass<UACFRiderComponent>() : nullptr;
					if (Rider != nullptr)
					{
						Rider->StartMount(Ready.FindComponentByClass<UACFMountableComponent>());
					}

					Report(Rider != nullptr && Rider->IsRiding() ? TEXT("Riding: you ride a tamed Korro.") : TEXT("Riding: you could not get on. The Korro is tamed."));
				});
		});
}

void FPangeaDevCheats::SetUpBreeding()
{
	if (!CanSetUp())
	{
		return;
	}

	const TArray<UObject*> Stables = FindAll(StableActorClass);
	AActor* const Stable = Stables.IsEmpty() ? nullptr : Cast<AActor>(Stables[0]);
	const USceneComponent* const KeeperSpot = Stable != nullptr ? Cast<USceneComponent>(Stable->GetDefaultSubobjectByName(TEXT("KeeperSpot"))) : nullptr;
	if (KeeperSpot == nullptr)
	{
		Report(TEXT("No stable is loaded here. Go to it first."));
		return;
	}

	// X of this spot points out of the stable.
	const FVector Outwards = KeeperSpot->GetForwardVector().GetSafeNormal2D();
	if (!MovePlayer(KeeperSpot->GetComponentLocation() + Outwards * 200.0, (-Outwards).Rotation().Yaw))
	{
		Report(TEXT("No room in front of the stable."));
		return;
	}

	Report(TEXT("Breeding: a Triceratops pair moves into the stable. Open the stable here to breed them."));
	const TPair<const TCHAR*, double> Pair[] = {{TEXT("SetGender Male"), -450.0}, {TEXT("SetGender Female"), 450.0}};
	for (const TPair<const TCHAR*, double>& Parent : Pair)
	{
		const TCHAR* const Gender = Parent.Key;
		const FVector Place = Stable->GetActorLocation() + Stable->GetActorRightVector() * Parent.Value;
		if (APDDinosaurBase* const Creature = Spawn(TriceratopsPath, Place, Stable->GetActorRotation().Yaw))
		{
			TameSoon(*Creature, [this, Gender](APDDinosaurBase& Tamed) { MoveIntoStable(Tamed, Gender); });
		}
		else
		{
			Report(TEXT("Breeding: no ground in the stable."));
		}
	}
}

void FPangeaDevCheats::MoveIntoStable(APDDinosaurBase& Parent, const TCHAR* const Gender)
{
	UClass* const Class = FindObject<UClass>(nullptr, BreedableClass);
	if (UActorComponent* const Breedable = Class != nullptr ? Parent.FindComponentByClass(Class) : nullptr)
	{
		FOutputDeviceNull Ignored;
		Breedable->CallFunctionByNameWithArguments(Gender, Ignored, nullptr, true);
	}

	// The stable finds a free spot and refuses when it is full.
	const TArray<UObject*> Stables = FindAll(StableClass);
	UFunction* const Send = Stables.IsEmpty() ? nullptr : Stables[0]->FindFunction(TEXT("SendToStable"));
	if (Send == nullptr)
	{
		return;
	}

	struct
	{
		APDDinosaurBase* Creature;
		FText OutReason;
		bool ReturnValue = false;
	} Parameters{&Parent};
	Stables[0]->ProcessEvent(Send, &Parameters);
	if (!Parameters.ReturnValue)
	{
		Report(FString::Printf(TEXT("Breeding: the stable refused one. %s"), *Parameters.OutReason.ToString()));
		Parent.Destroy();
	}
}

void FPangeaDevCheats::TameTarget()
{
	APDDinosaurBase* const Creature = Cast<APDDinosaurBase>(GetTarget());
	if (Creature == nullptr)
	{
		Report(TEXT("No creature selected."));
		return;
	}

	Tame(*Creature);
	Report(FString::Printf(TEXT("%s: %s."), *GetName(*Creature), Creature->IsTamed() ? TEXT("tamed") : TEXT("its species cannot be tamed")));
}

void FPangeaDevCheats::ChangeTargetAffection(const float Amount)
{
	APDDinosaurBase* const Creature = Cast<APDDinosaurBase>(GetTarget());
	if (Creature == nullptr || !Creature->IsTamed())
	{
		Report(TEXT("No tamed creature selected."));
		return;
	}

	Creature->ChangeAffection(Amount);
	Report(FString::Printf(TEXT("%s: affection %.0f."), *GetName(*Creature), Creature->GetAffection()));
}

void FPangeaDevCheats::ProvokeTarget()
{
	APDDinosaurBase* const Creature = Cast<APDDinosaurBase>(GetTarget());
	if (Creature == nullptr || Creature->IsTamed())
	{
		Report(TEXT("No wild creature selected."));
		return;
	}

	Creature->Provoke(GetHero());
	Report(FString::Printf(TEXT("%s: provoked."), *GetName(*Creature)));
}

void FPangeaDevCheats::BringTarget()
{
	AACFCharacter* const Target = GetTarget();
	const AACFCharacter* const Hero = GetHero();
	if (Target == nullptr || Hero == nullptr)
	{
		Report(TEXT("Nobody selected."));
		return;
	}

	const FVector Place = Hero->GetActorLocation() + Hero->GetActorForwardVector() * 600.0f + FVector(0.0, 0.0, 100.0);
	const bool bMoved = Target->TeleportTo(Place, Target->GetActorRotation());
	Report(FString::Printf(TEXT("%s: %s."), *GetName(*Target), bMoved ? TEXT("brought here") : TEXT("no room in front of you")));
}

void FPangeaDevCheats::DestroyTarget()
{
	AACFCharacter* const Target = GetTarget();
	if (Target == nullptr)
	{
		Report(TEXT("Nobody selected."));
		return;
	}

	Report(FString::Printf(TEXT("%s: removed."), *GetName(*Target)));
	Target->Destroy();
}

void FPangeaDevCheats::ReviveCompanions()
{
	const APlayerController* const Player = GetPlayer();
	if (UPangeaCompanionCommandComponent* const Commander = Player != nullptr ? Player->FindComponentByClass<UPangeaCompanionCommandComponent>() : nullptr)
	{
		Report(FString::Printf(TEXT("Companions revived: %d."), Commander->RevivePackedCompanions()));
	}
}

void FPangeaDevCheats::StartQuest(const FString& QuestTag)
{
	UAQSQuestManagerComponent* const Quests = GetQuests();
	const bool bStarted = Quests != nullptr && !QuestTag.IsEmpty() && Quests->StartQuest(FGameplayTag::RequestGameplayTag(*QuestTag, false));
	Report(FString::Printf(TEXT("%s: %s."), *QuestTag, bStarted ? TEXT("started") : TEXT("not started, see the Output Log")));
}

void FPangeaDevCheats::CompleteQuest(const FString& QuestTag)
{
	UAQSQuestManagerComponent* const Quests = GetQuests();
	const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(*QuestTag, false);
	if (Quests == nullptr || !Tag.IsValid())
	{
		Report(TEXT("Pick a quest first."));
		return;
	}

	if (!Quests->IsQuestInProgressByTag(Tag))
	{
		Quests->StartQuest(Tag);
	}

	Quests->DEBUG_CompleteQuest(Tag);
	Report(FString::Printf(TEXT("%s: %s."), *QuestTag, Quests->IsQuestCompletedByTag(Tag) ? TEXT("completed") : TEXT("not completed, see the Output Log")));
}

void FPangeaDevCheats::ProceedTrackedQuest()
{
	if (UAQSQuestManagerComponent* const Quests = GetQuests())
	{
		Report(FString::Printf(TEXT("%s: objectives completed."), *Quests->GetCurrentlyTrackedQuestTag().ToString()));
		Quests->DEBUG_ProceedTrackedQuest();
	}
}

void FPangeaDevCheats::CompleteTrackedQuest()
{
	if (const UAQSQuestManagerComponent* const Quests = GetQuests())
	{
		CompleteQuest(Quests->GetCurrentlyTrackedQuestTag().ToString());
	}
}

void FPangeaDevCheats::ChangeTargetMind(const TArray<FString>& Commands, const TCHAR* const Result)
{
	const APDDinosaurBase* const Creature = Cast<APDDinosaurBase>(GetTarget());
	UClass* const Class = FindObject<UClass>(nullptr, SensesClass);
	UActorComponent* const Senses = Creature != nullptr && Class != nullptr ? Creature->FindComponentByClass(Class) : nullptr;
	if (Senses == nullptr || Creature->IsTamed() || Creature->bDomestic || !Creature->IsAlive())
	{
		Report(TEXT("No wild creature selected."));
		return;
	}

	for (const FString& Command : Commands)
	{
		FOutputDeviceNull Ignored;
		Senses->CallFunctionByNameWithArguments(*Command, Ignored, GetHero(), true);
	}

	Report(FString::Printf(TEXT("%s: %s."), *GetName(*Creature), Result));
}

void FPangeaDevCheats::MakeTargetSuspicious()
{
	if (const AACFCharacter* const Hero = GetHero())
	{
		// Between the default borders of suspecting and detecting.
		const float Certainty = 0.35f;
		const FVector Place = Hero->GetActorLocation();
		ChangeTargetMind({TEXT("Forget"), FString::Printf(TEXT("Tell (X=%f,Y=%f,Z=%f) %f"), Place.X, Place.Y, Place.Z, Certainty)}, TEXT("suspicious"));
	}
}

void FPangeaDevCheats::FrightenTarget()
{
	ChangeTargetMind({TEXT("Frighten")}, TEXT("runs from you, if its species can flee"));
}

void FPangeaDevCheats::MakeTargetForget()
{
	ChangeTargetMind({TEXT("Forget")}, TEXT("has forgotten you"));
}

TMap<FString, FVector> FPangeaDevCheats::GetPlaces()
{
	TMap<FString, FVector> Places;
	UWorld* const World = GetWorld();
	if (World == nullptr)
	{
		return Places;
	}

	const auto AddPlace = [&Places](const UClass* const Class, const FString& Label, const FVector& Location)
	{
		const TCHAR* Kind = nullptr;
		if (Class->IsChildOf<APDDinosaurBase>())
		{
			Kind = TEXT("Creature");
		}
		else if (Class->IsChildOf<AACFCharacter>())
		{
			Kind = TEXT("Person");
		}
		else if (Class->IsChildOf<APlayerStart>() || FPackageName::GetShortName(Class->GetOutermost()).Contains(TEXT("Pangea")))
		{
			Kind = TEXT("Place");
		}

		if (Kind != nullptr)
		{
			Places.FindOrAdd(FString::Printf(TEXT("%s - %s"), Kind, *Label), Location);
		}
	};

	// World Partition knows every placed actor, but not where a creature has walked to, so the living ones come first.
	const AActor* const Hero = GetHero();
	const UWorld* const EditorWorld = GEditor->GetEditorWorldContext().World();
	const bool bSameLevel = EditorWorld != nullptr && UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) == EditorWorld->GetOutermost()->GetName();
	UWorldPartition* const Partition = bSameLevel ? EditorWorld->GetWorldPartition() : nullptr;
	for (const AActor* const Actor : TActorRange<AActor>(World))
	{
		// The player class also has a body without a place: one that waits far outside the level.
		const bool bPlayer = Hero != nullptr && Actor->IsA(Hero->GetClass());
		if (!bPlayer && (Partition == nullptr || Actor->IsA<AACFCharacter>()))
		{
			AddPlace(GetNativeClass(*Actor), Actor->GetActorLabel(), Actor->GetActorLocation());
		}
	}

	if (Partition != nullptr)
	{
		FWorldPartitionHelpers::ForEachActorDescInstance(Partition, [&AddPlace](const FWorldPartitionActorDescInstance* const Placed)
		{
			if (const UClass* const Class = Placed->GetActorNativeClass())
			{
				AddPlace(Class, Placed->GetActorLabelOrName().ToString(), Placed->GetActorTransform().GetLocation());
			}

			return true;
		});
	}

	return Places;
}

void FPangeaDevCheats::TeleportToPlace(const FString& Place)
{
	const APlayerController* const Player = GetPlayer();
	const APawn* const Pawn = Player != nullptr ? Player->GetPawn() : nullptr;
	const TMap<FString, FVector> Places = GetPlaces();
	const FVector* const Target = Places.Find(Place);
	if (Pawn == nullptr || Target == nullptr)
	{
		Report(TEXT("Pick a place first."));
		return;
	}

	// Beside it, not inside it.
	const double Distance = 500.0;
	const FVector Away = (Pawn->GetActorLocation() - *Target).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const bool bMoved = MovePlayer(*Target + Away * Distance, (-Away).Rotation().Yaw);
	Report(FString::Printf(TEXT("%s: %s."), *Place, bMoved ? TEXT("you are there") : TEXT("no ground or no room beside it")));
}

void FPangeaDevCheats::TeleportToQuestTarget()
{
	if (UACFCheatManager* const Cheats = GetCheatManager())
	{
		Cheats->TeleportToTarget();
		Report(TEXT("Teleport to the quest target. Without a known target nothing happens, see the Output Log."));
	}
}

void FPangeaDevCheats::DiscoverMap()
{
	if (UACFCheatManager* const Cheats = GetCheatManager())
	{
		Cheats->DiscoverAllLocations();
		Report(TEXT("All map locations discovered."));
	}
}

void FPangeaDevCheats::SetWorldState(const FString& KeyTag, const int32 Value)
{
	UPangeaWorldStateSubsystem* const WorldState = GetWorldState();
	const FGameplayTag Key = FGameplayTag::RequestGameplayTag(*KeyTag, false);
	if (WorldState == nullptr || !Key.IsValid())
	{
		Report(TEXT("Pick a world state first."));
		return;
	}

	WorldState->SetValue(Key, Value);
	Report(FString::Printf(TEXT("%s = %d."), *KeyTag, WorldState->GetValue(Key)));
}

void FPangeaDevCheats::SetTimeOfDay(const float Hours)
{
	const TArray<UObject*> DayActors = FindAll(DayActorClass);
	for (UObject* const DayActor : DayActors)
	{
		FOutputDeviceNull Ignored;
		DayActor->CallFunctionByNameWithArguments(*FString::Printf(TEXT("SetTimeOfDay %f"), Hours), Ignored, nullptr, true);
	}

	Report(DayActors.IsEmpty() ? FString(TEXT("This level has no day and night actor."))
							   : FString::Printf(TEXT("It is %02.0f:00. The clock runs on from here."), Hours));
}

void FPangeaDevCheats::SetWind(const FVector& Wind)
{
	if (UObject* const Senses = GetSenses())
	{
		FOutputDeviceNull Ignored;
		const FString Command = FString::Printf(TEXT("SetWind (X=%f,Y=%f,Z=%f)"), Wind.X, Wind.Y, Wind.Z);
		Senses->CallFunctionByNameWithArguments(*Command, Ignored, nullptr, true);
		Report(FString::Printf(TEXT("Wind fixed at %.0f cm/s."), Wind.Size()));
	}
}

void FPangeaDevCheats::ClearWind()
{
	if (UObject* const Senses = GetSenses())
	{
		FOutputDeviceNull Ignored;
		Senses->CallFunctionByNameWithArguments(TEXT("ClearWind"), Ignored, nullptr, true);
		Report(TEXT("Wind follows the level again."));
	}
}

void FPangeaDevCheats::Save()
{
	const UWorld* const World = GetWorld();
	if (UALSLoadAndSaveSubsystem* const Saves = World != nullptr ? UGameInstance::GetSubsystem<UALSLoadAndSaveSubsystem>(World->GetGameInstance()) : nullptr)
	{
		Saves->SaveGameWorld(SaveSlot, FOnSaveFinished(), true, false, TEXT("Dev menu"));
		Report(TEXT("Saving to the dev slot."));
	}
}

void FPangeaDevCheats::Load()
{
	const UWorld* const World = GetWorld();
	if (!UGameplayStatics::DoesSaveGameExist(SaveSlot, 0))
	{
		Report(TEXT("The dev slot is empty."));
		return;
	}

	if (UALSLoadAndSaveSubsystem* const Saves = World != nullptr ? UGameInstance::GetSubsystem<UALSLoadAndSaveSubsystem>(World->GetGameInstance()) : nullptr)
	{
		Report(TEXT("Loading the dev slot."));
		Saves->LoadGameWorld(SaveSlot, FOnLoadFinished());
	}
}
