// Single translation unit that contains the miniaudio implementation.
// The header is included through a SYSTEM include directory, so its warnings stay out of our
// build; unrelated #pragma GCC diagnostic lines here would not suppress anything anyway.
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_ENGINE
#define MA_NO_NODE_GRAPH
#define MA_NO_RESOURCE_MANAGER
#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio.h>
