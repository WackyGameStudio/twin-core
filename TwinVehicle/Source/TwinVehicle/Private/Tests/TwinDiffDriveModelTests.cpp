#include "Misc/AutomationTest.h"
#include "TwinDiffDriveModel.h"
#include "TwinFrames.h"
#include "TwinJson.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FTwinDiffDriveState Run(FTwinDiffDriveState State, const FTwinDiffDriveCommand& Command, const FTwinDiffDriveParams& Params, double Seconds)
	{
		const double Dt = 1.0 / Params.StepHz;
		const int32 Steps = FMath::RoundToInt(Seconds / Dt);
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			State = TwinDiffDrive::Step(State, Command, Params, Dt);
		}
		return State;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinDiffDriveStraightTest, "TwinCore.TwinVehicle.DiffDrive.StraightWithAccelerationLimit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinDiffDriveStraightTest::RunTest(const FString& Parameters)
{
	FTwinDiffDriveParams Params; // 1.2 m/s, 0.6 m/s^2
	FTwinDiffDriveCommand Command;
	Command.Speed = 5.0; // clamped to MaxSpeed

	// 1 s at 0.6 m/s^2 from rest: v = 0.6, x = 0.3 (trapezoid integration is exact for constant acceleration).
	const FTwinDiffDriveState After1 = Run(FTwinDiffDriveState(), Command, Params, 1.0);
	TestNearlyEqual(TEXT("speed after 1 s"), After1.Speed, 0.6, 1e-9);
	TestNearlyEqual(TEXT("distance after 1 s"), After1.X, 0.3, 1e-9);
	TestNearlyEqual(TEXT("no lateral drift"), After1.Y, 0.0, 1e-12);

	const FTwinDiffDriveState After5 = Run(FTwinDiffDriveState(), Command, Params, 5.0);
	TestNearlyEqual(TEXT("speed clamped to the limit"), After5.Speed, Params.MaxSpeed, 1e-9);
	// 2 s ramp (1.2 m) + 3 s at 1.2 m/s (3.6 m)
	TestNearlyEqual(TEXT("distance after 5 s"), After5.X, 4.8, 1e-9);

	TestNearlyEqual(TEXT("stopping distance"), TwinDiffDrive::StoppingDistance(1.2, Params), 0.72, 1e-12);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinDiffDriveRotateTest, "TwinCore.TwinVehicle.DiffDrive.RotateInPlaceAndCircle",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinDiffDriveRotateTest::RunTest(const FString& Parameters)
{
	FTwinDiffDriveParams Params;
	FTwinDiffDriveState Start;
	Start.X = 2.0;
	Start.Y = -1.0;

	// Pure rotation: the reference point stays put.
	FTwinDiffDriveCommand Spin;
	Spin.YawRate = 10.0; // clamped to 90 deg/s
	const FTwinDiffDriveState Spun = Run(Start, Spin, Params, 1.5);
	TestNearlyEqual(TEXT("rotation keeps x"), Spun.X, Start.X, 1e-9);
	TestNearlyEqual(TEXT("rotation keeps y"), Spun.Y, Start.Y, 1e-9);
	TestNearlyEqual(TEXT("yaw rate clamped"), Spun.YawRate, Params.MaxYawRate(), 1e-9);
	// 0.5 s ramp to 90 deg/s (22.5 deg) + 1 s at 90 deg/s
	TestNearlyEqual(TEXT("yaw after spin"), FMath::RadiansToDegrees(Spun.Yaw), 112.5, 1e-6);

	// Constant speed and yaw rate close a circle of radius v / w (start already at steady state).
	FTwinDiffDriveState Moving = Start;
	Moving.Speed = 0.8;
	Moving.YawRate = 0.4;
	FTwinDiffDriveCommand Arc;
	Arc.Speed = 0.8;
	Arc.YawRate = 0.4;
	const double Period = 2.0 * UE_DOUBLE_PI / 0.4;
	const double Dt = 1.0 / Params.StepHz;
	FTwinDiffDriveState State = Moving;
	double MaxRadiusError = 0.0;
	const FVector2D Center(Start.X, Start.Y + 2.0); // radius 2 m to the left
	for (int32 Index = 0; Index < FMath::RoundToInt(Period / Dt); ++Index)
	{
		State = TwinDiffDrive::Step(State, Arc, Params, Dt);
		MaxRadiusError = FMath::Max(MaxRadiusError, FMath::Abs(FVector2D::Distance(FVector2D(State.X, State.Y), Center) - 2.0));
	}
	TestTrue(TEXT("stays on the circle"), MaxRadiusError < 1e-9);
	TestTrue(TEXT("returns near the start"), FVector2D(State.X - Start.X, State.Y - Start.Y).Size() < 0.02);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinDiffDriveDeterminismTest, "TwinCore.TwinVehicle.DiffDrive.DeterminismAndConfig",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinDiffDriveDeterminismTest::RunTest(const FString& Parameters)
{
	FTwinDiffDriveParams Params;
	auto Drive = [&Params]()
	{
		FTwinDiffDriveState State;
		const double Dt = 1.0 / Params.StepHz;
		for (int32 Index = 0; Index < 1000; ++Index)
		{
			FTwinDiffDriveCommand Command;
			Command.Speed = 1.0 + 0.3 * FMath::Sin(Index * 0.01);
			Command.YawRate = 0.6 * FMath::Cos(Index * 0.013);
			State = TwinDiffDrive::Step(State, Command, Params, Dt);
		}
		return State;
	};
	const FTwinDiffDriveState A = Drive();
	const FTwinDiffDriveState B = Drive();
	TestTrue(TEXT("bit-identical replay"), A.X == B.X && A.Y == B.Y && A.Yaw == B.Yaw && A.Speed == B.Speed && A.YawRate == B.YawRate);

	FTwinJsonReader Reader(TEXT("robot.json"));
	const TSharedPtr<FJsonObject> Root = Reader.ParseString(TEXT("{\"dynamics\": {\"model\": \"diff_drive\", \"max_speed\": 1.5, \"max_yaw_rate_deg_s\": 120, \"step_hz\": 100}}"));
	FTwinDiffDriveParams Read;
	Read.ReadJson(Reader, Reader.Object(Root, TEXT("dynamics"), TEXT("$")), TEXT("$.dynamics"));
	TestFalse(TEXT("config reads without errors"), Reader.HasErrors());
	TestNearlyEqual(TEXT("max_speed"), Read.MaxSpeed, 1.5, 1e-12);
	TestNearlyEqual(TEXT("yaw rate"), Read.MaxYawRateDegPerSec, 120.0, 1e-12);
	TestNearlyEqual(TEXT("default kept"), Read.MaxAccel, 0.6, 1e-12);

	FTwinJsonReader Bad(TEXT("robot.json"));
	const TSharedPtr<FJsonObject> BadRoot = Bad.ParseString(TEXT("{\"dynamics\": {\"model\": \"bicycle\", \"max_speed\": -1}}"));
	FTwinDiffDriveParams Ignored;
	Ignored.ReadJson(Bad, Bad.Object(BadRoot, TEXT("dynamics"), TEXT("$")), TEXT("$.dynamics"));
	TestTrue(TEXT("wrong model and negative speed reported"), Bad.GetErrors().Num() >= 2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
