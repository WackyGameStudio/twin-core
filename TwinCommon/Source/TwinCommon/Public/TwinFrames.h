#pragma once

#include "CoreMinimal.h"

/**
 * Frame and unit conversion between ROS (REP 103) and Unreal. Every Twin plugin converts here and nowhere else.
 *
 * ROS:    right-handed, x forward, y left, z up; metres, radians; yaw counter-clockwise seen from above.
 *         Orientation as fixed-axis roll-pitch-yaw: R = Rz(yaw) * Ry(pitch) * Rx(roll); +pitch tilts the nose down.
 * Unreal: left-handed, X forward, Y right, Z up; centimetres, degrees.
 *         FRotator: +Yaw turns toward +Y (clockwise seen from above), +Pitch nose up, +Roll right side down.
 *
 * The frames differ by a reflection of the y axis, so:
 *   position (x, y, z) m        ->  (100 x, -100 y, 100 z) cm
 *   roll, pitch, yaw (rad)      ->  FRotator(Pitch = -pitch, Yaw = -yaw, Roll = +roll) in degrees
 */
namespace TwinFrames
{
	inline constexpr double CentimetersPerMeter = 100.0;

	inline FVector RosToUePosition(const FVector& RosMeters)
	{
		return FVector(RosMeters.X * CentimetersPerMeter, -RosMeters.Y * CentimetersPerMeter, RosMeters.Z * CentimetersPerMeter);
	}

	inline FVector UeToRosPosition(const FVector& UeCentimeters)
	{
		return FVector(UeCentimeters.X / CentimetersPerMeter, -UeCentimeters.Y / CentimetersPerMeter, UeCentimeters.Z / CentimetersPerMeter);
	}

	inline FRotator RosToUeRotator(double RollRad, double PitchRad, double YawRad)
	{
		return FRotator(FMath::RadiansToDegrees(-PitchRad), FMath::RadiansToDegrees(-YawRad), FMath::RadiansToDegrees(RollRad));
	}

	inline void UeToRosRotator(const FRotator& Rotator, double& OutRollRad, double& OutPitchRad, double& OutYawRad)
	{
		OutRollRad = FMath::DegreesToRadians(Rotator.Roll);
		OutPitchRad = FMath::DegreesToRadians(-Rotator.Pitch);
		OutYawRad = FMath::DegreesToRadians(-Rotator.Yaw);
	}

	/** ROS pose (metres, radians) as an Unreal transform (centimetres, degrees). */
	inline FTransform RosToUeTransform(const FVector& RosMeters, double RollRad, double PitchRad, double YawRad)
	{
		return FTransform(RosToUeRotator(RollRad, PitchRad, YawRad), RosToUePosition(RosMeters));
	}

	/** Planar ROS pose (x, y, yaw) on the z = Z plane as an Unreal transform. */
	inline FTransform RosPlanarToUeTransform(double X, double Y, double YawRad, double Z = 0.0)
	{
		return RosToUeTransform(FVector(X, Y, Z), 0.0, 0.0, YawRad);
	}

	/** Wrap an angle to [-pi, pi). */
	inline double WrapAngle(double AngleRad)
	{
		const double Wrapped = FMath::Fmod(AngleRad + UE_DOUBLE_PI, 2.0 * UE_DOUBLE_PI);
		return (Wrapped < 0.0 ? Wrapped + 2.0 * UE_DOUBLE_PI : Wrapped) - UE_DOUBLE_PI;
	}
}
