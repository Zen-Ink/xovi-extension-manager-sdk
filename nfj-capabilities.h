#ifndef NFJ_CAPABILITIES_H
#define NFJ_CAPABILITIES_H

#include <cstdlib>
#include <sys/stat.h>

// Presentation/injection hints only. Never use these files as API authority.
// The session/route owners publish the files; the launcher supplies their paths.
// No cache, Qt application, network request or file write is needed at startup.
namespace NfjCapabilities {
inline bool markerPresent(const char *environmentName) {
    const char *path = std::getenv(environmentName);
    struct stat info {};
    return path && path[0] == '/' && ::stat(path, &info) == 0 && S_ISREG(info.st_mode);
}

inline bool serviceLoginPresent() {
    return markerPresent("NFJ_SERVICE_LOGIN_MARKER");
}

inline bool nfjSyncPresent() {
    return markerPresent("NFJ_SYNC_MARKER");
}
}

#endif
