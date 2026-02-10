// This file exists solely to compile the miniaudio implementation
// DO NOT include MINIAUDIO_IMPLEMENTATION in any other file!

#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

// That's it! This compiles the entire miniaudio library.
// All other files just #include "miniaudio.h" WITHOUT the define.
