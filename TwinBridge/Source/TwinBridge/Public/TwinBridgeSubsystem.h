#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "TwinBridgeSubsystem.generated.h"

class FTwinBridgeServer;
class FTwinLockstepHub;
class FTwinRelayHub;

/**
 * Hosts the Twin Bridge gRPC server for the lifetime of the game instance.
 *
 * Command line:
 *   -TwinBridgePort=<port>        listening port (default 50051)
 *   -TwinBridgeAddress=<address>  bind address (default 127.0.0.1, local only)
 *   -NoTwinBridge                 do not start the server
 */
UCLASS()
class TWINBRIDGE_API UTwinBridgeSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Port the server is listening on, or 0 if it is not running. */
	UFUNCTION(BlueprintPure, Category = "Twin Bridge")
	int32 GetListeningPort() const;

	/** Message relay to external gateways (Relay service). Valid between Initialize and Deinitialize. */
	FTwinRelayHub* GetRelay() const;

	/** Lockstep episode control hub (Lockstep service). Valid between Initialize and Deinitialize. */
	FTwinLockstepHub* GetLockstep() const;

private:
	TSharedPtr<FTwinBridgeServer> Server;
};
