#include "Misc/AutomationTest.h"
#include "TwinJson.h"
#include "TwinScan2D.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTwinScan2DTest, "TwinCore.TwinSensors.Scan2D.RangesOcclusionAndMount",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTwinScan2DTest::RunTest(const FString& Parameters)
{
	// Ray casts.
	{
		const FTwinScanObstacle Box = FTwinScanObstacle::MakeBox(FVector2D(3, 0), FVector2D(0.5, 1.0), 0.0);
		TestNearlyEqual(TEXT("box face"), TwinScan2D::RayCast(FVector2D::ZeroVector, FVector2D(1, 0), Box), 2.5, 1e-9);
		TestTrue(TEXT("box missed"), TwinScan2D::RayCast(FVector2D::ZeroVector, FVector2D(0, 1), Box) > 1e30);
		TestTrue(TEXT("box behind"), TwinScan2D::RayCast(FVector2D::ZeroVector, FVector2D(-1, 0), Box) > 1e30);
		TestNearlyEqual(TEXT("inside a box = 0"), TwinScan2D::RayCast(FVector2D(3, 0), FVector2D(1, 0), Box), 0.0, 1e-9);
		// 45 deg rotated unit square at (2, 0): corner toward the origin at x = 2 - sqrt(2) / 2.
		const FTwinScanObstacle Diamond = FTwinScanObstacle::MakeBox(FVector2D(2, 0), FVector2D(0.5, 0.5), UE_DOUBLE_PI / 4.0);
		TestNearlyEqual(TEXT("rotated box corner"), TwinScan2D::RayCast(FVector2D::ZeroVector, FVector2D(1, 0), Diamond), 2.0 - FMath::Sqrt(0.5), 1e-9);
		const FTwinScanObstacle Disc = FTwinScanObstacle::MakeCircle(FVector2D(0, 2), 0.25);
		TestNearlyEqual(TEXT("circle"), TwinScan2D::RayCast(FVector2D::ZeroVector, FVector2D(0, 1), Disc), 1.75, 1e-9);
		TestTrue(TEXT("circle missed"), TwinScan2D::RayCast(FVector2D::ZeroVector, FVector2D(1, 0), Disc) > 1e30);
	}

	// Full scan: 180 deg at 1 deg, sensor 0.3 m ahead of base_link, robot at (1, 1) facing +y.
	FTwinScan2DParams Params;
	Params.AngleMinDeg = -90.0;
	Params.AngleMaxDeg = 90.0;
	Params.ResolutionDeg = 1.0;
	Params.MountPosition = FVector2D(0.3, 0.0);
	TestEqual(TEXT("beam count"), Params.NumBeams(), 181);
	const FVector2D Base(1, 1);
	const double Yaw = UE_DOUBLE_PI / 2.0; // sensor at (1, 1.3) looking +y
	TArray<FTwinScanObstacle> Obstacles = {
		FTwinScanObstacle::MakeBox(FVector2D(1, 4), FVector2D(2, 0.2), 0.0),        // wall 2.5 m ahead (face at y = 3.8)
		FTwinScanObstacle::MakeCircle(FVector2D(1, 2.3), 0.25, 7),                  // robot 7 in front of the wall
		FTwinScanObstacle::MakeBox(FVector2D(1, 1), FVector2D(0.35, 0.25), Yaw, 3), // the scanning robot itself
		FTwinScanObstacle::MakeBox(FVector2D(-20, 1.3), FVector2D(0.5, 0.5), 0.0),  // far away on the left
	};
	FTwinLaserScan Scan;
	TwinScan2D::Scan(Params, Base, Yaw, Obstacles, 8.0, 3, Scan);
	const int32 Centre = 90;
	TestNearlyEqual(TEXT("centre beam hits robot 7 first"), (double)Scan.Ranges[Centre], 0.75, 1e-5);
	TestEqual(TEXT("centre beam id"), Scan.HitIds[Centre], 7);
	FVector2D Point;
	TestTrue(TEXT("centre point"), Scan.Point(Centre, Point) && FVector2D::Distance(Point, FVector2D(1, 2.05)) < 1e-5);
	// 20 deg off centre misses the small robot and sees the wall.
	const int32 Off = Centre + 20;
	TestNearlyEqual(TEXT("wall beside the robot"), (double)Scan.Ranges[Off], 2.5 / FMath::Cos(FMath::DegreesToRadians(20.0)), 1e-4);
	TestEqual(TEXT("static geometry id"), Scan.HitIds[Off], (int32)INDEX_NONE);
	TestFalse(TEXT("own body ignored (beams pointing back see nothing)"), FMath::IsFinite(Scan.Ranges[0]) && Scan.Ranges[0] < 0.3f);
	TestFalse(TEXT("far box beyond range_max"), FMath::IsFinite(Scan.Ranges[180]));
	TestNearlyEqual(TEXT("LaserScan increment"), Scan.AngleIncrement, FMath::DegreesToRadians(1.0), 1e-12);

	// Short evaluation range: the wall disappears, the close robot stays.
	FTwinLaserScan Short;
	TwinScan2D::Scan(Params, Base, Yaw, Obstacles, 1.0, 3, Short);
	TestTrue(TEXT("robot within 1 m"), FMath::IsFinite(Short.Ranges[Centre]));
	TestFalse(TEXT("wall beyond 1 m"), FMath::IsFinite(Short.Ranges[Off]));

	// Config reading with errors reported.
	FTwinJsonReader Reader(TEXT("robot.json"));
	const TSharedPtr<FJsonObject> Bad = Reader.ParseString(TEXT(R"({"angle_min_deg": 10, "angle_max_deg": -10, "range_min": 9})"));
	FTwinScan2DParams Read;
	Read.ReadJson(Reader, Bad, TEXT("$.scanner"));
	TestTrue(TEXT("bad angles and range reported"), Reader.GetErrors().Num() == 2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
