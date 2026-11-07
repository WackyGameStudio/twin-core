using System.IO;
using UnrealBuildTool;

public class TwinBridge : ModuleRules
{
	public TwinBridge(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Generated protobuf/gRPC sources are compiled as separate translation units.
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Projects",
			"TwinGrpc"
		});

		// Code generated from Proto/ by Scripts/generate_protos.py.
		PrivateIncludePaths.Add(Path.Combine(ModuleDirectory, "Private", "Generated"));
	}
}
