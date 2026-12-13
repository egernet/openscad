#pragma once

#include <cstddef>
#include <memory>

#include "glview/OffscreenContext.h"

// OpenGL ES 3 context provided by ANGLE (on Metal on macOS). See glview/angle/ANGLE.h.
std::shared_ptr<OffscreenContext> CreateOffscreenContextANGLE(size_t width, size_t height);
