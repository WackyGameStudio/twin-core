#include "TwinBicycleModel.h"

#include "TwinFrames.h"
#include "TwinJson.h"

void FTwinBicycleParams::ReadJson(FTwinJsonReader& Reader, const TSharedPtr<FJsonObject>& Object, const FString& Where)
{
	const FString Model = Reader.String(Object, TEXT("model"), Where, TEXT("bicycle"));
	if (Model != TEXT("bicycle"))
	{
		Reader.Error(FTwinJsonReader::Join(Where, TEXT("model")), FString::Printf(TEXT("unsupported model '%s' (supported: bicycle)"), *Model));
	}
	Wheelbase = Reader.Positive(Object, TEXT("wheelbase"), Where);
	MaxSteerDeg = Reader.Positive(Object, TEXT("max_steer_deg"), Where, MaxSteerDeg);
	MaxSteerRateDegPerSec = Reader.Positive(Object, TEXT("max_steer_rate_deg_s"), Where, MaxSteerRateDegPerSec);
	MaxSpeed = Reader.Positive(Object, TEXT("max_speed"), Where, MaxSpeed);
	MaxReverseSpeed = Reader.Number(Object, TEXT("max_reverse_speed"), Where, MaxReverseSpeed);
	MaxAccel = Reader.Positive(Object, TEXT("max_accel"), Where, MaxAccel);
	MaxDecel = Reader.Positive(Object, TEXT("max_decel"), Where, MaxDecel);
	StepHz = Reader.Positive(Object, TEXT("step_hz"), Where, StepHz);
	if (MaxSteerDeg >= 80.0)
	{
		Reader.Error(FTwinJsonReader::Join(Where, TEXT("max_steer_deg")), TEXT("must be < 80"));
	}
	if (MaxReverseSpeed < 0.0)
	{
		Reader.Error(FTwinJsonReader::Join(Where, TEXT("max_reverse_speed")), TEXT("must be >= 0"));
	}
}

namespace TwinBicycle
{
	FTwinVehicleState Step(const FTwinVehicleState& State, const FTwinVehicleCommand& Command, const FTwinBicycleParams& Params, double Dt)
	{
		FTwinVehicleState Next = State;
		if (Dt <= 0.0)
		{
			return Next;
		}

		// Steering: rate-limited toward the clamped target.
		const double MaxSteer = Params.MaxSteerRad();
		const double TargetSteer = FMath::Clamp(Command.SteerAngle, -MaxSteer, MaxSteer);
		const double MaxSteerDelta = FMath::DegreesToRadians(Params.MaxSteerRateDegPerSec) * Dt;
		Next.SteerAngle = FMath::Clamp(State.SteerAngle + FMath::Clamp(TargetSteer - State.SteerAngle, -MaxSteerDelta, MaxSteerDelta), -MaxSteer, MaxSteer);

		// Speed: acceleration limit while |v| grows in the same direction, deceleration limit otherwise.
		const double TargetSpeed = FMath::Clamp(Command.Speed, -Params.MaxReverseSpeed, Params.MaxSpeed);
		const bool bSpeedingUp = FMath::Abs(TargetSpeed) > FMath::Abs(State.Speed) && TargetSpeed * State.Speed >= 0.0;
		const double MaxSpeedDelta = (bSpeedingUp ? Params.MaxAccel : Params.MaxDecel) * Dt;
		Next.Speed = State.Speed + FMath::Clamp(TargetSpeed - State.Speed, -MaxSpeedDelta, MaxSpeedDelta);

		// Pose: exact arc of the rear axle at the step's mean speed.
		const double Distance = 0.5 * (State.Speed + Next.Speed) * Dt;
		const double Curvature = FMath::Tan(Next.SteerAngle) / Params.Wheelbase;
		const double DeltaYaw = Curvature * Distance;
		if (FMath::Abs(DeltaYaw) < 1e-12)
		{
			Next.X = State.X + Distance * FMath::Cos(State.Yaw);
			Next.Y = State.Y + Distance * FMath::Sin(State.Yaw);
		}
		else
		{
			const double NewYaw = State.Yaw + DeltaYaw;
			Next.X = State.X + (FMath::Sin(NewYaw) - FMath::Sin(State.Yaw)) / Curvature;
			Next.Y = State.Y - (FMath::Cos(NewYaw) - FMath::Cos(State.Yaw)) / Curvature;
		}
		Next.Yaw = TwinFrames::WrapAngle(State.Yaw + DeltaYaw);
		return Next;
	}

	double TurnRadius(double Wheelbase, double SteerAngle)
	{
		const double Tangent = FMath::Tan(SteerAngle);
		return FMath::Abs(Tangent) < 1e-12 ? TNumericLimits<double>::Max() : Wheelbase / Tangent;
	}
}
