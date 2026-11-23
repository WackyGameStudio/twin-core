#include "TwinScan2D.h"

#include "TwinJson.h"

#include <limits>

FTwinScanObstacle FTwinScanObstacle::MakeBox(const FVector2D& Center, const FVector2D& HalfSize, double Yaw, int32 Id)
{
	FTwinScanObstacle Obstacle;
	Obstacle.Shape = EShape::Box;
	Obstacle.Center = Center;
	Obstacle.HalfSize = HalfSize;
	Obstacle.Yaw = Yaw;
	Obstacle.Id = Id;
	return Obstacle;
}

FTwinScanObstacle FTwinScanObstacle::MakeCircle(const FVector2D& Center, double Radius, int32 Id)
{
	FTwinScanObstacle Obstacle;
	Obstacle.Shape = EShape::Circle;
	Obstacle.Center = Center;
	Obstacle.HalfSize = FVector2D(Radius, Radius);
	Obstacle.Id = Id;
	return Obstacle;
}

int32 FTwinScan2DParams::NumBeams() const
{
	return FMath::Max(1, FMath::FloorToInt((AngleMaxDeg - AngleMinDeg) / ResolutionDeg + 1e-6) + 1);
}

void FTwinScan2DParams::ReadJson(FTwinJsonReader& Reader, const TSharedPtr<FJsonObject>& Object, const FString& Where)
{
	MountPosition.X = Reader.Number(Object, TEXT("x"), Where, MountPosition.X);
	MountPosition.Y = Reader.Number(Object, TEXT("y"), Where, MountPosition.Y);
	MountYawDeg = Reader.Number(Object, TEXT("yaw_deg"), Where, MountYawDeg);
	AngleMinDeg = Reader.Number(Object, TEXT("angle_min_deg"), Where, AngleMinDeg);
	AngleMaxDeg = Reader.Number(Object, TEXT("angle_max_deg"), Where, AngleMaxDeg);
	ResolutionDeg = Reader.Positive(Object, TEXT("resolution_deg"), Where, ResolutionDeg);
	RangeMin = Reader.Number(Object, TEXT("range_min"), Where, RangeMin);
	RangeMax = Reader.Positive(Object, TEXT("range_max"), Where, RangeMax);
	RateHz = Reader.Positive(Object, TEXT("rate_hz"), Where, RateHz);
	if (AngleMaxDeg <= AngleMinDeg)
	{
		Reader.Error(FTwinJsonReader::Join(Where, TEXT("angle_max_deg")), TEXT("must be greater than angle_min_deg"));
	}
	if (RangeMin < 0.0 || RangeMin >= RangeMax)
	{
		Reader.Error(FTwinJsonReader::Join(Where, TEXT("range_min")), TEXT("must be >= 0 and below range_max"));
	}
}

bool FTwinLaserScan::Point(int32 Beam, FVector2D& OutPoint) const
{
	if (!Ranges.IsValidIndex(Beam) || !FMath::IsFinite(Ranges[Beam]))
	{
		return false;
	}
	const double Angle = Yaw + AngleMin + Beam * AngleIncrement;
	OutPoint = Origin + Ranges[Beam] * FVector2D(FMath::Cos(Angle), FMath::Sin(Angle));
	return true;
}

namespace TwinScan2D
{
	double RayCast(const FVector2D& Origin, const FVector2D& Direction, const FTwinScanObstacle& Obstacle)
	{
		constexpr double Miss = TNumericLimits<double>::Max();
		if (Obstacle.Shape == FTwinScanObstacle::EShape::Circle)
		{
			const FVector2D ToOrigin = Origin - Obstacle.Center;
			const double Radius = Obstacle.HalfSize.X;
			const double C = ToOrigin.SizeSquared() - Radius * Radius;
			if (C <= 0.0)
			{
				return 0.0;
			}
			const double B = FVector2D::DotProduct(ToOrigin, Direction);
			const double Disc = B * B - C;
			if (B > 0.0 || Disc < 0.0)
			{
				return Miss;
			}
			return -B - FMath::Sqrt(Disc);
		}

		// Box: slab test in the box frame.
		const double Cos = FMath::Cos(Obstacle.Yaw);
		const double Sin = FMath::Sin(Obstacle.Yaw);
		const FVector2D Rel = Origin - Obstacle.Center;
		const double O[2] = {Rel.X * Cos + Rel.Y * Sin, -Rel.X * Sin + Rel.Y * Cos};
		const double D[2] = {Direction.X * Cos + Direction.Y * Sin, -Direction.X * Sin + Direction.Y * Cos};
		const double H[2] = {Obstacle.HalfSize.X, Obstacle.HalfSize.Y};
		double Near = -Miss;
		double Far = Miss;
		for (int32 Axis = 0; Axis < 2; ++Axis)
		{
			if (FMath::Abs(D[Axis]) < 1e-12)
			{
				if (O[Axis] < -H[Axis] || O[Axis] > H[Axis])
				{
					return Miss;
				}
				continue;
			}
			double T1 = (-H[Axis] - O[Axis]) / D[Axis];
			double T2 = (H[Axis] - O[Axis]) / D[Axis];
			if (T1 > T2)
			{
				Swap(T1, T2);
			}
			Near = FMath::Max(Near, T1);
			Far = FMath::Min(Far, T2);
			if (Near > Far)
			{
				return Miss;
			}
		}
		if (Far < 0.0)
		{
			return Miss;
		}
		return FMath::Max(Near, 0.0);
	}

