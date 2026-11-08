using UnrealBuildTool;

public class TwinSensors : ModuleRules
{
	public TwinSensors(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Json",
			"TwinCommon"
		});
	}
}
