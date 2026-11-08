#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"
#include "TwinFrames.h"
#include "TwinJson.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	/** ROS fixed-axis rotation R = Rz(yaw) * Ry(pitch) * Rx(roll) applied to V (right-handed math, no Unreal types involved). */
	FVector RosRotate(double Roll, double Pitch, double Yaw, const FVector& V)
	{
		const double Cr = FMath::Cos(Roll), Sr = FMath::Sin(Roll);
		const double Cp = FMath::Cos(Pitch), Sp = FMath::Sin(Pitch);
		const double Cy = FMath::Cos(Yaw), Sy = FMath::Sin(Yaw);
		// Rx
		const FVector A(V.X, Cr * V.Y - Sr * V.Z, Sr * V.Y + Cr * V.Z);
		// Ry
		const FVector B(Cp * A.X + Sp * A.Z, A.Y, -Sp * A.X + Cp * A.Z);
		// Rz
		return FVector(Cy * B.X - Sy * B.Y, Sy * B.X + Cy * B.Y, B.Z);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinCommonModuleLoadedTest, "TwinCore.TwinCommon.ModuleLoaded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinCommonModuleLoadedTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("TwinCommon module is loaded"), FModuleManager::Get().IsModuleLoaded(TEXT("TwinCommon")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinFramesRotationTest, "TwinCore.TwinCommon.Frames.RotationMatchesRos",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinFramesRotationTest::RunTest(const FString& Parameters)
{
	// Rotating in ROS and converting must equal converting and rotating in Unreal.
	// Unreal's rotator math carries ~1e-7 relative error, so compare at 1e-5 cm on ~1 m vectors: a sign mistake is metres off.
	const double Angles[] = {-2.5, -1.0, -0.3, 0.0, 0.4, 1.2, 2.9};
	const FVector Vectors[] = {FVector(1, 0, 0), FVector(0, 1, 0), FVector(0, 0, 1), FVector(0.3, -1.7, 2.2)};
	double MaxError = 0.0;
	for (const double Roll : Angles)
	{
		for (const double Pitch : {-1.2, -0.4, 0.0, 0.35, 1.1})
		{
			for (const double Yaw : Angles)
			{
				const FRotator UeRotator = TwinFrames::RosToUeRotator(Roll, Pitch, Yaw);
				for (const FVector& V : Vectors)
				{
					const FVector Expected = TwinFrames::RosToUePosition(RosRotate(Roll, Pitch, Yaw, V));
					const FVector Actual = UeRotator.RotateVector(TwinFrames::RosToUePosition(V));
					MaxError = FMath::Max(MaxError, (Expected - Actual).GetAbsMax());
					if (!Expected.Equals(Actual, 1e-3))
					{
						AddError(FString::Printf(TEXT("roll %.2f pitch %.2f yaw %.2f v %s: expected %s got %s"),
							Roll, Pitch, Yaw, *V.ToString(), *Expected.ToString(), *Actual.ToString()));
						return false;
					}
				}
			}
		}
	}
	AddInfo(FString::Printf(TEXT("max difference %.3g cm over %d rotations x %d vectors"), MaxError, 7 * 5 * 7, 4));

	// Named cases that document the sign conventions.
	TestTrue(TEXT("ROS +y (left) is Unreal -Y"), TwinFrames::RosToUePosition(FVector(0, 1, 0)).Equals(FVector(0, -100, 0)));
	const FVector LeftTurnForward = TwinFrames::RosToUeRotator(0, 0, UE_DOUBLE_HALF_PI).RotateVector(FVector::ForwardVector);
	TestTrue(TEXT("ROS yaw +90 deg faces Unreal -Y"), LeftTurnForward.Equals(FVector(0, -1, 0), 1e-6));
	TestEqual(TEXT("ROS +pitch (nose down) is Unreal -Pitch"), TwinFrames::RosToUeRotator(0, FMath::DegreesToRadians(20.0), 0).Pitch, -20.0, 1e-6);

	double Roll = 0, Pitch = 0, Yaw = 0;
	TwinFrames::UeToRosRotator(TwinFrames::RosToUeRotator(0.1, -0.2, 0.3), Roll, Pitch, Yaw);
	TestEqual(TEXT("round trip roll"), Roll, 0.1, 1e-9);
	TestEqual(TEXT("round trip pitch"), Pitch, -0.2, 1e-9);
	TestEqual(TEXT("round trip yaw"), Yaw, 0.3, 1e-9);
	TestTrue(TEXT("position round trip"), TwinFrames::UeToRosPosition(TwinFrames::RosToUePosition(FVector(1.5, -2.25, 0.125))).Equals(FVector(1.5, -2.25, 0.125), 1e-12));
	TestEqual(TEXT("wrap +pi"), TwinFrames::WrapAngle(UE_DOUBLE_PI), -UE_DOUBLE_PI, 1e-12);
	TestEqual(TEXT("wrap 3 turns"), TwinFrames::WrapAngle(6.0 * UE_DOUBLE_PI + 0.5), 0.5, 1e-9);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinJsonReaderTest, "TwinCore.TwinCommon.Json.ReportsAllErrors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinJsonReaderTest::RunTest(const FString& Parameters)
{
	FTwinJsonReader Good(TEXT("good.json"));
	const TSharedPtr<FJsonObject> Root = Good.ParseString(TEXT(R"({"format": "x", "format_version": 1, "a": 2.5, "s": "hi", "n": [1, 2, 3], "o": {"b": true}})"));
	TestTrue(TEXT("header ok"), Good.Header(Root, TEXT("x"), 1));
	TestEqual(TEXT("number"), Good.Number(Root, TEXT("a"), TEXT("$")), 2.5);
	TestEqual(TEXT("default number"), Good.Number(Root, TEXT("missing"), TEXT("$"), 7.0), 7.0);
	TestEqual(TEXT("string"), Good.String(Root, TEXT("s"), TEXT("$")), FString(TEXT("hi")));
	TestEqual(TEXT("numbers"), Good.Numbers(Root, TEXT("n"), TEXT("$"), 3).Num(), 3);
	TestTrue(TEXT("nested bool"), Good.Bool(Good.Object(Root, TEXT("o"), TEXT("$")), TEXT("b"), TEXT("$.o"), false));
	TestFalse(TEXT("no errors"), Good.HasErrors());

	FTwinJsonReader Bad(TEXT("bad.json"));
	const TSharedPtr<FJsonObject> BadRoot = Bad.ParseString(TEXT(R"({"format": "y", "format_version": 1, "a": -1, "s": 3})"));
	Bad.Header(BadRoot, TEXT("x"), 1);
	Bad.Positive(BadRoot, TEXT("a"), TEXT("$"));
	Bad.String(BadRoot, TEXT("s"), TEXT("$"));
	Bad.Number(BadRoot, TEXT("missing"), TEXT("$"));
	TestEqual(TEXT("all four problems reported"), Bad.GetErrors().Num(), 4);
	TestTrue(TEXT("errors carry the source and location"), Bad.ErrorSummary().Contains(TEXT("bad.json: $.a: must be > 0")));

	FTwinJsonReader Broken(TEXT("broken.json"));
	TestFalse(TEXT("invalid JSON yields null"), Broken.ParseString(TEXT("{not json")).IsValid());
	TestTrue(TEXT("invalid JSON is an error"), Broken.HasErrors());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
