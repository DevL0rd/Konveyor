#pragma once

#include <KConfig>
#include <kconfig_version.h>

namespace Konveyor::Config
{

inline bool flushConfig(KConfig &config)
{
#if KCONFIG_VERSION >= 0x62100
    return config.syncNow();
#else
    return config.sync();
#endif
}

}
