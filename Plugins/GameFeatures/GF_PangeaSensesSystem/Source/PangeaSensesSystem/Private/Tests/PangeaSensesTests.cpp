#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/SkeletalMesh.h"
#include "Logic/PangeaSenseMath.h"
#include "Settings/PangeaSensesSettings.h"

namespace PangeaSensesTests
{
	const EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	void Sense(FPangeaBelief& Belief, const EPangeaSense Sense, const float Confidence)
	{
		Belief.SenseConfidence[static_cast<int32>(Sense)] = Confidence;
		Belief.SecondsSinceSense[static_cast<int32>(Sense)] = 0.0f;
	}
} // namespace PangeaSensesTests

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPangeaSensesSightTest, "Pangea.Senses.Sight", PangeaSensesTests::Flags)
bool FPangeaSensesSightTest::RunTest(const FString& Parameters)
{
	const auto Rate = [](const TFunctionRef<void(FPangeaSightInput&)> Change)
	{
		FPangeaSightInput Input;
		Input.Distance = 1200.0f;
		Change(Input);
		return PangeaSenseMath::GetSightRate(Input);
	};

	const float Standing = Rate([](FPangeaSightInput&) {});
	TestTrue(TEXT("A standing person in plain view is noticed"), Standing > 0.0f);
	TestTrue(TEXT("Closer is faster"), Rate([](FPangeaSightInput& Input) { Input.Distance = 300.0f; }) > Standing);
	TestTrue(TEXT("Running is faster"), Rate([](FPangeaSightInput& Input) { Input.Speed = 600.0f; }) > Standing);
	const float Expected = Rate([](FPangeaSightInput& Input) { Input.bExpected = true; });
	TestTrue(TEXT("Somebody it has smelled or heard is recognized much faster"), Expected > 1.5f * Standing);
	TestEqual(TEXT("Expecting somebody does not see through walls"),
		Rate([](FPangeaSightInput& Input)
		{
			Input.bExpected = true;
			Input.VisibleShare = 0.0f;
		}),
		0.0f);
	TestTrue(TEXT("Darkness helps"), Rate([](FPangeaSightInput& Input) { Input.Light = 0.3f; }) < Standing);
	TestTrue(TEXT("The corner of the eye is slower"), Rate([](FPangeaSightInput& Input) { Input.Angle = 80.0f; }) < Standing);
	const float HeadOnly = Rate([](FPangeaSightInput& Input) { Input.VisibleShare = 0.2f; });
	TestTrue(TEXT("Cover helps, but a visible head is found in the end"), HeadOnly > 0.0f && HeadOnly < Standing);
	const float Crouched = Rate([](FPangeaSightInput& Input) { Input.bCrouched = true; });
	TestTrue(TEXT("Crouching helps"), Crouched > 0.0f && Crouched < Standing);
	TestEqual(TEXT("Lying down hides at this distance"), Rate([](FPangeaSightInput& Input) { Input.bProne = true; }), 0.0f);
	TestEqual(TEXT("Nobody sees through walls"), Rate([](FPangeaSightInput& Input) { Input.VisibleShare = 0.0f; }), 0.0f);
	TestEqual(TEXT("Nobody sees behind their back"), Rate([](FPangeaSightInput& Input) { Input.Angle = 170.0f; }), 0.0f);
	TestEqual(TEXT("Nobody sees beyond their sight"), Rate([](FPangeaSightInput& Input) { Input.Distance = 3000.0f; }), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPangeaSensesNoseAndEarsTest, "Pangea.Senses.HearingAndSmell", PangeaSensesTests::Flags)
bool FPangeaSensesNoseAndEarsTest::RunTest(const FString& Parameters)
{
	using namespace PangeaSenseMath;
	TestTrue(TEXT("Running is louder than walking"), GetStepNoise(600.0f, false, false) > GetStepNoise(200.0f, false, false));
	TestTrue(TEXT("Sneaking is quieter than walking"), GetStepNoise(200.0f, true, false) < GetStepNoise(200.0f, false, false));
	TestEqual(TEXT("Standing still is silent"), GetStepNoise(0.0f, false, false), 0.0f);
	TestEqual(TEXT("Crawling is silent"), GetStepNoise(100.0f, true, true), 0.0f);
	TestEqual(TEXT("Too far to hear"), GetHearingRate(900.0f, 800.0f), 0.0f);
	TestEqual(TEXT("No noise, no division by zero"), GetHearingRate(0.0f, 0.0f), 0.0f);

	const float Fresh = GetPuffStrength(1.0f, 1.0f);
	TestTrue(TEXT("Scent thins out"), GetPuffStrength(1.0f, 10.0f) < Fresh);
	TestEqual(TEXT("Old scent is gone"), GetPuffStrength(1.0f, GetDefault<UPangeaSensesSettings>()->ScentSeconds + 1.0f), 0.0f);
	TestTrue(TEXT("A puff grows"), GetPuffRadius(10.0f) > GetPuffRadius(0.0f));
	TestTrue(TEXT("The middle smells strongest"), GetScentInPuff(1.0f, 300.0f, 0.0f) > GetScentInPuff(1.0f, 300.0f, 200.0f));
	TestEqual(TEXT("Outside there is nothing, so upwind is safe"), GetScentInPuff(1.0f, 300.0f, 301.0f), 0.0f);
	TestTrue(TEXT("A good nose is faster"), GetSmellRate(0.3f, 2.0f) > GetSmellRate(0.3f, 1.0f));
	TestEqual(TEXT("No nose"), GetSmellRate(1.0f, 0.0f), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPangeaSensesFoliageWindTest, "Pangea.Senses.FoliageWind", PangeaSensesTests::Flags)
bool FPangeaSensesFoliageWindTest::RunTest(const FString& Parameters)
{
	using namespace PangeaSenseMath;
	const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
	const FLinearColor Calm = GetFoliageWind(FVector::ZeroVector, FVector::ZeroVector);
	TestTrue(TEXT("Without wind nothing bends"), Calm.R == 0.0f && Calm.G == 0.0f);

	const FLinearColor Breeze = GetFoliageWind(FVector(0.0, -Settings->BreezeSpeed, 0.0), FVector::ZeroVector);
	TestTrue(TEXT("Plants bend to where the wind blows"), Breeze.R == 0.0f && Breeze.G < 0.0f);
	const FLinearColor Storm = GetFoliageWind(FVector(0.0, -Settings->FastestWind * 2.0, 0.0), FVector::ZeroVector);
	TestTrue(TEXT("Stronger wind bends more"), Storm.G < Breeze.G);
	TestEqual(TEXT("The bend has a limit"), Storm.G, -1.0f);

	const FVector Path(0.25 * Settings->GustSize, -0.25 * Settings->GustSize, 0.0);
	const FLinearColor Gusts = GetFoliageWind(FVector::ZeroVector, Path);
	TestEqual(TEXT("Gusts travel as far as the scent"), Gusts.B, 0.25f);
	TestEqual(TEXT("Gusts wrap when the wind blows back"), Gusts.A, 0.75f);
	TestTrue(TEXT("The pattern repeats after its own size"), GetFoliageWind(FVector::ZeroVector, Path + FVector(3.0 * Settings->GustSize, 0.0, 0.0)).Equals(Gusts, 0.001f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPangeaSensesBeliefTest, "Pangea.Senses.Beliefs", PangeaSensesTests::Flags)
bool FPangeaSensesBeliefTest::RunTest(const FString& Parameters)
{
	using namespace PangeaSenseMath;
	using enum EPangeaBeliefState;
	const FPangeaThresholds Limits;

	FPangeaBelief InView;
	TestTrue(TEXT("A belief without any sign is dropped"), InView.IsEmpty());
	InView.SecondsInView = 0.1f;
	TestFalse(TEXT("Someone in view is kept until the creature recognizes them"), InView.IsEmpty());
	for (const EPangeaSense Sense : { EPangeaSense::Hearing, EPangeaSense::Told, EPangeaSense::Pain })
	{
		FPangeaBelief Fresh;
		PangeaSensesTests::Sense(Fresh, Sense, 0.5f);
		TestFalse(TEXT("A sign that arrived between two steps is kept"), Fresh.IsEmpty());
	}

	FPangeaBelief Belief;
	TestFalse(TEXT("A new belief rests on nothing"), Belief.IsSensed());
	PangeaSensesTests::Sense(Belief, EPangeaSense::Hearing, GetSenseLimit(EPangeaSense::Hearing));
	PangeaSensesTests::Sense(Belief, EPangeaSense::Smell, GetSenseLimit(EPangeaSense::Smell));
	PangeaSensesTests::Sense(Belief, EPangeaSense::Vibration, GetSenseLimit(EPangeaSense::Vibration));
	TestTrue(TEXT("Senses that agree add up"), Fuse(Belief) > GetSenseLimit(EPangeaSense::Hearing));
	TestTrue(TEXT("Without eyes or touch nobody is found for sure"), Fuse(Belief) < Limits.Track);

	TestEqual(TEXT("A faint sign"), GetNextState(Unaware, 0.3f, true, Limits), Suspected);
	TestEqual(TEXT("A clear sign"), GetNextState(Suspected, 0.6f, true, Limits), Detected);
	TestEqual(TEXT("Certainty"), GetNextState(Detected, 1.0f, true, Limits), Tracked);
	TestEqual(TEXT("Certainty stays while something is sensed"), GetNextState(Tracked, 0.6f, true, Limits), Tracked);
	TestEqual(TEXT("Broken contact"), GetNextState(Tracked, 1.0f, false, Limits), Lost);
	TestEqual(TEXT("A faint sign does not end the search"), GetNextState(Lost, 0.3f, true, Limits), Lost);
	TestEqual(TEXT("The search ends"), GetNextState(Lost, 0.0f, false, Limits), Remembered);
	TestEqual(TEXT("A suspicion fades"), GetNextState(Suspected, 0.1f, false, Limits), Unaware);
	TestEqual(TEXT("Found again"), GetNextState(Remembered, 1.0f, true, Limits), Tracked);

	FPangeaBelief Scent;
	Scent.StrongestSense = EPangeaSense::Smell;
	Scent.Target = GetMutableDefault<AActor>();
	PangeaSensesTests::Sense(Scent, EPangeaSense::Smell, GetSenseLimit(EPangeaSense::Smell));
	for (const EPangeaBeliefState State : { Suspected, Detected })
	{
		Scent.State = State;
		TestTrue(TEXT("A faint sound on top of a scent changes nothing"), Scent.IsOnlySmelled());
		TestTrue(TEXT("A scent keeps a suspicion alive"), Scent.HasContact());
	}

	for (const EPangeaBeliefState State : { Tracked, Lost })
	{
		Scent.State = State;
		TestFalse(TEXT("A scent that is left in the air is no contact"), Scent.HasContact());
	}

	PangeaSensesTests::Sense(Scent, EPangeaSense::Hearing, 0.3f);
	TestTrue(TEXT("A sound is"), Scent.HasContact());

	// The creature lost a target it had seen clearly; then a companion calls and something rustles.
	FPangeaBelief Gone;
	Gone.SenseConfidence[static_cast<int32>(EPangeaSense::Sight)] = GetLostConfidence(1.0f, Limits);
	TestTrue(TEXT("It keeps searching"), Fuse(Gone) >= Limits.Suspect);
	PangeaSensesTests::Sense(Gone, EPangeaSense::Told, 0.8f);
	PangeaSensesTests::Sense(Gone, EPangeaSense::Hearing, 0.3f);
	PangeaSensesTests::Sense(Gone, EPangeaSense::Smell, 0.4f);
	TestNotEqual(TEXT("Hearsay does not find anybody"), GetNextState(Lost, Fuse(Gone), true, Limits), Tracked);

	// The nose has warned it: now the eyes only have to confirm.
	FPangeaBelief Warned;
	Warned.Target = GetMutableDefault<AActor>();
	Warned.State = Suspected;
	Warned.StrongestSense = EPangeaSense::Smell;
	TestFalse(TEXT("Nothing has warned it yet"), Warned.IsExpected(Limits.Suspect));
	PangeaSensesTests::Sense(Warned, EPangeaSense::Smell, 0.4f);
	TestTrue(TEXT("A scent warns it"), Warned.IsExpected(Limits.Suspect));
	PangeaSensesTests::Sense(Warned, EPangeaSense::Hearing, 0.3f);
	TestTrue(TEXT("A sound does not show who smells"), Warned.IsOnlySmelled());
	PangeaSensesTests::Sense(Warned, EPangeaSense::Sight, 0.1f);
	TestFalse(TEXT("The first glimpse does"), Warned.IsOnlySmelled());

	FPangeaBelief Heard;
	PangeaSensesTests::Sense(Heard, EPangeaSense::Smell, 0.45f);
	TestEqual(TEXT("A scent is no sound"), Heard.GetHeardUnseen(), 0.0f);
	PangeaSensesTests::Sense(Heard, EPangeaSense::Hearing, 0.3f);
	TestEqual(TEXT("Steps are heard through a stronger scent"), Heard.GetHeardUnseen(), 0.3f);
	PangeaSensesTests::Sense(Heard, EPangeaSense::Sight, 0.1f);
	TestEqual(TEXT("Whoever is in view is seen, not heard"), Heard.GetHeardUnseen(), 0.0f);

	FPangeaBelief Seen;
	Seen.State = Suspected;
	PangeaSensesTests::Sense(Seen, EPangeaSense::Sight, 0.4f);
	TestFalse(TEXT("The eyes do not warn themselves"), Seen.IsExpected(Limits.Suspect));
	Seen.State = Lost;
	TestTrue(TEXT("Whoever got away is expected"), Seen.IsExpected(Limits.Suspect));

	TestTrue(TEXT("A calm creature looks up at somebody new"), IsWorthAGlance(0.0f, 2000.0f));
	TestFalse(TEXT("It does not stare"), IsWorthAGlance(2000.0f, 1500.0f));
	TestTrue(TEXT("It looks again when they come much closer"), IsWorthAGlance(2000.0f, 900.0f));

	const float Timid = 800.0f;
	TestEqual(TEXT("Far away nobody scares it"), GetUneaseRate(Timid, Timid, 1.0f), 0.0f);
	TestTrue(TEXT("Strong nerves buy time"), GetUneaseRate(400.0f, Timid, 4.0f) < GetUneaseRate(400.0f, Timid, 1.0f));
	TestEqual(TEXT("Right in front of it the nerve goes faster"), GetUneaseRate(0.0f, Timid, GetDefault<UPangeaSensesSettings>()->UneaseUpClose), 1.0f);

	Belief.Relation = EPangeaRelation::Enemy;
	Belief.Confidence = 1.0f;
	const float Calm = GetThreat(Belief, 0.0f, 0.0f);
	TestTrue(TEXT("Whoever hurt it is more dangerous"), GetThreat(Belief, 0.5f, 0.0f) > Calm);
	TestTrue(TEXT("So is whoever comes running"), GetThreat(Belief, 0.0f, 600.0f) > Calm);
	Belief.Relation = EPangeaRelation::Friend;
	TestEqual(TEXT("Friends are no threat"), GetThreat(Belief, 1.0f, 600.0f), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPangeaSensesHeadTest, "Pangea.Senses.Head", PangeaSensesTests::Flags)
bool FPangeaSensesHeadTest::RunTest(const FString& Parameters)
{
	const TPair<const TCHAR*, const TCHAR*> Heads[] = {
		{ TEXT("/Game/Entities/Creatures/Mount/Cerato/SK_Creat_Ceratosaurus_M_AA"), TEXT("Head") },
		{ TEXT("/Game/Entities/Creatures/Companion/Doro/SK_Creat_Doro_M_AA"), TEXT("Head") },
		{ TEXT("/Game/Entities/Creatures/Mount/Korro/SK_Creat_Korro_M_AA"), TEXT("Head") },
		{ TEXT("/Game/Entities/Creatures/Familiar/Meddylos/SK_Creat_Meddylos_M_AA"), TEXT("Head") },
		{ TEXT("/Game/Entities/Creatures/Familiar/Taco/SK_Creat_Psittacosaurus_M_AA"), TEXT("M_Head_Joint_01_FS_jnt") },
		{ TEXT("/Game/Entities/Creatures/Mount/Triceratops/SK_Creat_Triceratops_Prorsus_M_AA"), TEXT("Head_M") },
	};
	for (const TPair<const TCHAR*, const TCHAR*>& Head : Heads)
	{
		const USkeletalMesh* const Mesh = LoadObject<USkeletalMesh>(nullptr, Head.Key);
		if (TestNotNull(Head.Key, Mesh))
		{
			const int32 Bone = PangeaSenseMath::FindHeadBone(Mesh->GetRefSkeleton());
			TestEqual(Head.Key, Bone != INDEX_NONE ? Mesh->GetRefSkeleton().GetBoneName(Bone) : NAME_None, FName(Head.Value));

			// A head without a neck would turn like an owl.
			const TArray<int32> Neck = PangeaSenseMath::FindNeck(Mesh->GetRefSkeleton());
			TestTrue(Head.Key, Neck.Num() >= 3 && Neck.Last() == Bone);
		}
	}

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPangeaSensesLookTest, "Pangea.Senses.Look", PangeaSensesTests::Flags)
bool FPangeaSensesLookTest::RunTest(const FString& Parameters)
{
	using namespace PangeaSenseMath;
	const UPangeaSensesSettings* const Settings = GetDefault<UPangeaSensesSettings>();
	const float Closest = 50.0f;
	FRotator Look;
	TestTrue(TEXT("Looks ahead"), GetLook(FVector(500.0, 0.0, 0.0), Closest, Look) && Look.IsNearlyZero());
	TestTrue(TEXT("Looks to the side"), GetLook(FVector(0.0, 500.0, 0.0), Closest, Look));
	TestEqual(TEXT("Not farther than the neck allows"), static_cast<float>(Look.Yaw), Settings->MaxHeadTurn);
	TestFalse(TEXT("Not at somebody behind"), GetLook(FVector(-500.0, 50.0, 0.0), Closest, Look));
	TestFalse(TEXT("Not at its own feet"), GetLook(FVector(10.0, 10.0, -200.0), Closest, Look));

	const FRotator Aim(10.0, 40.0, 0.0);
	const int32 Bones = 3;
	const auto Turn = [&Aim](const FVector& Facing, const float Weight)
	{
		const FQuat Step = GetNeckStep(Facing, Aim, Weight, Bones);
		return (Step * Step * Step).RotateVector(Facing);
	};

	const FVector Aside = FRotator(-20.0, -30.0, 0.0).Vector();
	TestTrue(TEXT("The steps add up to the look"), Turn(Aside, 1.0f).Equals(Aim.Vector(), UE_KINDA_SMALL_NUMBER));
	TestTrue(TEXT("Without weight the animation stays"), Turn(Aside, 0.0f).Equals(Aside, UE_KINDA_SMALL_NUMBER));

	const FVector Grazing = Turn(FRotator(-89.0, 170.0, 0.0).Vector(), 1.0f);
	TestTrue(TEXT("A hanging head comes up to the front"), Grazing.X > 0.5 && Grazing.Y > 0.0);
	return true;
}

#endif
