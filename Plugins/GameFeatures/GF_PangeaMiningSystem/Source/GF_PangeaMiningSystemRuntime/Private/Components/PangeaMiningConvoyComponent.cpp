#include "Components/PangeaMiningConvoyComponent.h"

#include "ACFAIController.h"
#include "Actors/ACFCharacter.h"
#include "Actors/MiningSiteActor.h"
#include "Characters/PDDinosaurBase.h"
#include "Components/CapsuleComponent.h"
#include "Components/MiningSitePresentationCoordinatorComponent.h"
#include "Components/PangeaMiningTransportComponent.h"
#include "Components/PangeaMiningTransportJobComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Interfaces/ACFEntityInterface.h"
#include "Navigation/CrowdFollowingComponent.h"
#include "NavigationData.h"
#include "NavigationInvokerComponent.h"
#include "NavigationSystem.h"
#include "Runtime/MiningPresentationActorRetirement.h"
#include "Runtime/PangeaMiningConvoyFormation.h"

namespace PangeaMiningConvoyComponentHelpers
{
/** Tag of the cart component that remembers where the axle stands on the ground, independent of the animal that tows it. */
const FName AxleTag(TEXT("Pangea.Mining.Convoy.Axle"));

/** Creates a goal marker at a place relative to Parent. It moves with Parent and only exists on the server. */
void SpawnMarker(AActor& Parent, const FName Tag, const FVector& Offset)
{
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	const FTransform Place(Parent.GetActorRotation(), Parent.GetActorTransform().TransformPositionNoScale(Offset));
	AActor* const Marker = Parent.GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), Place, Params);
	if (Marker == nullptr)
	{
		return;
	}

	USceneComponent* const Root = NewObject<USceneComponent>(Marker, NAME_None, RF_Transient);
	Root->SetMobility(EComponentMobility::Movable);
	Marker->SetRootComponent(Root);
	Root->RegisterComponent();
	Marker->SetActorTransform(Place);
	Marker->Tags = {PangeaMiningConvoyFormation::MarkerTag, Tag};
	Marker->AttachToActor(&Parent, FAttachmentTransformRules::KeepWorldTransform);
}

void DestroyMarkers(const AActor* Parent)
{
	if (!IsValid(Parent))
	{
		return;
	}

	TArray<AActor*> Attached;
	Parent->GetAttachedActors(Attached);

	for (AActor* Marker : Attached)
	{
		if (IsValid(Marker) && Marker->ActorHasTag(PangeaMiningConvoyFormation::MarkerTag))
		{
			Marker->Destroy();
		}
	}
}

/** Height of the ground below Point, or Fallback when there is none or when it is too steep for a cart of this length. */
double FindGroundHeight(const UWorld& World, const FVector& Point, const double Fallback, const double Length)
{
	const double MaxStep = Length * .5;
	FHitResult Hit;
	const bool bHit = World.LineTraceSingleByObjectType(Hit,
		FVector(Point.X, Point.Y, Fallback + MaxStep),
		FVector(Point.X, Point.Y, Fallback - MaxStep),
		FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionQueryParams(SCENE_QUERY_STAT(PangeaMiningCart), false));

	return bHit && !Hit.bStartPenetrating ? Hit.ImpactPoint.Z : Fallback;
}

/**
 * Lets the cart roll behind Puller like a trailer. It stays attached, so clients get its place relative to the animal, but its
 * axle keeps its own place on the ground and is only drawn along. Tow gives the distance and the height.
 */
