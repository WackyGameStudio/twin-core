#include "TwinCameraModel.h"

#include "TwinFrames.h"
#include "TwinJson.h"

double FTwinCameraModel::HorizontalFovDeg() const
{
	return FMath::RadiansToDegrees(2.0 * FMath::Atan(Width / (2.0 * Fx)));
}

double FTwinCameraModel::VerticalFovDeg() const
{
	return FMath::RadiansToDegrees(2.0 * FMath::Atan(Height / (2.0 * Fy)));
}

bool FTwinCameraModel::IsCentredSquarePixel(double TolerancePx) const
{
	return FMath::Abs(Fx - Fy) <= TolerancePx && FMath::Abs(Cx - 0.5 * Width) <= TolerancePx && FMath::Abs(Cy - 0.5 * Height) <= TolerancePx;
}

FTransform FTwinCameraModel::MountTransformUe() const
{
	return TwinFrames::RosToUeTransform(
		MountPosition,
		FMath::DegreesToRadians(MountRollDeg),
		FMath::DegreesToRadians(MountPitchDeg),
		FMath::DegreesToRadians(MountYawDeg));
}

void FTwinCameraModel::ReadJson(FTwinJsonReader& Reader, const TSharedPtr<FJsonObject>& Object, const FString& Where)
{
	Name = Reader.String(Object, TEXT("name"), Where);

	const FString ImageWhere = FTwinJsonReader::Join(Where, TEXT("image"));
	const TSharedPtr<FJsonObject> Image = Reader.Object(Object, TEXT("image"), Where);
	Width = Reader.Integer(Image, TEXT("width"), ImageWhere);
	Height = Reader.Integer(Image, TEXT("height"), ImageWhere);
	if (Width < 16 || Height < 16)
	{
		Reader.Error(ImageWhere, TEXT("width and height must be >= 16"));
	}

	const FString IntrinsicsWhere = FTwinJsonReader::Join(Where, TEXT("intrinsics"));
	const TSharedPtr<FJsonObject> Intrinsics = Reader.Object(Object, TEXT("intrinsics"), Where);
	Fx = Reader.Positive(Intrinsics, TEXT("fx"), IntrinsicsWhere);
	Fy = Reader.Positive(Intrinsics, TEXT("fy"), IntrinsicsWhere);
	Cx = Reader.Number(Intrinsics, TEXT("cx"), IntrinsicsWhere);
	Cy = Reader.Number(Intrinsics, TEXT("cy"), IntrinsicsWhere);

	const FString DistortionWhere = FTwinJsonReader::Join(Where, TEXT("distortion"));
	if (const TSharedPtr<FJsonObject> DistortionObject = Reader.Object(Object, TEXT("distortion"), Where, false))
	{
		const FString Model = Reader.String(DistortionObject, TEXT("model"), DistortionWhere, TEXT("plumb_bob"));
		if (Model != TEXT("plumb_bob"))
		{
			Reader.Error(FTwinJsonReader::Join(DistortionWhere, TEXT("model")), FString::Printf(TEXT("unsupported model '%s' (supported: plumb_bob)"), *Model));
		}
		Distortion = Reader.Numbers(DistortionObject, TEXT("coeffs"), DistortionWhere, 5);
	}

	const FString MountWhere = FTwinJsonReader::Join(Where, TEXT("mount"));
	const TSharedPtr<FJsonObject> Mount = Reader.Object(Object, TEXT("mount"), Where);
	MountPosition = FVector(
		Reader.Number(Mount, TEXT("x"), MountWhere),
		Reader.Number(Mount, TEXT("y"), MountWhere),
		Reader.Number(Mount, TEXT("z"), MountWhere));
	MountRollDeg = Reader.Number(Mount, TEXT("roll_deg"), MountWhere, 0.0);
	MountPitchDeg = Reader.Number(Mount, TEXT("pitch_deg"), MountWhere, 0.0);
	MountYawDeg = Reader.Number(Mount, TEXT("yaw_deg"), MountWhere, 0.0);
}
