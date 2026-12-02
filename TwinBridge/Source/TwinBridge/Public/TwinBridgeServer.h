#pragma once

#include "CoreMinimal.h"
#include "TwinLockstepHub.h"
#include "TwinRelayHub.h"

/** Build information reported by SimControl.GetInfo. Captured on the game thread at startup. */
struct FTwinBridgeInfo
{
	FString EngineVersion;
	FString ProjectName;
	FString TwinCoreVersion;
};

/**
 * Owns the gRPC server (services: SimControl, Relay). All gRPC types stay inside the .cpp.
 * UTwinBridgeSubsystem hosts one for the game instance; tools such as commandlets can host their own.
 */
class TWINBRIDGE_API FTwinBridgeServer
{
public:
	FTwinBridgeServer();
	~FTwinBridgeServer();

	FTwinBridgeServer(const FTwinBridgeServer&) = delete;
	FTwinBridgeServer& operator=(const FTwinBridgeServer&) = delete;

	/** Starts listening. Port 0 asks the OS for a free port. Returns false if the port could not be bound. */
	bool Start(const FString& Address, int32 Port, const FTwinBridgeInfo& Info);

	void Stop();

	/** Port actually bound, or 0 if not running. */
	int32 GetPort() const { return BoundPort; }

	/** Message relay served by the Relay service. Valid for the lifetime of this object (also before Start). */
	FTwinRelayHub& GetRelay() const { return *Relay; }
	TSharedRef<FTwinRelayHub, ESPMode::ThreadSafe> GetRelayShared() const { return Relay; }

	/** Lockstep request queue served by the Lockstep service. */
	FTwinLockstepHub& GetLockstep() const { return *Lockstep; }
	TSharedRef<FTwinLockstepHub, ESPMode::ThreadSafe> GetLockstepShared() const { return Lockstep; }

private:
	struct FImpl;
	TUniquePtr<FImpl> Impl;
	int32 BoundPort = 0;
	TSharedRef<FTwinRelayHub, ESPMode::ThreadSafe> Relay;
	TSharedRef<FTwinLockstepHub, ESPMode::ThreadSafe> Lockstep;
};