void TrailCart(AActor& Cart, const ACharacter& Puller, const FTransform& Tow, const float DeltaTime)
{
	const double Length = FMath::Max(1., FMath::Abs(Tow.GetLocation().X));
	const double HalfHeight = Puller.GetSimpleCollisionHalfHeight();
	const FVector Feet = Puller.GetActorLocation() - FVector(0., 0., HalfHeight);
	USceneComponent* Axle = Cart.FindComponentByTag<USceneComponent>(AxleTag);
	const bool bPlaced = Axle != nullptr;
	if (!bPlaced)
	{
		Axle = NewObject<USceneComponent>(&Cart, NAME_None, RF_Transient);
		Axle->ComponentTags.Add(AxleTag);
		Axle->SetupAttachment(Cart.GetRootComponent());
		Axle->SetUsingAbsoluteLocation(true);
		Axle->RegisterComponent();
		Axle->SetWorldLocation(Feet - Puller.GetActorForwardVector().GetSafeNormal2D() * Length);
	}

	const FVector Previous = Axle->GetComponentLocation();
	const double PullerYaw = Puller.GetActorRotation().Yaw;
	const FVector Pull = (Feet - Previous).GetSafeNormal2D(UE_SMALL_NUMBER, Puller.GetActorForwardVector());
	const double Hitch = FMath::Clamp(FRotator::NormalizeAxis(Pull.Rotation().Yaw - PullerYaw),
		-GetDefault<UPangeaMiningSettings>()->MaxCartAngle,
		GetDefault<UPangeaMiningSettings>()->MaxCartAngle);
	const double Yaw = PullerYaw + Hitch;
	FVector Ground = Feet - FRotator(0., Yaw, 0.).Vector() * Length;
	Ground.Z = FindGroundHeight(*Puller.GetWorld(), Ground, Feet.Z, Length);

	if (bPlaced)
	{
		// Roll over small steps in the ground instead of jumping onto them.
		Ground.Z = FMath::FInterpTo(Previous.Z, Ground.Z, DeltaTime, 8.);
	}

	Axle->SetWorldLocation(Ground);
	const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(Feet.Z - Ground.Z, Length));
	Cart.SetActorLocationAndRotation(
		Ground + FVector(0., 0., HalfHeight + Tow.GetLocation().Z), FRotator(Pitch, Yaw, 0.).Quaternion() * Tow.GetRotation());
}

/** True from the end of unloading until the cart points along the road again. */
bool IsCartTurning(const AActor& Cart, const FPangeaMiningShipment& Trip)
{
	const UPangeaMiningSettings* const Settings = GetDefault<UPangeaMiningSettings>();
	const double TurningArea = 2. * Settings->TurnRadius + Settings->DraftGap;
	const FVector WayBack = (Trip.Origin - Trip.Destination).GetSafeNormal2D();

	// The road can bend, so farther away the direction says nothing about the turn.
	return Trip.Phase == EPangeaMiningShipmentPhase::Returning && FVector::DistSquared2D(Cart.GetActorLocation(), Trip.Destination) < FMath::Square(TurningArea)
		&& FVector::DotProduct(Cart.GetActorForwardVector().GetSafeNormal2D(), WayBack) < PangeaMiningConvoyFormation::CartTurnedDot;
}

/** Moves the marker of an escort so that it keeps out of the way of the cart on its way to its place. */
void GuideEscortRoundCart(const AActor& Cart, const AActor& Escort, const int32 Slot, const FPangeaMiningShipment& Trip)
{
	AActor* const Marker = PangeaMiningConvoyFormation::FindMarker(&Cart, PangeaMiningConvoyFormation::GetEscortMarkerTag(Slot));
	if (Marker == nullptr)
	{
		return;
	}

	const FTransform CartTransform = Cart.GetActorTransform();
	const FVector Position = CartTransform.InverseTransformPositionNoScale(Escort.GetActorLocation());
	const FBox Bounds = Cart.CalculateComponentsBoundingBoxInLocalSpace(true);
	FVector Goal = IsCartTurning(Cart, Trip)
		? PangeaMiningConvoyFormation::GetEscortTurnGoal(Position, CartTransform, Trip, Bounds.Min.X)
		: PangeaMiningConvoyFormation::GetEscortGoal(Position, PangeaMiningConvoyFormation::GetEscortPlace(Slot, true), Bounds.Min.X, Bounds.Max.X);

	Goal.Z = CartTransform.InverseTransformPositionNoScale(Marker->GetActorLocation()).Z;
	Marker->SetActorLocation(CartTransform.TransformPositionNoScale(Goal));
}
} // namespace PangeaMiningConvoyComponentHelpers

UPangeaMiningConvoyComponent::UPangeaMiningConvoyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = .25f;
}

UPangeaMiningTransportComponent* UPangeaMiningConvoyComponent::GetTransport() const
{
	return GetOwner() != nullptr ? GetOwner()->FindComponentByClass<UPangeaMiningTransportComponent>() : nullptr;
}

AACFCharacter* UPangeaMiningConvoyComponent::GetCourier() const
{
	return Courier;
}

AActor* UPangeaMiningConvoyComponent::GetCart() const
{
	return Cart;
}

AACFCharacter* UPangeaMiningConvoyComponent::GetDraftAnimal() const
{
	return DraftAnimal;
}

