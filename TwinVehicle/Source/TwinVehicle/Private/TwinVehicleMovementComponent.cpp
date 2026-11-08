#include "TwinVehicleMovementComponent.h"

#include "GameFramework/Actor.h"
#include "TwinFrames.h"

UTwinVehicleMovementComponent::UTwinVehicleMovementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UTwinVehicleMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bAutoStep)
	{
		return;
	}

	const double Dt = GetFixedDeltaSeconds();
	TimeAccumulator += DeltaTime;
	int32 Steps = 0;
	while (TimeAccumulator >= Dt && Steps < MaxStepsPerTick)
	{
		StepOnce();
		TimeAccumulator -= Dt;
		++Steps;
	}
	if (Steps == MaxStepsPerTick)
	{
		TimeAccumulator = 0.0; // drop the backlog instead of spiralling
	}
	if (Steps > 0)
	{
		ApplyStateToOwner();
	}
}

void UTwinVehicleMovementComponent::ResetState(const FTwinVehicleState& NewState)
{
	State = NewState;
	TimeAccumulator = 0.0;
	ApplyStateToOwner();
}

void UTwinVehicleMovementComponent::StepFixed(int32 NumSteps)
{
	for (int32 Index = 0; Index < NumSteps; ++Index)
	{
		StepOnce();
	}
	ApplyStateToOwner();
}

void UTwinVehicleMovementComponent::SetFrameToWorld(const FTransform& InFrameToWorld)
{
	FrameToWorld = InFrameToWorld;
}

void UTwinVehicleMovementComponent::InitStateFromOwner()
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	const FTransform Local = Owner->GetActorTransform().GetRelativeTransform(FrameToWorld);
	const FVector Position = TwinFrames::UeToRosPosition(Local.GetLocation());
	double Roll = 0.0, Pitch = 0.0, Yaw = 0.0;
	TwinFrames::UeToRosRotator(Local.Rotator(), Roll, Pitch, Yaw);
	State = FTwinVehicleState();
	State.X = Position.X;
	State.Y = Position.Y;
	State.Yaw = TwinFrames::WrapAngle(Yaw);
	TimeAccumulator = 0.0;
}

FTransform UTwinVehicleMovementComponent::StateToWorld(const FTwinVehicleState& InState) const
{
	return TwinFrames::RosPlanarToUeTransform(InState.X, InState.Y, InState.Yaw) * FrameToWorld;
}

void UTwinVehicleMovementComponent::StepOnce()
{
	const FTwinVehicleState Proposed = TwinBicycle::Step(State, Command, Params, GetFixedDeltaSeconds());
	++StepCount;
	if (StateValidator && !StateValidator(Proposed))
	{
		++BlockedCount;
		State.Speed = 0.0;
		State.SteerAngle = Proposed.SteerAngle;
		OnBlocked.Broadcast(Proposed);
		return;
	}
	State = Proposed;
}

void UTwinVehicleMovementComponent::ApplyStateToOwner() const
{
	if (AActor* Owner = GetOwner())
	{
		const FTransform World = StateToWorld(State);
		Owner->SetActorLocationAndRotation(World.GetLocation(), World.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
	}
}
