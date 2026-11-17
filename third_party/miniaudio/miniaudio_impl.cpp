// The miniaudio implementation, compiled once. Third-party code: warnings are disabled for this file
// only (CMakeLists.txt), -Werror stays on for ours. Decoding/encoding/engine are not needed.
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MINIAUDIO_IMPLEMENTATION
#include "third_party/miniaudio/miniaudio.h"