bool UPangeaMiningConvoyComponent::IsDraftReadyForArrival(const FVector& Goal) const
{
	const UPangeaMiningTransportComponent* const Transport = GetTransport();
	if (Transport == nullptr || ManifestId != Transport->GetShipment().Id)
	{
		return false;
	}

	if (Transport->GetShipment().DraftAnimalClass.IsNull())
	{
		return true;
	}

	const AACFAIController* const AI = IsValid(DraftAnimal) ? Cast<AACFAIController>(DraftAnimal->GetController()) : nullptr;
	return IsValid(DraftAnimal) && DraftAnimal->IsAlive() && IsValid(Cart) && Cart->GetAttachParentActor() == DraftAnimal && AI != nullptr
		&& AI->GetOwner() == GetOwner() && !AI->IsExecutingCommand()
		&& AI->GetAIState().MatchesTagExact(FGameplayTag::RequestGameplayTag(TEXT("AIState.Routine")))
		&& FVector::DistSquared(DraftAnimal->GetActorLocation(), Goal) <= FMath::Square(450.);
}

TArray<AACFCharacter*> UPangeaMiningConvoyComponent::GetEscorts() const
{
	TArray<AACFCharacter*> Result;

	for (AACFCharacter* Escort : Escorts)
	{
		if (IsValid(Escort))
		{
			Result.Add(Escort);
		}
	}

	return Result;
}

AACFCharacter* UPangeaMiningConvoyComponent::SpawnMember(UClass* Class, const FVector& GroundLocation, int32 EscortSlot)
{
	AMiningSiteActor* const Site = Cast<AMiningSiteActor>(GetOwner());
	UMiningSitePresentationCoordinatorComponent* const Coordinator =
		Site != nullptr ? Cast<UMiningSitePresentationCoordinatorComponent>(Site->PresentationCoordinator) : nullptr;
	const UMiningSitePresentationConfig* const Config = Coordinator != nullptr ? Coordinator->GetPresentationConfig(Site->MiningSiteComponent) : nullptr;
	UNavigationSystemV1* const Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation Point;

	if (Site == nullptr || Coordinator == nullptr || Config == nullptr || !Config->bUseACFRoutineJobs || Class == nullptr
		|| !Class->IsChildOf(AACFCharacter::StaticClass()) || Nav == nullptr)
	{
		return nullptr;
	}

	const AACFCharacter* const Defaults = CastChecked<AACFCharacter>(Class->GetDefaultObject());
	const UCapsuleComponent* const Capsule = Defaults->GetCapsuleComponent();
	if (Capsule == nullptr)
	{
		return nullptr;
	}

	// ACharacter's GetSimpleCollision* getters deliberately return zero on CDOs.
	// Read the authored capsule template instead, including its component scale.
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	FNavAgentProperties Agent = Defaults->GetNavAgentPropertiesRef();

	if (EscortSlot == DraftAnimalSlot)
	{
		// A CDO's movement component has not received its live capsule update yet.
		Agent.AgentRadius = Radius;
		Agent.AgentHeight = HalfHeight * 2.f;
	}

	const ANavigationData* const NavData = Nav->GetNavDataForProps(Agent, GroundLocation);
	if (NavData == nullptr)
	{
		return nullptr;
	}

	// Never silently use the 35cm humanoid navmesh for a 72cm Korro capsule.
	if (EscortSlot == DraftAnimalSlot && (NavData->GetConfig().AgentRadius < Radius || NavData->GetConfig().AgentHeight < HalfHeight * 2.f))
	{
		return nullptr;
	}

	if (!Nav->ProjectPointToNavigation(GroundLocation, Point, FVector(200, 200, 400), NavData))
	{
		return nullptr;
	}

	const FVector Spawn = Point.Location + FVector(0, 0, HalfHeight);
	AACFCharacter* const Member = Cast<AACFCharacter>(Coordinator->SpawnConfiguredPresentationActor(*Site, Class, Spawn));
	AACFAIController* const AI = Member != nullptr ? Cast<AACFAIController>(Member->GetController()) : nullptr;
	if (Member == nullptr || AI == nullptr || AI->GetOwner() != Site)
	{
		RetireMember(Member);
		return nullptr;
	}

	if (EscortSlot == DraftAnimalSlot)
	{
		// It belongs to the crew: a wild one would follow its nose to the player and drag the cart along.
		if (APDDinosaurBase* const Creature = Cast<APDDinosaurBase>(Member))
		{
			Creature->bDomestic = true;
		}

		if (IsValid(Courier))
		{
			IACFEntityInterface::Execute_AssignTeamToEntity(Member, IACFEntityInterface::Execute_GetEntityCombatTeam(Courier));
		}

		if (UCrowdFollowingComponent* Following = Cast<UCrowdFollowingComponent>(AI->GetPathFollowingComponent()))
		{
			// DetourCrowd owns a single navmesh. Use normal path following on
			// Korro's larger-agent mesh, but let the humanoid crowd walk around it.
			Following->SetCrowdSimulationState(ECrowdSimulationState::ObstacleOnly);
		}
	}

	// Start in travel direction, or the whole column turns round on the spot first.
	const FRotator Facing = PangeaMiningConvoyFormation::GetTravelRotation(GetTransport()->GetShipment());
	Member->SetActorRotation(Facing);
	AI->SetControlRotation(Facing);
	Member->SetReplicates(true);
	Member->SetReplicateMovement(true);
	Member->Tags.AddUnique(TEXT("Pangea.Mining.Convoy"));

	// A physical convoy can move beyond the player's invoker. This component is
	// owned by this transient pawn and cannot unregister another actor's invoker.
	UNavigationInvokerComponent* const Invoker = NewObject<UNavigationInvokerComponent>(Member, NAME_None, RF_Transient);
	Member->AddInstanceComponent(Invoker);
	Invoker->SetGenerationRadii(4000.f, 4500.f);
	Invoker->RegisterComponent();
	if (!Invoker->IsActive())
	{
		Invoker->Activate();
	}

	// Deliberately not Mining.Site/Mining.Courier: station population cleanup must
	// not retire a manifest's actors when the camp loses relevance or upgrades.
	UPangeaMiningTransportJobComponent* const Job = NewObject<UPangeaMiningTransportJobComponent>(AI, NAME_None, RF_Transient);
	AI->AddInstanceComponent(Job);
	Job->RegisterComponent();
	if (!Job->Configure(this, Member, EscortSlot))
	{
		RetireMember(Member);
		return nullptr;
	}

	return Member;
}

