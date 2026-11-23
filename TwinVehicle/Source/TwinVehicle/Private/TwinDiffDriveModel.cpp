#include "TwinDiffDriveModel.h"

#include "TwinFrames.h"
#include "TwinJson.h"

void FTwinDiffDriveParams::ReadJson(FTwinJsonReader& Reader, const TSharedPtr<FJsonObject>& Object, const FString& Where)
{
	const FString Model = Reader.String(Object, TEXT("model"), Where, TEXT("diff_drive"));
	if (Model != TEXT("diff_drive"))
	{
		Reader.Error(FTwinJsonReader::Join(Where, TEXT("model")), FString::Printf(TEXT("unsupported model '%s' (expected diff_drive)"), *Model));
	}
	MaxSpeed = Reader.Positive(Object, TEXT("max_speed"), Where, MaxSpeed);
	MaxReverseSpeed = Reader.Number(Object, TEXT("max_reverse_speed"), Where, MaxReverseSpeed);
	MaxAccel = Reader.Positive(Object, TEXT("max_accel"), Where, MaxAccel);
	MaxDecel = Reader.Positive(Object, TEXT("max_decel"), Where, MaxDecel);
	MaxYawRateDegPerSec = Reader.Positive(Object, TEXT("max_yaw_rate_deg_s"), Where, MaxYawRateDegPerSec);
	MaxYawAccelDegPerSec2 = Reader.Positive(Object, TEXT("max_yaw_accel_deg_s2"), Where, MaxYawAccelDegPerSec2);
	StepHz = Reader.Positive(Object, TEXT("step_hz"), Where, StepHz);
	if (MaxReverseSpeed < 0.0)
	{
		Reader.Error(FTwinJsonReader::Join(Where, TEXT("max_reverse_speed")), TEXT("must be >= 0"));
	}
}

namespace TwinDiffDrive
{
	namespace
	{
		/** Rate-limit Current toward Target: Accel while |value| grows in the same direction, Decel otherwise. */
		double Approach(double Current, double Target, double Accel, double Decel, double Dt)
		{
			const bool bSpeedingUp = FMath::Abs(Target) > FMath::Abs(Current) && Target * Current >= 0.0;
			const double MaxDelta = (bSpeedingUp ? Accel : Decel) * Dt;
			return Current + FMath::Clamp(Target - Current, -MaxDelta, MaxDelta);
		}
	}

	FTwinDiffDriveState Step(const FTwinDiffDriveState& State, const FTwinDiffDriveCommand& Command, const FTwinDiffDriveParams& Params, double Dt)
	{
		FTwinDiffDriveState Next = State;
		if (Dt <= 0.0)
		{
			return Next;
		}

		const double TargetSpeed = FMath::Clamp(Command.Speed, -Params.MaxReverseSpeed, Params.MaxSpeed);
		Next.Speed = Approach(State.Speed, TargetSpeed, Params.MaxAccel, Params.MaxDecel, Dt);

		const double MaxYawRate = Params.MaxYawRate();
		const double TargetYawRate = FMath::Clamp(Command.YawRate, -MaxYawRate, MaxYawRate);
		Next.YawRate = Approach(State.YawRate, TargetYawRate, Params.MaxYawAccel(), Params.MaxYawAccel(), Dt);

		// Exact arc at the step's mean speed and yaw rate.
		const double Distance = 0.5 * (State.Speed + Next.Speed) * Dt;
		const double DeltaYaw = 0.5 * (State.YawRate + Next.YawRate) * Dt;
		if (FMath::Abs(DeltaYaw) < 1e-12)
		{
			Next.X = State.X + Distance * FMath::Cos(State.Yaw);
			Next.Y = State.Y + Distance * FMath::Sin(State.Yaw);
		}
		else
		{
			const double Radius = Distance / DeltaYaw;
			const double NewYaw = State.Yaw + DeltaYaw;
			Next.X = State.X + Radius * (FMath::Sin(NewYaw) - FMath::Sin(State.Yaw));
			Next.Y = State.Y - Radius * (FMath::Cos(NewYaw) - FMath::Cos(State.Yaw));
		}
		Next.Yaw = TwinFrames::WrapAngle(State.Yaw + DeltaYaw);
		return Next;
	}

	double StoppingDistance(double Speed, const FTwinDiffDriveParams& Params)
	{
		return Speed * Speed / (2.0 * Params.MaxDecel);
	}
}
