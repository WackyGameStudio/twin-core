#pragma once

#include "CoreMinimal.h"
#include "TwinBicycleModel.generated.h"

class FJsonObject;
class FTwinJsonReader;

/**
 * Kinematic bicycle limits (SI units). The reference point is the rear-axle centre on the ground (base_link),
 * which makes the rear axle follow a circle of radius Wheelbase / tan(steer).
 */
USTRUCT(BlueprintType)
struct TWINVEHICLE_API FTwinBicycleParams
{
	GENERATED_BODY()

	/** Front-to-rear axle distance (m). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.01"))
	double Wheelbase = 0.26;

	/** Front-wheel steering limit in each direction (deg). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.1", ClampMax = "80"))
	double MaxSteerDeg = 28.0;

	/** Steering actuator rate limit (deg/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.1"))
	double MaxSteerRateDegPerSec = 360.0;

	/** Forward speed limit (m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0"))
	double MaxSpeed = 2.0;

	/** Reverse speed limit (m/s, positive). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0"))
	double MaxReverseSpeed = 0.6;

	/** Acceleration limit while speeding up (m/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.01"))
	double MaxAccel = 2.0;

	/** Deceleration limit while slowing down or reversing direction (m/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.01"))
	double MaxDecel = 4.0;

	/** Fixed integration rate (Hz). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "10", ClampMax = "2000"))
	double StepHz = 200.0;

	/** Enable single-track dynamic tire-slip & road friction saturation model (off by default). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	bool bUseDynamicModel = false;

	/** Vehicle mass (kg). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.1"))
	double MassKg = 2.4;

	/** Yaw moment of inertia Iz (kg*m^2). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.001"))
	double InertiaIz = 0.045;

	/** Distance from CG to front axle (m). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.01"))
	double FrontAxleToCg = 0.13;

	/** Distance from CG to rear axle (m). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.01"))
	double RearAxleToCg = 0.13;

	/** Front cornering stiffness Cf (N/rad). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.1"))
	double CorneringStiffnessFront = 22.0;

	/** Rear cornering stiffness Cr (N/rad). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.1"))
	double CorneringStiffnessRear = 24.0;

	/** Tire-road friction coefficient mu (dry tarmac ~0.9, wet ~0.55, slick ~0.30). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.05", ClampMax = "2.0"))
	double RoadFrictionMu = 0.90;

	double MaxSteerRad() const { return FMath::DegreesToRadians(MaxSteerDeg); }

	/** Read a vehicle config "dynamics" block ({"model": "bicycle", "wheelbase": ...}). Missing optional keys keep their values. */
	void ReadJson(FTwinJsonReader& Reader, const TSharedPtr<FJsonObject>& Object, const FString& Where);
};

/** Planar state in a ROS-convention frame: position of base_link (m), yaw (rad, CCW), speed (m/s, negative = reverse), steering (rad, + = left). */
USTRUCT(BlueprintType)
struct TWINVEHICLE_API FTwinVehicleState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	double X = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	double Y = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	double Yaw = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	double Speed = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	double SteerAngle = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	double LateralSpeed = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	double YawRate = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	double SlipAngleRad = 0.0;
};

/** Actuator targets. The model rate-limits toward them and clamps them to the vehicle limits. */
USTRUCT(BlueprintType)
struct TWINVEHICLE_API FTwinVehicleCommand
{
	GENERATED_BODY()

	/** Target front-wheel steering angle (rad, + = left). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	double SteerAngle = 0.0;

	/** Target speed (m/s, negative = reverse). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	double Speed = 0.0;
};

namespace TwinBicycle
{
	/**
	 * Advance one fixed step. Pure function of its inputs (deterministic, no hidden state).
	 * Steering and speed move toward the command within their rate limits; the pose then follows the exact arc
	 * for the new steering angle at the mean speed of the step.
	 */
	TWINVEHICLE_API FTwinVehicleState Step(const FTwinVehicleState& State, const FTwinVehicleCommand& Command, const FTwinBicycleParams& Params, double Dt);

	/** Rear-axle turning radius for a steering angle (m, signed: + = left); infinite when straight. */
	TWINVEHICLE_API double TurnRadius(double Wheelbase, double SteerAngle);
}