bool UPangeaMiningConvoyComponent::Materialize()
{
	UPangeaMiningTransportComponent* const Transport = GetTransport();
	if (Transport == nullptr || !Transport->HasActiveShipment() || Transport->IsAwaitingRestore())
	{
		return false;
	}

	const FPangeaMiningShipment Trip = Transport->GetShipment();
	const FRotator Facing = PangeaMiningConvoyFormation::GetTravelRotation(Trip);
	const bool bHasDraft = !Trip.DraftAnimalClass.IsNull();
	const bool bHasCart = !Trip.ChariotClass.IsNull();
	const double DraftGap = GetDefault<UPangeaMiningSettings>()->DraftGap;
	const double CartDistance = bHasDraft ? DraftGap - DraftCartRelativeTransform.GetLocation().X : -CartRelativeTransform.GetLocation().X;
	ManifestId = Trip.Id;
	Courier = SpawnMember(Trip.CourierClass.LoadSynchronous(), Trip.Position, INDEX_NONE);
	if (Courier == nullptr || !Transport->BindPhysicalCourier(Courier, Trip.Id))
	{
		BlockedReason = TEXT("Courier/configuration/navigation could not materialize; cargo retained");
		ClearPhysicalConvoy();

		return false;
	}

	if (bHasDraft)
	{
		// The handler leads on foot. Korro keeps its own animation instance and
		// ACF navigation; it is never moved by attaching it to the human courier.
		UClass* const DraftClass = Trip.DraftAnimalClass.LoadSynchronous();
		DraftAnimal = SpawnMember(DraftClass, Trip.Position + Facing.RotateVector(FVector(-DraftGap, 0., 0.)), DraftAnimalSlot);
		if (DraftAnimal == nullptr)
		{
			// No room in the column: start beside the handler instead of holding back the shipment.
			DraftAnimal = SpawnMember(DraftClass, Trip.Position + Facing.RotateVector(FVector(-200., 160., 0.)), DraftAnimalSlot);
		}

		if (DraftAnimal == nullptr)
		{
			BlockedReason = TEXT("Configured draft animal could not navigate/materialize; cargo retained");
			ClearPhysicalConvoy();

			return false;
		}

		DraftAnimal->OnDeath.AddUniqueDynamic(this, &ThisClass::HandleDraftAnimalDeath);
	}

	Escorts.SetNum(Trip.EscortCount);

	for (int32 Slot = 0; Slot < Trip.EscortCount; ++Slot)
	{
		if (Trip.LostEscortSlots.Contains(Slot))
		{
			continue;
		}

		UClass* const EscortClass = Trip.EscortClass.LoadSynchronous();
		const FVector Place = PangeaMiningConvoyFormation::GetEscortPlace(Slot, bHasCart) - FVector(bHasCart ? CartDistance : 0., 0., 0.);
		Escorts[Slot] = SpawnMember(EscortClass, Trip.Position + Facing.RotateVector(Place), Slot);
		if (Escorts[Slot] == nullptr)
		{
			// No room beside the cart: start close to the handler instead of holding back the shipment.
			Escorts[Slot] = SpawnMember(EscortClass, Trip.Position + Facing.RotateVector(FVector(-180. - (Slot / 2) * 100., Slot % 2 ? 150. : -150., 0.)), Slot);
		}

		if (Escorts[Slot] == nullptr)
		{
			BlockedReason = TEXT("Configured escort could not materialize; whole convoy rolled back");
			ClearPhysicalConvoy();

			return false;
		}

		Escorts[Slot]->OnDeath.AddUniqueDynamic(this, &ThisClass::HandleEscortDeath);
	}

	if (bHasCart)
	{
		UClass* const CartClass = Trip.ChariotClass.LoadSynchronous();
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.ObjectFlags |= RF_Transient;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		// A cart is presentation only. Never create a second character/container here.
		if (CartClass != nullptr && !CartClass->IsChildOf(APawn::StaticClass()))
		{
			Cart = GetWorld()->SpawnActor<AActor>(CartClass, Courier->GetActorTransform(), Params);
		}

		if (Cart == nullptr || Cart->GetRootComponent() == nullptr)
		{
			BlockedReason = TEXT("Configured cart unavailable; convoy retained in escrow for retry");
			ClearPhysicalConvoy();

			return false;
		}

		TInlineComponentArray<UPrimitiveComponent*> Primitives(Cart);

		for (UPrimitiveComponent* Primitive : Primitives)
		{
			Primitive->SetMobility(EComponentMobility::Movable);
			Primitive->SetSimulatePhysics(false);
			Primitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}

		Cart->SetReplicates(true);
		Cart->SetReplicateMovement(true);
		AACFCharacter* const Puller = DraftAnimal != nullptr ? DraftAnimal.Get() : Courier.Get();
		const FTransform& Tow = DraftAnimal != nullptr ? DraftCartRelativeTransform : CartRelativeTransform;
		Cart->AttachToActor(Puller, FAttachmentTransformRules::KeepRelativeTransform);
		Cart->SetActorRelativeTransform(Tow);
		PangeaMiningConvoyComponentHelpers::TrailCart(*Cart, *Puller, Tow, 0.f);

		// The cart follows every frame, after the animal has moved.
		AddTickPrerequisiteComponent(Puller->GetCharacterMovement());
		SetComponentTickInterval(0.f);
	}

	// Each escort walks to its own marker instead of to the handler, which would lead it through the animal and the cart.
	AActor* const EscortAnchor = Cart != nullptr ? Cart.Get() : Courier.Get();
	const double AnchorHeight = Cart != nullptr && DraftAnimal != nullptr
		? DraftAnimal->GetSimpleCollisionHalfHeight() + DraftCartRelativeTransform.GetLocation().Z
		: Courier->GetSimpleCollisionHalfHeight() + (Cart != nullptr ? CartRelativeTransform.GetLocation().Z : 0.);

	for (int32 Slot = 0; Slot < Escorts.Num(); ++Slot)
	{
		if (Escorts[Slot] != nullptr)
		{
			PangeaMiningConvoyComponentHelpers::SpawnMarker(*EscortAnchor,
				PangeaMiningConvoyFormation::GetEscortMarkerTag(Slot),
				PangeaMiningConvoyFormation::GetEscortPlace(Slot, bHasCart) + FVector(PangeaMiningConvoyFormation::EscortLag, 0., -AnchorHeight));
		}
	}

	if (const double Side = PangeaMiningConvoyFormation::GetTurnSide(Trip); DraftAnimal != nullptr && Side != 0.)
	{
		PangeaMiningConvoyComponentHelpers::SpawnMarker(*DraftAnimal,
			PangeaMiningConvoyFormation::TurnMarkerTag,
			PangeaMiningConvoyFormation::GetTurnPlace(Side) - FVector(0., 0., DraftAnimal->GetSimpleCollisionHalfHeight()));
	}

	BlockedReason.Reset();
	return true;
}