	void Scan(const FTwinScan2DParams& Params, const FVector2D& BasePosition, double BaseYaw,
		TConstArrayView<FTwinScanObstacle> Obstacles, double MaxRange, int32 IgnoreId, FTwinLaserScan& Out)
	{
		const double Cos = FMath::Cos(BaseYaw);
		const double Sin = FMath::Sin(BaseYaw);
		const FVector2D Origin = BasePosition + FVector2D(Params.MountPosition.X * Cos - Params.MountPosition.Y * Sin,
			Params.MountPosition.X * Sin + Params.MountPosition.Y * Cos);
		const double SensorYaw = BaseYaw + FMath::DegreesToRadians(Params.MountYawDeg);
		const double Range = FMath::Min(MaxRange, Params.RangeMax);
		const int32 Beams = Params.NumBeams();

		Out.AngleMin = FMath::DegreesToRadians(Params.AngleMinDeg);
		Out.AngleMax = FMath::DegreesToRadians(Params.AngleMinDeg + (Beams - 1) * Params.ResolutionDeg);
		Out.AngleIncrement = FMath::DegreesToRadians(Params.ResolutionDeg);
		Out.RangeMin = Params.RangeMin;
		Out.RangeMax = Params.RangeMax;
		Out.ScanTime = 1.0 / Params.RateHz;
		Out.Origin = Origin;
		Out.Yaw = SensorYaw;
		Out.Ranges.Init(std::numeric_limits<float>::infinity(), Beams);
		Out.HitIds.Init(INDEX_NONE, Beams);

		// Candidates: bounding circle within range of the sensor (static geometry is usually most of the list).
		TArray<const FTwinScanObstacle*, TInlineAllocator<16>> Near;
		for (const FTwinScanObstacle& Obstacle : Obstacles)
		{
			if (Obstacle.Id != INDEX_NONE && Obstacle.Id == IgnoreId)
			{
				continue;
			}
			if (Obstacle.Shape == FTwinScanObstacle::EShape::Box)
			{
				// Distance from the sensor to the box (0 inside), cheaper and tighter than the bounding circle for long racks.
				const double C = FMath::Cos(Obstacle.Yaw);
				const double S = FMath::Sin(Obstacle.Yaw);
				const FVector2D Rel = Origin - Obstacle.Center;
				const double LX = FMath::Abs(Rel.X * C + Rel.Y * S) - Obstacle.HalfSize.X;
				const double LY = FMath::Abs(-Rel.X * S + Rel.Y * C) - Obstacle.HalfSize.Y;
				if (FVector2D(FMath::Max(LX, 0.0), FMath::Max(LY, 0.0)).Size() > Range)
				{
					continue;
				}
			}
			else if (FVector2D::Distance(Origin, Obstacle.Center) - Obstacle.BoundRadius() > Range)
			{
				continue;
			}
			Near.Add(&Obstacle);
		}
		if (Near.Num() == 0)
		{
			return;
		}
		for (int32 Beam = 0; Beam < Beams; ++Beam)
		{
			const double Angle = SensorYaw + Out.AngleMin + Beam * Out.AngleIncrement;
			const FVector2D Direction(FMath::Cos(Angle), FMath::Sin(Angle));
			double Best = Range;
			int32 BestId = INDEX_NONE;
			bool bHit = false;
			for (const FTwinScanObstacle* Obstacle : Near)
			{
				const double Distance = RayCast(Origin, Direction, *Obstacle);
				if (Distance <= Best)
				{
					Best = Distance;
					BestId = Obstacle->Id;
					bHit = true;
				}
			}
			if (bHit)
			{
				Out.Ranges[Beam] = static_cast<float>(FMath::Max(Best, Params.RangeMin));
				Out.HitIds[Beam] = BestId;
			}
		}
	}
}
