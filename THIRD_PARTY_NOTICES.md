# Third-Party Notices

## TempoThirdParty — prebuilt gRPC for Unreal Engine

- Source: https://github.com/tempo-sim/TempoThirdParty (release `v0.18`, asset `TempoThirdParty-gRPC-Windows-v0.18.tar.gz`)
- License: Apache License 2.0 — https://www.apache.org/licenses/LICENSE-2.0
- Copyright Tempo Simulation, LLC
- Not committed to this repository. `Scripts/sync_third_party.py` downloads it and verifies the SHA-256 digest published by GitHub.

The archive bundles these upstream libraries (Protobuf namespace renamed to `protobuf_tempo` by TempoThirdParty):

| Library | Version | License |
| :--- | :--- | :--- |
| gRPC | 1.62.0 | Apache License 2.0 |
| Protocol Buffers | 25.1 | BSD 3-Clause |
| Abseil | (bundled) | Apache License 2.0 |
| RE2 | (bundled) | BSD 3-Clause |

## Tempo — module rules

- `TwinBridge/Source/ThirdParty/TwinGrpc/TwinGrpc.Build.cs` is adapted from Tempo's `gRPC.Build.cs` (https://github.com/tempo-sim/Tempo), Copyright Tempo Simulation, LLC, Apache License 2.0.
- Changes:
  - Module renamed to `TwinGrpc`
  - Win64 only
  - The shared library is copied next to the module binaries
  - `PROTOBUF_USE_DLLS` defined for DLL linking
  - Error messages point to Twin Core's sync script
