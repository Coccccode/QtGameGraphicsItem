#include "log.h"

std::atomic<bool> Log::s_enabled{true};

Log::Log() = default;

void Log::setEnabled(bool enabled)
{
    s_enabled.store(enabled, std::memory_order_relaxed);
}

bool Log::isEnabled()
{
    return s_enabled.load(std::memory_order_relaxed);
}
