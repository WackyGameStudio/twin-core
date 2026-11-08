#include "Misc/AutomationTest.h"
#include "TwinCameraModel.h"
#include "TwinJson.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinCameraModelTest, "TwinCore.TwinSensors.CameraModel.IntrinsicsAndMount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinCameraModelTest::RunTest(const FString& Parameters)
{
	FTwinJsonReader Reader(TEXT("vehicle.json"));
	const TSharedPtr<FJsonObject> Camera = Reader.ParseString(TEXT(R"({
		"name": "front",
		"image": {"width": 640, "height": 480},
		"intrinsics": {"fx": 320.0, "fy": 320.0, "cx": 320.0, "cy": 240.0},
		"distortion": {"model": "plumb_bob", "coeffs": [-0.1, 0.01, 0.0, 0.0, 0.0]},
		"mount": {"x": 0.22, "y": 0.0, "z": 0.16, "pitch_deg": 20.0}
	})"));
	FTwinCameraModel Model;
	Model.ReadJson(Reader, Camera, TEXT("$.cameras[0]"));
	TestFalse(TEXT("valid camera"), Reader.HasErrors());

	// HFOV = 2 atan(W / 2 fx): 640 px with fx = 320 px is 90 degrees.
	TestEqual(TEXT("horizontal FOV"), Model.HorizontalFovDeg(), 90.0, 1e-9);
	TestEqual(TEXT("vertical FOV"), Model.VerticalFovDeg(), FMath::RadiansToDegrees(2.0 * FMath::Atan(240.0 / 320.0)), 1e-9);
	TestTrue(TEXT("centred square pixels"), Model.IsCentredSquarePixel());
	TestEqual(TEXT("distortion coefficients"), Model.Distortion.Num(), 5);
	TestEqual(TEXT("k1"), Model.Distortion[0], -0.1);

	const FTransform Mount = Model.MountTransformUe();
	TestTrue(TEXT("mount position in cm"), Mount.GetLocation().Equals(FVector(22.0, 0.0, 16.0), 1e-9));
	TestEqual(TEXT("+pitch (ROS, looks down) is a negative Unreal pitch"), Mount.Rotator().Pitch, -20.0, 1e-6);
	TestTrue(TEXT("camera looks forward and down"), Mount.GetRotation().GetForwardVector().Z < 0.0);

	Model.Cx = 330.0;
	TestFalse(TEXT("off-centre principal point is detected"), Model.IsCentredSquarePixel());

	FTwinJsonReader BadReader(TEXT("vehicle.json"));
	FTwinCameraModel Bad;
	Bad.ReadJson(BadReader, BadReader.ParseString(TEXT(R"({"name": "c", "image": {"width": 640, "height": 480}, "intrinsics": {"fx": 0, "fy": 320, "cx": 1, "cy": 1}, "mount": {"x": 0, "y": 0, "z": 0}})")), TEXT("$.cameras[0]"));
	TestTrue(TEXT("fx must be positive"), BadReader.ErrorSummary().Contains(TEXT("$.cameras[0].intrinsics.fx: must be > 0")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
