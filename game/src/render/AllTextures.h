#pragma once

struct ID3D11Device;
struct ID3D11ShaderResourceView;

namespace gc {

bool CreateAllTextures(ID3D11Device* device, ID3D11ShaderResourceView** textureView);

} // namespace gc
