// Includes miniaudio.h as a system header so its declarations don't trip our -Wpedantic -Werror.
#pragma once
#pragma GCC system_header
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#include "third_party/miniaudio/miniaudio.h"
