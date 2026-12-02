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
	bUseDynamicModel = Reader.Bool(Object, TEXT("use_dynamic_model"), Where, bUseDynamicModel);
	MassKg = Reader.Positive(Object, TEXT("mass_kg"), Where, MassKg);
	InertiaIz = Reader.Positive(Object, TEXT("inertia_iz"), Where, InertiaIz);
	FrontAxleToCg = Reader.Positive(Object, TEXT("front_axle_to_cg"), Where, FrontAxleToCg);
	RearAxleToCg = Reader.Positive(Object, TEXT("rear_axle_to_cg"), Where, RearAxleToCg);
	CorneringStiffnessFront = Reader.Positive(Object, TEXT("cornering_stiffness_front"), Where, CorneringStiffnessFront);
	CorneringStiffnessRear = Reader.Positive(Object, TEXT("cornering_stiffness_rear"), Where, CorneringStiffnessRear);
	RoadFrictionMu = Reader.Positive(Object, TEXT("road_friction_mu"), Where, RoadFrictionMu);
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

		// Speed: acceleration limit (capped by mu * g in dynamic mode).
		const double TargetSpeed = FMath::Clamp(Command.Speed, -Params.MaxReverseSpeed, Params.MaxSpeed);
		const bool bSpeedingUp = FMath::Abs(TargetSpeed) > FMath::Abs(State.Speed) && TargetSpeed * State.Speed >= 0.0;
		const double FrictionLimitA = Params.bUseDynamicModel ? (FMath::Max(0.05, Params.RoadFrictionMu) * 9.81) : 100.0;
		const double EffAccel = FMath::Min(Params.MaxAccel, FrictionLimitA);
		const double EffDecel = FMath::Min(Params.MaxDecel, FrictionLimitA);
		const double MaxSpeedDelta = (bSpeedingUp ? EffAccel : EffDecel) * Dt;
		Next.Speed = State.Speed + FMath::Clamp(TargetSpeed - State.Speed, -MaxSpeedDelta, MaxSpeedDelta);

		if (!Params.bUseDynamicModel)
		{
			// Exact kinematic arc of the rear axle at the step's mean speed.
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
			Next.LateralSpeed = 0.0;
			Next.YawRate = 0.0;
			Next.SlipAngleRad = 0.0;
			return Next;
		}

		// Single-track dynamic bicycle with hyperbolic-tangent tire saturation + low-speed kinematic blend
		const double AvgSpeed = 0.5 * (State.Speed + Next.Speed);
		const double AbsVx = FMath::Abs(AvgSpeed);
		const double KinYawRate = AvgSpeed * FMath::Tan(Next.SteerAngle) / FMath::Max(0.01, Params.Wheelbase);
		if (AbsVx < 0.08)
		{
			const double DeltaYaw = KinYawRate * Dt;
			Next.X = State.X + AvgSpeed * Dt * FMath::Cos(State.Yaw);
			Next.Y = State.Y + AvgSpeed * Dt * FMath::Sin(State.Yaw);
			Next.Yaw = TwinFrames::WrapAngle(State.Yaw + DeltaYaw);
			Next.LateralSpeed = 0.0;
			Next.YawRate = KinYawRate;
			Next.SlipAngleRad = 0.0;
			return Next;
		}

		const double L = FMath::Max(0.02, Params.FrontAxleToCg + Params.RearAxleToCg);
		const double Lf = Params.FrontAxleToCg;
		const double Lr = Params.RearAxleToCg;
		const double Mass = FMath::Max(0.1, Params.MassKg);
		const double Iz = FMath::Max(0.001, Params.InertiaIz);
		const double Mu = FMath::Max(0.05, Params.RoadFrictionMu);
		const double G = 9.81;

		const double Fzf = Mass * G * (Lr / L);
		const double Fzr = Mass * G * (Lf / L);
		const double Vy0 = State.LateralSpeed;
		const double R0 = State.YawRate;
		const double SignVx = AvgSpeed >= 0.0 ? 1.0 : -1.0;

		const double AlphaF = Next.SteerAngle * SignVx - FMath::Atan2(Vy0 + Lf * R0, FMath::Max(0.15, AbsVx));
		const double AlphaR = -FMath::Atan2(Vy0 - Lr * R0, FMath::Max(0.15, AbsVx));

		const double MaxFyf = Mu * Fzf;
		const double MaxFyr = Mu * Fzr;
		const double Fyf = MaxFyf * FMath::Tanh((Params.CorneringStiffnessFront * AlphaF) / FMath::Max(1e-3, MaxFyf));
		const double Fyr = MaxFyr * FMath::Tanh((Params.CorneringStiffnessRear * AlphaR) / FMath::Max(1e-3, MaxFyr));

		const double Ay = (Fyf * FMath::Cos(Next.SteerAngle) + Fyr) / Mass - AvgSpeed * R0;
		const double Dr = (Lf * Fyf * FMath::Cos(Next.SteerAngle) - Lr * Fyr) / Iz;

		const double DynVy = FMath::Clamp(Vy0 + Ay * Dt, -AbsVx * 1.5, AbsVx * 1.5);
		const double DynR = FMath::Clamp(R0 + Dr * Dt, -10.0, 10.0);

		const double Blend = FMath::Clamp((AbsVx - 0.08) / 0.15, 0.0, 1.0);
		Next.LateralSpeed = Blend * DynVy;
		Next.YawRate = FMath::Lerp(KinYawRate, DynR, Blend);
		Next.SlipAngleRad = FMath::Atan2(Next.LateralSpeed, FMath::Max(0.15, AbsVx));

		const double MidYaw = State.Yaw + 0.5 * Next.YawRate * Dt;
		const double CosM = FMath::Cos(MidYaw);
		const double SinM = FMath::Sin(MidYaw);
		Next.X = State.X + (AvgSpeed * CosM - Next.LateralSpeed * SinM) * Dt;
		Next.Y = State.Y + (AvgSpeed * SinM + Next.LateralSpeed * CosM) * Dt;
		Next.Yaw = TwinFrames::WrapAngle(State.Yaw + Next.YawRate * Dt);
		return Next;
	}

	double TurnRadius(double Wheelbase, double SteerAngle)
	{
		const double Tangent = FMath::Tan(SteerAngle);
		return FMath::Abs(Tangent) < 1e-12 ? TNumericLimits<double>::Max() : Wheelbase / Tangent;
	}
}
