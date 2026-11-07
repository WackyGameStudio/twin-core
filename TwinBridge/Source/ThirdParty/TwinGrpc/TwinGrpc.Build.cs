// Adapted from Tempo's gRPC.Build.cs (https://github.com/tempo-sim/Tempo),
// Copyright Tempo Simulation, LLC, licensed under the Apache License 2.0.
// Changes: module renamed to TwinGrpc, shared library copied next to the module binaries,
// error messages point to Twin Core's sync script. See THIRD_PARTY_NOTICES.md.

using System.IO;
using UnrealBuildTool;

public class TwinGrpc : ModuleRules
{
	private const string SharedLibraryName = "tempogrpc";

	public TwinGrpc(ReadOnlyTargetRules Target) : base(Target)
	{
		Type = ModuleType.External;

		PublicDefinitions.Add("GOOGLE_PROTOBUF_NO_RTTI=1");
		PublicDefinitions.Add("GPR_FORBID_UNREACHABLE_CODE=1");
		PublicDefinitions.Add("GRPC_ALLOW_EXCEPTIONS=0");
		PublicDefinitions.Add("PROTOBUF_ENABLE_DEBUG_LOGGING_MAY_LEAK_PII=0");
		PublicDefinitions.Add("GOOGLE_PROTOBUF_INTERNAL_DONATE_STEAL_INLINE=0");

		PublicSystemIncludePaths.Add(Path.Combine(ModuleDirectory, "Includes"));

		if (Target.Platform != UnrealTargetPlatform.Win64)
		{
			throw new BuildException("TwinGrpc currently supports Win64 only.");
		}

		string LibrariesDirectory = Path.Combine(ModuleDirectory, "Libraries", "Windows");
		string BinariesDirectory = Path.Combine(ModuleDirectory, "Binaries", "Windows");

		// gRPC, Protobuf and Abseil keep global state, so a process must hold exactly one copy.
		// Modular builds (editor, development game) share the DLL; monolithic builds link the static libraries.
		bool bUseSharedLibrary = Target.LinkType != TargetLinkType.Monolithic;
		PublicDefinitions.Add("TWIN_GRPC_IS_SHARED_LIBRARY=" + (bUseSharedLibrary ? "1" : "0"));

		if (bUseSharedLibrary)
		{
			string ImportLibrary = Path.Combine(LibrariesDirectory, SharedLibraryName + ".lib");
			string SharedLibrary = Path.Combine(BinariesDirectory, SharedLibraryName + ".dll");
			foreach (string RequiredFile in new[] { ImportLibrary, SharedLibrary })
			{
				if (!File.Exists(RequiredFile))
				{
					throw new BuildException("{0} is missing. Run Plugins/TwinCore/Scripts/sync_third_party.py.", RequiredFile);
				}
			}
			PublicAdditionalLibraries.Add(ImportLibrary);
			// Generated code references exported protobuf data (e.g. fixed_address_empty_string),
			// which must be declared __declspec(dllimport) to link against the DLL.
			PublicDefinitions.Add("PROTOBUF_USE_DLLS=1");
			// Copy the DLL next to the module binaries so the loader finds it when the module loads.
			RuntimeDependencies.Add("$(BinaryOutputDir)/" + SharedLibraryName + ".dll", SharedLibrary);
		}
		else
		{
			int NumStaticLibraries = 0;
			if (Directory.Exists(LibrariesDirectory))
			{
				foreach (string StaticLibrary in Directory.EnumerateFiles(LibrariesDirectory, "*.lib"))
				{
					if (Path.GetFileNameWithoutExtension(StaticLibrary) != SharedLibraryName)
					{
						PublicAdditionalLibraries.Add(StaticLibrary);
						++NumStaticLibraries;
					}
				}
			}
			if (NumStaticLibraries == 0)
			{
				throw new BuildException("No gRPC static libraries in {0}. Run Plugins/TwinCore/Scripts/sync_third_party.py.", LibrariesDirectory);
			}
		}

		AddEngineThirdPartyPrivateStaticDependencies(Target, "OpenSSL");
		AddEngineThirdPartyPrivateStaticDependencies(Target, "zlib");
	}
}
