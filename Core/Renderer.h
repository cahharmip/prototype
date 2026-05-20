#include "../../Types.h"

class Camera;

class Renderer 
{
public:
	void SetupRenderPipeline(ID3D11Device* device, ID3D11DeviceContext* context);
	void CreateVertice(ID3D11DeviceContext* context);
	void CreateCube(ID3D11DeviceContext* context);
	void Update(ID3D11DeviceContext* context, UINT width, UINT height, Camera& camera);
	void Draw(ID3D11DeviceContext* context);
private:
	Microsoft::WRL::ComPtr<ID3D11VertexShader> pVS = nullptr; //vertex shader
	Microsoft::WRL::ComPtr<ID3D11PixelShader> pPS = nullptr; // pixel shader
	Microsoft::WRL::ComPtr<ID3D11InputLayout> pLayout = nullptr; // input layout
	Microsoft::WRL::ComPtr<ID3D11Buffer> pVBuffer; // vertex buffer
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pIBuffer; // index buffer
	Microsoft::WRL::ComPtr<ID3D11Buffer> m_pCBuffer; // constant buffer
	UINT m_indicesCount = 0;
};
