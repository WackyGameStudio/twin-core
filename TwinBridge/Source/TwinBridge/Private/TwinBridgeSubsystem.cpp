#include "TwinBridgeSubsystem.h"

#include "TwinBridgeModule.h"
#include "TwinBridgeProtocol.h"
#include "TwinBridgeServer.h"

#include "Interfaces/IPluginManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/EngineVersion.h"
#include "Misc/Parse.h"

void UTwinBridgeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// The server object (and its relay hub) always exists so twin code can publish/subscribe unconditionally;
	// without a listening server the relay simply has no gateways.
	Server = MakeShared<FTwinBridgeServer>();

	const TCHAR* CommandLine = FCommandLine::Get();
	if (FParse::Param(CommandLine, TEXT("NoTwinBridge")))
	{
		UE_LOG(LogTwinBridge, Display, TEXT("Twin Bridge disabled by -NoTwinBridge"));
		return;
	}

	int32 Port = TwinBridge::DefaultPort;
	FParse::Value(CommandLine, TEXT("TwinBridgePort="), Port);
	FString Address = TwinBridge::DefaultAddress;
	FParse::Value(CommandLine, TEXT("TwinBridgeAddress="), Address);

	FTwinBridgeInfo Info;
	Info.EngineVersion = FEngineVersion::Current().ToString();
	Info.ProjectName = FApp::GetProjectName();
	if (const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("TwinBridge")))
	{
		Info.TwinCoreVersion = Plugin->GetDescriptor().VersionName;
	}

	Server->Start(Address, Port, Info);
}

void UTwinBridgeSubsystem::Deinitialize()
{
	if (Server)
	{
		Server->Stop();
		Server.Reset();
	}
	Super::Deinitialize();
}

int32 UTwinBridgeSubsystem::GetListeningPort() const
{
	return Server ? Server->GetPort() : 0;
}

FTwinRelayHub* UTwinBridgeSubsystem::GetRelay() const
{
	return Server ? &Server->GetRelay() : nullptr;
}

FTwinLockstepHub* UTwinBridgeSubsystem::GetLockstep() const
{
	return Server ? &Server->GetLockstep() : nullptr;
}