bool UPangeaMiningConvoyComponent::CanDematerialize() const
{
	const UPangeaMiningTransportComponent* const Transport = GetTransport();
	const double Radius = FMath::Max(double(Transport != nullptr ? Transport->MaterializationRadius : 2500.f) + 100.,
		FMath::IsFinite(DematerializationRadius) ? double(DematerializationRadius) : 3000.);
	TArray<AACFCharacter*> Members;

	if (IsValid(Courier))
	{
		Members.Add(Courier);
	}

	if (IsValid(DraftAnimal))
	{
		Members.Add(DraftAnimal);
	}

	for (AACFCharacter* Escort : Escorts)
	{
		if (IsValid(Escort))
		{
			Members.Add(Escort);
		}
	}

	for (const AACFCharacter* Member : Members)
	{
		const AACFAIController* const AI = Cast<AACFAIController>(Member->GetController());

		// Do not erase visible fights or external commands by changing fidelity.
		if (Member->IsAlive() && (AI == nullptr || AI->IsInBattle() || AI->IsExecutingCommand()))
		{
			return false;
		}

		for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			const APawn* const Pawn = It->Get() != nullptr ? It->Get()->GetPawn() : nullptr;
			if (IsValid(Pawn) && FVector::DistSquared(Pawn->GetActorLocation(), Member->GetActorLocation()) < Radius * Radius)
			{
				return false;
			}
		}
	}

	return true;
}

