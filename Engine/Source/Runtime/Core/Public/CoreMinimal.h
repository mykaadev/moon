#pragma once

// The types most engine and game code uses. Include this instead of listing each header

#include "CoreTypes.h"

#include "Containers/TArray.h"
#include "Containers/TArrayView.h"
#include "Containers/TMap.h"
#include "Containers/TSet.h"
#include "Containers/TStaticArray.h"

#include "Strings/FChar.h"
#include "Strings/FString.h"
#include "Strings/FStringView.h"

#include "Templates/TFunction.h"
#include "Templates/TOptional.h"
#include "Templates/TSharedPtr.h"
#include "Templates/TUniquePtr.h"
#include "Templates/Utility.h"

#include "Misc/FCheck.h"
#include "Misc/FGuid.h"
#include "Misc/TResult.h"

#include "Logging/FLog.h"
#include "Profiling/FTrace.h"

#include "Threading/TAtomic.h"
#include "Threading/MMutex.h"

#include "Math/FColor.h"
#include "Math/FQuat.h"
#include "Math/FMath.h"
#include "Math/MRandomStream.h"
#include "Math/FRotator.h"
#include "Math/FTransform.h"
#include "Math/FVector.h"
#include "Math/FVector2.h"
