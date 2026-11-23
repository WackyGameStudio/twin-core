#pragma once

#include "CoreMinimal.h"

class FJsonObject;
class FTwinJsonReader;

/** Planar obstacle seen by a 2D scanner (ROS frame, metres). */
struct TWINSENSORS_API FTwinScanObstacle
{
	enum class EShape : uint8
	{
		Box,
		Circle
	};

	EShape Shape = EShape::Box;
	FVector2D Center = FVector2D::ZeroVector;
	/** Box: half extents along its own x / y axes. Circle: X = radius. */
	FVector2D HalfSize = FVector2D::ZeroVector;
	double Yaw = 0.0;
	/** Caller-defined id reported with each hit (robot id, worker id); INDEX_NONE for static geometry. */
	int32 Id = INDEX_NONE;

	double BoundRadius() const { return Shape == EShape::Circle ? HalfSize.X : HalfSize.Size(); }

	static FTwinScanObstacle MakeBox(const FVector2D& Center, const FVector2D& HalfSize, double Yaw, int32 Id = INDEX_NONE);
	static FTwinScanObstacle MakeCircle(const FVector2D& Center, double Radius, int32 Id = INDEX_NONE);
};

/**
 * 2D laser scanner (e.g. a safety laser scanner) mounted on a ground robot. Angles are counter-clockwise from the
 * sensor's forward axis; the mount is relative to base_link (ROS convention, metres / degrees).
 *
 * JSON (all keys optional): {"x": 0.3, "y": 0, "yaw_deg": 0, "angle_min_deg": -135, "angle_max_deg": 135,
 * "resolution_deg": 1, "range_min": 0.05, "range_max": 8, "rate_hz": 25}
 */
struct TWINSENSORS_API FTwinScan2DParams
{
	FVector2D MountPosition = FVector2D(0.3, 0.0);
	double MountYawDeg = 0.0;
	double AngleMinDeg = -135.0;
	double AngleMaxDeg = 135.0;
	double ResolutionDeg = 1.0;
	double RangeMin = 0.05;
	double RangeMax = 8.0;
	double RateHz = 25.0;

	int32 NumBeams() const;
	void ReadJson(FTwinJsonReader& Reader, const TSharedPtr<FJsonObject>& Object, const FString& Where);
};

/**
 * One scan in the sensor_msgs/LaserScan layout, plus the id of the obstacle each beam hit.
 * Beams without a return within the evaluated range hold +infinity (LaserScan: "no return").
 * Returns closer than RangeMin are kept at RangeMin (a touching object must still count for safety).
 */
struct TWINSENSORS_API FTwinLaserScan
{
	double AngleMin = 0.0;
	double AngleMax = 0.0;
	double AngleIncrement = 0.0;
	double RangeMin = 0.0;
	double RangeMax = 0.0;
	double ScanTime = 0.0;
	TArray<float> Ranges;
	TArray<int32> HitIds;
	/** Sensor pose in the frame the obstacles were given in (to turn ranges into points). */
	FVector2D Origin = FVector2D::ZeroVector;
	double Yaw = 0.0;

	/** Hit point of a beam in the obstacle frame; false if the beam has no return. */
	bool Point(int32 Beam, FVector2D& OutPoint) const;
};

namespace TwinScan2D
{
	/** Distance along a ray (unit Direction) to the obstacle: 0 if Origin is inside, +infinity if missed. */
	TWINSENSORS_API double RayCast(const FVector2D& Origin, const FVector2D& Direction, const FTwinScanObstacle& Obstacle);

	/**
	 * Scan from a base_link pose. Only obstacles whose bounding circle comes within MaxRange (clamped to RangeMax)
	 * of the sensor are tested, so a short MaxRange (e.g. the largest safety field) keeps it cheap. Obstacles with
	 * Id == IgnoreId (the scanning robot) are skipped. Deterministic.
	 */
	TWINSENSORS_API void Scan(const FTwinScan2DParams& Params, const FVector2D& BasePosition, double BaseYaw,
		TConstArrayView<FTwinScanObstacle> Obstacles, double MaxRange, int32 IgnoreId, FTwinLaserScan& Out);
}
