#pragma once

#include "CoreMinimal.h"

/** Build information reported by SimControl.GetInfo. Captured on the game thread at startup. */
struct FTwinBridgeInfo
{
	FString EngineVersion;
	FString ProjectName;
	FString TwinCoreVersion;
};

/** Owns the gRPC server. All gRPC types stay inside the .cpp. */
class FTwinBridgeServer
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

private:
	struct FImpl;
	TUniquePtr<FImpl> Impl;
	int32 BoundPort = 0;
};
