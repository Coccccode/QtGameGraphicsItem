#include "log.h"

bool Log::s_enabled = true;

Log::Log() = default;

void Log::setEnabled(bool enabled)
{
    s_enabled = enabled;
}

bool Log::isEnabled()
{
    return s_enabled;
}
