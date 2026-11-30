#pragma once

// The types most engine and game code uses. Include this instead of listing each header

#include "CoreTypes.h"

#include "Containers/Array.h"
#include "Containers/ArrayView.h"
#include "Containers/Map.h"
#include "Containers/Set.h"
#include "Containers/StaticArray.h"

#include "Strings/Char.h"
#include "Strings/String.h"
#include "Strings/StringView.h"

#include "Templates/Function.h"
#include "Templates/Optional.h"
#include "Templates/SharedPtr.h"
#include "Templates/UniquePtr.h"
#include "Templates/Utility.h"

#include "Misc/Check.h"
#include "Misc/Guid.h"
#include "Misc/Result.h"

#include "Logging/Log.h"
#include "Profiling/Trace.h"

#include "Threading/Atomic.h"
#include "Threading/Mutex.h"

#include "Math/Color.h"
#include "Math/Quat.h"
#include "Math/Math.h"
#include "Math/RandomStream.h"
#include "Math/Rotator.h"
#include "Math/Transform.h"
#include "Math/Vector.h"
#include "Math/Vector2.h"
