#pragma once

#include "CoreMinimal.h"
#include "TwinDiffDriveModel.generated.h"

class FJsonObject;
class FTwinJsonReader;

/** Differential-drive limits (SI units in code, degrees in config files). Reference point: wheel-axis centre on the ground. */
USTRUCT(BlueprintType)
struct TWINVEHICLE_API FTwinDiffDriveParams
{
	GENERATED_BODY()

	/** Forward speed limit (m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0"))
	double MaxSpeed = 1.2;

	/** Reverse speed limit (m/s, positive). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0"))
	double MaxReverseSpeed = 0.3;

	/** Linear acceleration limit while speeding up (m/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.01"))
	double MaxAccel = 0.6;

	/** Linear deceleration limit while slowing down or reversing (m/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.01"))
	double MaxDecel = 1.0;

	/** Yaw rate limit (deg/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.1"))
	double MaxYawRateDegPerSec = 90.0;

	/** Yaw acceleration limit (deg/s^2). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "0.1"))
	double MaxYawAccelDegPerSec2 = 180.0;

	/** Fixed integration rate (Hz). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "10", ClampMax = "2000"))
	double StepHz = 50.0;

	double MaxYawRate() const { return FMath::DegreesToRadians(MaxYawRateDegPerSec); }
	double MaxYawAccel() const { return FMath::DegreesToRadians(MaxYawAccelDegPerSec2); }

	/** Read a "dynamics" block ({"model": "diff_drive", "max_speed": ...}). Missing optional keys keep their values. */
	void ReadJson(FTwinJsonReader& Reader, const TSharedPtr<FJsonObject>& Object, const FString& Where);
};

/** Planar state in a ROS-convention frame: pose (m, rad CCW), linear speed (m/s, negative = reverse), yaw rate (rad/s, + = left). */
USTRUCT(BlueprintType)
struct TWINVEHICLE_API FTwinDiffDriveState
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
	double YawRate = 0.0;
};

/** Velocity targets (ROS cmd_vel style). The model rate-limits toward them and clamps them to the limits. */
USTRUCT(BlueprintType)
struct TWINVEHICLE_API FTwinDiffDriveCommand
{
	GENERATED_BODY()

	/** Target linear speed (m/s, negative = reverse). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	double Speed = 0.0;

	/** Target yaw rate (rad/s, + = left / counter-clockwise). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	double YawRate = 0.0;
};

namespace TwinDiffDrive
{
	/**
	 * Advance one fixed step. Pure function of its inputs (deterministic, no hidden state).
	 * Linear speed and yaw rate move toward the command within their acceleration limits; the pose then follows
	 * the exact arc for the step's mean speed and mean yaw rate (pure rotation when the speed is zero).
	 */
	TWINVEHICLE_API FTwinDiffDriveState Step(const FTwinDiffDriveState& State, const FTwinDiffDriveCommand& Command, const FTwinDiffDriveParams& Params, double Dt);

	/** Minimum distance to stop from Speed at the deceleration limit (m). */
	TWINVEHICLE_API double StoppingDistance(double Speed, const FTwinDiffDriveParams& Params);
}