void UPangeaMiningConvoyComponent::RetireMember(AACFCharacter* Member)
{
	if (!IsValid(Member))
	{
		return;
	}

	Member->OnDeath.RemoveDynamic(this, &ThisClass::HandleEscortDeath);
	Member->OnDeath.RemoveDynamic(this, &ThisClass::HandleDraftAnimalDeath);
	AController* const Controller = Member->GetController();
	const bool bOwnsController = IsValid(Controller) && Controller->GetOwner() == GetOwner();
	if (bOwnsController)
	{
		if (UPangeaMiningTransportJobComponent* Job = Controller->FindComponentByClass<UPangeaMiningTransportJobComponent>())
		{
			Job->ReleaseAssignment();
		}

		Controller->UnPossess();
	}

	PangeaMiningPrivate::RetirePresentationActor(Member);

	if (bOwnsController)
	{
		Controller->Destroy();
	}
}

void UPangeaMiningConvoyComponent::ClearPhysicalConvoy()
{
	if (GetOwner() == nullptr || !GetOwner()->HasAuthority() || bClearing)
	{
		return;
	}

	if (Courier == nullptr && DraftAnimal == nullptr && Escorts.IsEmpty() && Cart == nullptr)
	{
		ManifestId.Invalidate();
		return;
	}

	TGuardValue<bool> Guard(bClearing, true);

	if (UPangeaMiningTransportComponent* Transport = GetTransport())
	{
		Transport->UnbindPhysicalCourier(Courier);
	}

	PangeaMiningConvoyComponentHelpers::DestroyMarkers(Courier);
	PangeaMiningConvoyComponentHelpers::DestroyMarkers(DraftAnimal);
	PangeaMiningConvoyComponentHelpers::DestroyMarkers(Cart);

	if (IsValid(Cart))
	{
		Cart->Destroy();
	}

	Cart = nullptr;
	SetComponentTickInterval(GetDefault<ThisClass>()->PrimaryComponentTick.TickInterval);

	for (AACFCharacter* Escort : Escorts)
	{
		RetireMember(Escort);
	}

	Escorts.Reset();
	RetireMember(DraftAnimal);
	DraftAnimal = nullptr;
	RetireMember(Courier);
	Courier = nullptr;
	ManifestId.Invalidate();
}

