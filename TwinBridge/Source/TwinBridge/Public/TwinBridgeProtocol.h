#pragma once

#include "CoreMinimal.h"

namespace TwinBridge
{
	/** Twin Bridge protocol version. Must match PROTOCOL_VERSION in twin_common.bridge (Python). */
	inline constexpr uint32 ProtocolVersion = 1;

	inline constexpr int32 DefaultPort = 50051;
	inline constexpr const TCHAR* DefaultAddress = TEXT("127.0.0.1");
}
