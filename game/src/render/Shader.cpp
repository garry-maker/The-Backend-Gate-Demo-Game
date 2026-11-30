#include "Shader.h"

#include <d3dcompiler.h>
#include <windows.h>
#include <cstring>

namespace gc {

bool CompileShader(const char* source, const char* sourceName, const char* entryPoint,
                   const char* target, ID3DBlob** compiledShader) {
    if (!source || !sourceName || !entryPoint || !target || !compiledShader) return false;
    *compiledShader = nullptr;

    ID3DBlob* errors = nullptr;
    const HRESULT result = D3DCompile(source, std::strlen(source), sourceName, nullptr, nullptr,
                                      entryPoint, target, 0, 0, compiledShader, &errors);
    if (errors) {
        if (FAILED(result)) {
            OutputDebugStringA(static_cast<const char*>(errors->GetBufferPointer()));
        }
        errors->Release();
    }
    return SUCCEEDED(result);
}

} // namespace gc