void UPangeaMiningConvoyComponent::HandleEscortDeath(AACFCharacter* Escort)
{
	if (bClearing)
	{
		return;
	}

	const int32 Slot = Escorts.IndexOfByKey(Escort);
	if (UPangeaMiningTransportComponent* Transport = GetTransport(); Transport != nullptr && Slot != INDEX_NONE)
	{
		Transport->RecordEscortLoss(ManifestId, Slot);
	}

	// Retain the corpse until convoy retirement; never respawn this manifest's lost slot.
}

void UPangeaMiningConvoyComponent::HandleDraftAnimalDeath(AACFCharacter* Animal)
{
	if (bClearing || Animal != DraftAnimal || !IsValid(Animal) || Animal->IsAlive())
	{
		return;
	}

	if (UPangeaMiningTransportComponent* Transport = GetTransport(); Transport != nullptr && ManifestId == Transport->GetShipment().Id)
	{
		Transport->HandleCourierDeath(Courier); // Same deferred, exactly-once cargo loss contract.
	}
}

void UPangeaMiningConvoyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);

	if (GetOwner() == nullptr || !GetOwner()->HasAuthority() || bClearing)
	{
		return;
	}

	UPangeaMiningTransportComponent* const Transport = GetTransport();
	if (const ACharacter* const Puller = IsValid(Cart) ? Cast<ACharacter>(Cart->GetAttachParentActor()) : nullptr; Puller != nullptr)
	{
		PangeaMiningConvoyComponentHelpers::TrailCart(*Cart, *Puller, Puller == DraftAnimal ? DraftCartRelativeTransform : CartRelativeTransform, DeltaTime);

		for (int32 Slot = 0; Slot < Escorts.Num(); ++Slot)
		{
			if (Transport != nullptr && IsValid(Escorts[Slot]) && Escorts[Slot]->IsAlive())
			{
				PangeaMiningConvoyComponentHelpers::GuideEscortRoundCart(*Cart, *Escorts[Slot], Slot, Transport->GetShipment());
			}
		}
	}

	if (Transport == nullptr || Transport->IsAwaitingRestore())
	{
		return;
	}

	if (!Transport->IsHybridEnabled() || !Transport->HasActiveShipment())
	{
		ClearPhysicalConvoy();

		if (IsValid(NavigationInvoker))
		{
			NavigationInvoker->Deactivate();
			NavigationInvoker->DestroyComponent();
		}

		NavigationInvoker = nullptr;
		return;
	}

	if (Transport->ShouldMaterializeCourier() && !IsValid(NavigationInvoker))
	{
		NavigationInvoker = NewObject<UNavigationInvokerComponent>(GetOwner(), NAME_None, RF_Transient);
		GetOwner()->AddInstanceComponent(NavigationInvoker);
		NavigationInvoker->SetGenerationRadii(4000.f, 4500.f);
		NavigationInvoker->RegisterComponent();
		if (!NavigationInvoker->IsActive())
		{
			NavigationInvoker->Activate();
		}
	}

	if (Courier != nullptr && (!IsValid(Courier) || ManifestId != Transport->GetShipment().Id || Transport->GetPhysicalCourier() != Courier))
	{
		ClearPhysicalConvoy();
	}

	if (IsValid(Courier))
	{
		// The ledger may be deferring a death raised by an inventory delegate until
		// its transaction finishes. Do not turn that dead courier into virtual travel.
		if (!Courier->IsAlive())
		{
			return;
		}

		// Unexpected destruction is not a legitimate visibility transition. Do not
		// erase the cart or silently deliver without its configured draft animal.
		if (!Transport->GetShipment().DraftAnimalClass.IsNull() && !IsValid(DraftAnimal))
		{
			BlockedReason = TEXT("Draft animal disappeared; shipment paused for recovery");
			return;
		}

		if (IsValid(DraftAnimal) && !DraftAnimal->IsAlive())
		{
			return;
		}

		if (CanDematerialize())
		{
			ClearPhysicalConvoy();
		}

		return;
	}

	if (GetWorld()->GetTimeSeconds() < RetryAt || !Transport->ShouldMaterializeCourier())
	{
		return;
	}

	if (!Materialize())
	{
		RetryAt = GetWorld()->GetTimeSeconds() + 3.;
	}
}

void UPangeaMiningConvoyComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearPhysicalConvoy();

	if (IsValid(NavigationInvoker))
	{
		NavigationInvoker->Deactivate();
		NavigationInvoker->DestroyComponent();
	}

	NavigationInvoker = nullptr;
	Super::EndPlay(Reason);
}
