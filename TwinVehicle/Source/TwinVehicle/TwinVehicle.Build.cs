using UnrealBuildTool;

public class TwinVehicle : ModuleRules
{
	public TwinVehicle(ReadOnlyTargetRules Target) : base(Target)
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
