#pragma once

#include "Core/Profiling/Libraries/LTraceLibrary.h"

// Times the scope it lives in, as a zone named Name
class MTraceScope final
{
public: // Functions
    /** Begins the zone Name */
    explicit MTraceScope(const char* Name) { LTraceLibrary::BeginZone(Name); }

    /** Ends the zone */
    ~MTraceScope() { LTraceLibrary::EndZone(); }

    MTraceScope(const MTraceScope&) = delete;
    MTraceScope& operator=(const MTraceScope&) = delete;
};

#define ENGINE_TRACE_JOIN_INNER(First, Second) First##Second
#define ENGINE_TRACE_JOIN(First, Second) ENGINE_TRACE_JOIN_INNER(First, Second)

#if ENGINE_BUILD_SHIPPING
    #define ENGINE_TRACE_SCOPE(Name)
    #define ENGINE_TRACE_SCOPE_TEXT(Text)
#else
    /** Times the rest of the scope as a zone. Name must be a string literal */
    #define ENGINE_TRACE_SCOPE(Name) const MTraceScope ENGINE_TRACE_JOIN(TraceScope, __LINE__)(Name "")

    /** Times the rest of the scope as a zone named Text, which may be made at runtime, such as the id of a panel */
    #define ENGINE_TRACE_SCOPE_TEXT(Text) const MTraceScope ENGINE_TRACE_JOIN(TraceScope, __LINE__)(LTraceLibrary::KeepName(Text))
#endif
