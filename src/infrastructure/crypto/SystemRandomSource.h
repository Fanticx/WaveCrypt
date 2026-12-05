#pragma once

#include "application/ports/IRandomSource.h"

namespace infrastructure {

class SystemRandomSource final : public application::IRandomSource {
public:
    bool fill(uint8_t* destination, size_t length) const override;
};

}
