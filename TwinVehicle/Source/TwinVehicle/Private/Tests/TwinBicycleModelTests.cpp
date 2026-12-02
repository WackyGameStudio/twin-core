#include "Misc/AutomationTest.h"
#include "TwinBicycleModel.h"
#include "TwinJson.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FTwinVehicleState Run(FTwinVehicleState State, const FTwinVehicleCommand& Command, const FTwinBicycleParams& Params, int32 Steps)
	{
		const double Dt = 1.0 / Params.StepHz;
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			State = TwinBicycle::Step(State, Command, Params, Dt);
		}
		return State;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinBicycleStraightTest, "TwinCore.TwinVehicle.Bicycle.StraightLineWithAccelerationLimit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinBicycleStraightTest::RunTest(const FString& Parameters)
{
	FTwinBicycleParams Params;
	Params.MaxAccel = 2.0;
	Params.MaxSpeed = 2.0;
	FTwinVehicleCommand Command;
	Command.Speed = 1.0;

	// 0.5 s ramp at 2 m/s^2 to 1 m/s (0.25 m), then 0.5 s cruise (0.5 m): 0.75 m after 1 s.
	const FTwinVehicleState State = Run(FTwinVehicleState(), Command, Params, 200);
	TestEqual(TEXT("speed reaches the target"), State.Speed, 1.0, 1e-9);
	TestEqual(TEXT("distance follows the ramp"), State.X, 0.75, 1e-6);
	TestEqual(TEXT("no sideways drift"), State.Y, 0.0, 1e-12);
	TestEqual(TEXT("heading unchanged"), State.Yaw, 0.0, 1e-12);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinBicycleCircleTest, "TwinCore.TwinVehicle.Bicycle.ConstantSteeringClosesCircle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinBicycleCircleTest::RunTest(const FString& Parameters)
{
	FTwinBicycleParams Params;
	Params.StepHz = 200.0;
	const double Steer = FMath::DegreesToRadians(20.0);
	const double Radius = TwinBicycle::TurnRadius(Params.Wheelbase, Steer);
	TestEqual(TEXT("radius = L / tan(steer)"), Radius, Params.Wheelbase / FMath::Tan(Steer), 1e-12);

	// Already turning at a steady 0.5 m/s: one lap takes 2 pi R / v.
	FTwinVehicleState Start;
	Start.Speed = 0.5;
	Start.SteerAngle = Steer;
	FTwinVehicleCommand Command;
	Command.Speed = 0.5;
	Command.SteerAngle = Steer;
	const double LapTime = 2.0 * UE_DOUBLE_PI * Radius / 0.5;
	const int32 Steps = FMath::RoundToInt32(LapTime * Params.StepHz);
	const double Dt = LapTime / Steps;
	FTwinVehicleState State = Start;
	double MaxRadiusError = 0.0;
	for (int32 Index = 0; Index < Steps; ++Index)
	{
		State = TwinBicycle::Step(State, Command, Params, Dt);
		// left turn: the centre is at (0, R)
		MaxRadiusError = FMath::Max(MaxRadiusError, FMath::Abs(FMath::Sqrt(FMath::Square(State.X) + FMath::Square(State.Y - Radius)) - Radius));
	}
	TestTrue(TEXT("stays on the circle"), MaxRadiusError < 1e-9);
	TestEqual(TEXT("returns to x"), State.X, 0.0, 1e-9);
	TestEqual(TEXT("returns to y"), State.Y, 0.0, 1e-9);
	TestEqual(TEXT("returns to heading"), State.Yaw, 0.0, 1e-9);

	// Positive steering turns left (counter-clockwise): after a quarter lap y and yaw are positive.
	const FTwinVehicleState Quarter = Run(Start, Command, Params, Steps / 4);
	TestTrue(TEXT("left turn moves +y"), Quarter.Y > 0.0);
	TestTrue(TEXT("left turn increases yaw"), Quarter.Yaw > 0.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinBicycleLimitsTest, "TwinCore.TwinVehicle.Bicycle.LimitsAndDeterminism",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinBicycleLimitsTest::RunTest(const FString& Parameters)
{
	FTwinBicycleParams Params;
	const double Dt = 1.0 / Params.StepHz;

	FTwinVehicleCommand Hard;
	Hard.SteerAngle = 10.0;
	Hard.Speed = 100.0;
	const FTwinVehicleState One = TwinBicycle::Step(FTwinVehicleState(), Hard, Params, Dt);
	TestEqual(TEXT("steering rate limit"), One.SteerAngle, FMath::DegreesToRadians(Params.MaxSteerRateDegPerSec) * Dt, 1e-12);
	TestEqual(TEXT("acceleration limit"), One.Speed, Params.MaxAccel * Dt, 1e-12);

	const FTwinVehicleState Saturated = Run(FTwinVehicleState(), Hard, Params, 2000);
	TestEqual(TEXT("steering clamp"), Saturated.SteerAngle, Params.MaxSteerRad(), 1e-12);
	TestEqual(TEXT("speed clamp"), Saturated.Speed, Params.MaxSpeed, 1e-12);

	FTwinVehicleCommand Reverse;
	Reverse.Speed = -100.0;
	const FTwinVehicleState Reversed = Run(Saturated, Reverse, Params, 2000);
	TestEqual(TEXT("reverse clamp"), Reversed.Speed, -Params.MaxReverseSpeed, 1e-12);

	FTwinVehicleCommand Stop;
	const FTwinVehicleState Braking = TwinBicycle::Step(Saturated, Stop, Params, Dt);
	TestEqual(TEXT("braking uses the deceleration limit"), Braking.Speed, Params.MaxSpeed - Params.MaxDecel * Dt, 1e-12);

	// Same inputs, same bits.
	FTwinVehicleCommand Wiggle;
	FTwinVehicleState A, B;
	for (int32 Index = 0; Index < 1000; ++Index)
	{
		Wiggle.SteerAngle = 0.4 * FMath::Sin(Index * 0.01);
		Wiggle.Speed = 1.0 + 0.5 * FMath::Cos(Index * 0.02);
		A = TwinBicycle::Step(A, Wiggle, Params, Dt);
		B = TwinBicycle::Step(B, Wiggle, Params, Dt);
	}
	TestTrue(TEXT("deterministic"), A.X == B.X && A.Y == B.Y && A.Yaw == B.Yaw && A.Speed == B.Speed && A.SteerAngle == B.SteerAngle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinBicycleConfigTest, "TwinCore.TwinVehicle.Bicycle.ReadsConfig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinBicycleConfigTest::RunTest(const FString& Parameters)
{
	FTwinJsonReader Reader(TEXT("vehicle.json"));
	const TSharedPtr<FJsonObject> Dynamics = Reader.ParseString(TEXT(R"({"model": "bicycle", "wheelbase": 0.3, "max_steer_deg": 25, "step_hz": 100})"));
	FTwinBicycleParams Params;
	Params.ReadJson(Reader, Dynamics, TEXT("$.dynamics"));
	TestFalse(TEXT("valid config"), Reader.HasErrors());
	TestEqual(TEXT("wheelbase"), Params.Wheelbase, 0.3);
	TestEqual(TEXT("steer limit"), Params.MaxSteerDeg, 25.0);
	TestEqual(TEXT("step rate"), Params.StepHz, 100.0);
	TestEqual(TEXT("unspecified keeps default"), Params.MaxDecel, FTwinBicycleParams().MaxDecel);

	FTwinJsonReader BadReader(TEXT("vehicle.json"));
	FTwinBicycleParams Bad;
	Bad.ReadJson(BadReader, BadReader.ParseString(TEXT(R"({"model": "diff_drive", "wheelbase": -1})")), TEXT("$.dynamics"));
	TestEqual(TEXT("both problems reported"), BadReader.GetErrors().Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinBicycleDynamicFrictionTest, "TwinCore.TwinVehicle.Bicycle.DynamicSlipAndFriction",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinBicycleDynamicFrictionTest::RunTest(const FString& Parameters)
{
	auto RunTurn = [](double Mu)
	{
		FTwinBicycleParams Params;
		Params.bUseDynamicModel = true;
		Params.RoadFrictionMu = Mu;
		Params.MaxSpeed = 2.0;
		const double Dt = 1.0 / Params.StepHz;

		FTwinVehicleState S;
		S.Speed = 1.5;
		FTwinVehicleCommand Cmd;
		Cmd.Speed = 1.5;
		Cmd.SteerAngle = FMath::DegreesToRadians(22.0);
		for (int32 i = 0; i < 160; ++i)
		{
			S = TwinBicycle::Step(S, Cmd, Params, Dt);
		}
		return S;
	};

	const FTwinVehicleState Dry = RunTurn(0.90);
	const FTwinVehicleState Ice = RunTurn(0.30);
	TestTrue(TEXT("dry finite & nonzero slip"), FMath::IsFinite(Dry.X) && FMath::IsFinite(Dry.Y) && FMath::Abs(Dry.SlipAngleRad) > 1e-4);
	TestTrue(TEXT("ice turns less yaw (understeer)"), FMath::Abs(Ice.Yaw) < FMath::Abs(Dry.Yaw) || Ice.Yaw < Dry.Yaw);

	// Deterministic dynamic step check
	const FTwinVehicleState DryB = RunTurn(0.90);
	TestTrue(TEXT("dynamic deterministic"), Dry.X == DryB.X && Dry.Y == DryB.Y && Dry.Yaw == DryB.Yaw && Dry.SlipAngleRad == DryB.SlipAngleRad);

	// Braking distance must increase when mu drops from 0.90 to 0.30
	auto BrakeDist = [](double Mu)
	{
		FTwinBicycleParams Params;
		Params.bUseDynamicModel = true;
		Params.RoadFrictionMu = Mu;
		Params.MaxDecel = 6.0;
		FTwinVehicleState S;
		S.Speed = 1.5;
		FTwinVehicleCommand Stop;
		const double Dt = 1.0 / Params.StepHz;
		for (int32 i = 0; i < 200; ++i)
		{
			S = TwinBicycle::Step(S, Stop, Params, Dt);
		}
		return S.X;
	};
	TestTrue(TEXT("slick braking distance longer than dry"), BrakeDist(0.30) > BrakeDist(0.90) + 0.10);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
