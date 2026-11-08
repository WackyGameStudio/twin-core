#pragma once

#include "CoreMinimal.h"
#include "TwinCameraModel.generated.h"

class FJsonObject;
class FTwinJsonReader;

/**
 * Camera described the way OpenCV calibration reports it, so a real calibration can replace the simulated one.
 *
 * - Intrinsics: image size, fx, fy, cx, cy in pixels (pinhole).
 * - Distortion: OpenCV "plumb_bob" coefficients (k1, k2, p1, p2, k3). The renderer draws an ideal pinhole image;
 *   distortion is applied afterwards in Python with the same coefficients (and to the labels with the same remap).
 * - Mount: pose of the camera body frame (x forward, y left, z up) relative to base_link, ROS convention:
 *   metres and degrees, +pitch looks down.
 */
USTRUCT(BlueprintType)
struct TWINSENSORS_API FTwinCameraModel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Camera")
	FString Name = TEXT("front");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Camera", meta = (ClampMin = "16"))
	int32 Width = 640;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Camera", meta = (ClampMin = "16"))
	int32 Height = 480;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Camera")
	double Fx = 320.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Camera")
	double Fy = 320.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Camera")
	double Cx = 320.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Camera")
	double Cy = 240.0;

	/** OpenCV plumb_bob coefficients k1, k2, p1, p2, k3 (all zero = ideal pinhole). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Camera")
	TArray<double> Distortion = {0.0, 0.0, 0.0, 0.0, 0.0};

	/** Camera position relative to base_link (m, ROS axes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Camera")
	FVector MountPosition = FVector(0.22, 0.0, 0.16);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Camera")
	double MountRollDeg = 0.0;

	/** Positive tilts the camera down (ROS convention). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Camera")
	double MountPitchDeg = 20.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Camera")
	double MountYawDeg = 0.0;

	double HorizontalFovDeg() const;
	double VerticalFovDeg() const;

	/** True when a symmetric pinhole (what UE renders by default) reproduces the intrinsics: fx == fy and a centred principal point. */
	bool IsCentredSquarePixel(double TolerancePx = 1e-6) const;

	/** Mount pose relative to base_link in Unreal units (cm, FRotator). */
	FTransform MountTransformUe() const;

	/** Read one entry of a vehicle config "cameras" list. */
	void ReadJson(FTwinJsonReader& Reader, const TSharedPtr<FJsonObject>& Object, const FString& Where);
};
