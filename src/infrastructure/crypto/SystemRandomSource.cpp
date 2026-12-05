#include "infrastructure/crypto/SystemRandomSource.h"

#include <windows.h>
#include <bcrypt.h>

namespace infrastructure {

bool SystemRandomSource::fill(uint8_t* destination, size_t length) const {
    if (!destination || length == 0) return false;

    const NTSTATUS status = BCryptGenRandom(
        nullptr, destination, static_cast<ULONG>(length),
        BCRYPT_USE_SYSTEM_PREFERRED_RNG);

    return status == 0;
}

}
