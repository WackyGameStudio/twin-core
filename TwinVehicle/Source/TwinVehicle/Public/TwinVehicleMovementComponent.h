#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "TwinBicycleModel.h"
#include "TwinVehicleMovementComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTwinVehicleBlockedSignature, const FTwinVehicleState&, RejectedState);

/**
 * Moves its owner with the kinematic bicycle model in fixed steps (no physics engine, deterministic).
 *
 * The state lives in a ROS-convention frame (metres, radians) whose origin and orientation in the world are
 * given by SetFrameToWorld (usually the track actor). Every step writes the owner's world transform.
 *
 * Real-time mode (bAutoStep) consumes the frame time in fixed steps. For lockstep control set bAutoStep to
 * false and advance with StepFixed().
 */
UCLASS(ClassGroup = (Twin), meta = (BlueprintSpawnableComponent))
class TWINVEHICLE_API UTwinVehicleMovementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTwinVehicleMovementComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	FTwinBicycleParams Params;

	/** Consume world time in fixed steps every tick. Disable for external (lockstep) stepping. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle")
	bool bAutoStep = true;

	/** Upper bound on steps per tick in real-time mode, so a hitch cannot stall the game thread. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Twin|Vehicle", meta = (ClampMin = "1"))
	int32 MaxStepsPerTick = 50;

	/** Called when the state validator rejects a step; the vehicle stays at its previous pose with zero speed. */
	UPROPERTY(BlueprintAssignable, Category = "Twin|Vehicle")
	FTwinVehicleBlockedSignature OnBlocked;

	/**
	 * Optional geometric constraint (walls, arena bounds). Return false to reject the proposed state.
	 * Set from C++ by the owner.
	 */
	TFunction<bool(const FTwinVehicleState&)> StateValidator;

	UFUNCTION(BlueprintCallable, Category = "Twin|Vehicle")
	void SetCommand(const FTwinVehicleCommand& InCommand) { Command = InCommand; }

	UFUNCTION(BlueprintPure, Category = "Twin|Vehicle")
	FTwinVehicleCommand GetCommand() const { return Command; }

	UFUNCTION(BlueprintPure, Category = "Twin|Vehicle")
	FTwinVehicleState GetState() const { return State; }

	/** Teleport to a state (frame coordinates) and write the owner transform. */
	UFUNCTION(BlueprintCallable, Category = "Twin|Vehicle")
	void ResetState(const FTwinVehicleState& NewState);

	/** Advance exactly NumSteps fixed steps. */
	UFUNCTION(BlueprintCallable, Category = "Twin|Vehicle")
	void StepFixed(int32 NumSteps = 1);

	UFUNCTION(BlueprintPure, Category = "Twin|Vehicle")
	double GetFixedDeltaSeconds() const { return 1.0 / FMath::Max(Params.StepHz, 1.0); }

	/** Simulated time advanced by this component (s). */
	UFUNCTION(BlueprintPure, Category = "Twin|Vehicle")
	double GetSimTime() const { return static_cast<double>(StepCount) * GetFixedDeltaSeconds(); }

	int64 GetStepCount() const { return StepCount; }
	int32 GetBlockedCount() const { return BlockedCount; }

	/** World transform of the frame the state is expressed in. */
	void SetFrameToWorld(const FTransform& InFrameToWorld);
	const FTransform& GetFrameToWorld() const { return FrameToWorld; }

	/** Set the state pose from the owner's current world transform (speed and steering reset to zero). */
	void InitStateFromOwner();

	/** World transform for a frame-space state. */
	FTransform StateToWorld(const FTwinVehicleState& InState) const;

private:
	void StepOnce();
	void ApplyStateToOwner() const;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Twin|Vehicle")
	FTwinVehicleState State;

	UPROPERTY(VisibleInstanceOnly, Transient, Category = "Twin|Vehicle")
	FTwinVehicleCommand Command;

	FTransform FrameToWorld = FTransform::Identity;
	double TimeAccumulator = 0.0;
	int64 StepCount = 0;
	int32 BlockedCount = 0;
};
