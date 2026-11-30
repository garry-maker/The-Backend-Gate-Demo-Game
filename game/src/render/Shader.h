#pragma once

#include <d3dcommon.h>

namespace gc {

bool CompileShader(const char* source, const char* sourceName, const char* entryPoint,
                   const char* target, ID3DBlob** compiledShader);

} // namespace gc
