#include "rendering/render_d3d11.hpp"
#include <DirectXTex.h>
#include <core/engine.hpp>
#include <resources/resource_manager.hpp>
#include <core/scene.hpp>
#include <core/components.hpp>

#pragma comment(lib, "DirectXTex.lib")

#define LIGHT_SIZE 4096
#define DIRECTIONAL_LIGHT_SIZE 4096

using namespace clvr;
using Dir = ResourceManager::Directory;

DirectX2D::DirectX2D()
{
	m_swapChain = nullptr;
	m_device = nullptr;
	m_deviceContext = nullptr;
	m_renderTargetView = nullptr;
	m_rasterState = nullptr;
	m_shaderManager = nullptr;
	m_spriteBatcher = nullptr;
	m_pointSampler = nullptr;
	m_linearSampler = nullptr;
	m_linearClampSampler = nullptr;
	m_textureAtlas = nullptr;
	m_framebuffer = nullptr;
	m_occluderMaskFramebuffer = nullptr;
	for (int i = 0; i < MAX_LIGHTS; ++i) {
		m_occlusionFramebuffers[i] = nullptr;
	}
	m_lightFramebuffer = nullptr;
	m_postFramebuffer = nullptr;
	m_letterboxFramebuffer = nullptr;
	m_finalFramebuffer = nullptr;
	m_idFramebuffer = nullptr;
	m_fullscreenQuadIB = nullptr;
	m_fullscreenQuadVB = nullptr;
	m_debugLineVB = nullptr;
	m_idStagingTexture = nullptr;
}

DirectX2D::~DirectX2D()
{
}

bool DirectX2D::Initialize(int screenWidth, int screenHeight, bool vsync, bool fullscreen)
{
	HRESULT result;
	IDXGIFactory* factory;
	IDXGIAdapter* adapter;
	IDXGIOutput* adapterOutput;
	unsigned int numModes, i, numerator, denominator;
	unsigned long long stringLength;
	DXGI_MODE_DESC* displayModeList;
	DXGI_ADAPTER_DESC adapterDesc;
	int error;
	DXGI_SWAP_CHAIN_DESC swapChainDesc;
	D3D_FEATURE_LEVEL featureLevel;
	ID3D11Texture2D* backBufferPtr;
	D3D11_RASTERIZER_DESC rasterDesc;

	// Get the refresh rate of the monitor that matches the screen width and height provided.

	// Store the vsync setting.
	m_vsyncEnabled = vsync;

	// Create a DirectX graphics interface factory.
	result = CreateDXGIFactory(__uuidof(IDXGIFactory), (void**)&factory);
	if (FAILED(result))
	{
		return false;
	}

	// Use the factory to create an adapter for the primary graphics interface (video card).
	result = factory->EnumAdapters(0, &adapter);
	if (FAILED(result))
	{
		return false;
	}

	// Enumerate the primary adapter output (monitor).
	result = adapter->EnumOutputs(0, &adapterOutput);
	if (FAILED(result))
	{
		return false;
	}

	// Get the number of modes that fit the DXGI_FORMAT_R8G8B8A8_UNORM display format for the adapter output (monitor).
	result = adapterOutput->GetDisplayModeList(DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_ENUM_MODES_INTERLACED, &numModes, NULL);
	if (FAILED(result))
	{
		return false;
	}

	// Create a list to hold all the possible display modes for this monitor/video card combination.
	displayModeList = new DXGI_MODE_DESC[numModes];
	if (!displayModeList)
	{
		return false;
	}

	// Now fill the display mode list structures.
	result = adapterOutput->GetDisplayModeList(DXGI_FORMAT_R8G8B8A8_UNORM, DXGI_ENUM_MODES_INTERLACED, &numModes, displayModeList);
	if (FAILED(result))
	{
		return false;
	}

	// Now go through all the display modes and find the one that matches the screen width and height.
	// When a match is found store the numerator and denominator of the refresh rate for that monitor.
	for (i = 0; i < numModes; i++)
	{
		if (displayModeList[i].Width == (unsigned int)screenWidth)
		{
			if (displayModeList[i].Height == (unsigned int)screenHeight)
			{
				m_aspectRatio = (float)screenWidth / (float)screenHeight;
				numerator = displayModeList[i].RefreshRate.Numerator;
				denominator = displayModeList[i].RefreshRate.Denominator;
			}
		}
	}

	// Get the adapter (video card) description.
	result = adapter->GetDesc(&adapterDesc);
	if (FAILED(result))
	{
		return false;
	}

	// Store the dedicated video card memory in megabytes.
	m_videoCardMemory = (int)(adapterDesc.DedicatedVideoMemory / 1024 / 1024);

	// Convert the name of the video card to a character array and store it.
	error = wcstombs_s(&stringLength, m_videoCardDescription, 128, adapterDesc.Description, 128);
	if (error != 0)
	{
		return false;
	}

	// Release the display mode list.
	delete[] displayModeList;
	displayModeList = nullptr;

	// Release the adapter output.
	adapterOutput->Release();
	adapterOutput = nullptr;

	// Release the adapter.
	adapter->Release();
	adapter = nullptr;

	// Release the factory.
	factory->Release();
	factory = nullptr;

	// Initialize the swap chain description.
	ZeroMemory(&swapChainDesc, sizeof(swapChainDesc));

	// Set to a single back buffer.
	swapChainDesc.BufferCount = 1;

	// Set the width and height of the back buffer.
	swapChainDesc.BufferDesc.Width = screenWidth;
	swapChainDesc.BufferDesc.Height = screenHeight;

	// Set regular 32-bit surface for the back buffer.
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;

	// Set the refresh rate of the back buffer.
	if (m_vsyncEnabled)
	{
		swapChainDesc.BufferDesc.RefreshRate.Numerator = numerator;
		swapChainDesc.BufferDesc.RefreshRate.Denominator = denominator;
	}
	else
	{
		swapChainDesc.BufferDesc.RefreshRate.Numerator = 0;
		swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
	}

	// Set the usage of the back buffer.
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;

	// Set the handle for the window to render to.
	swapChainDesc.OutputWindow = Engine.GetWindow()->GetHWND();

	// Turn multisampling off.
	swapChainDesc.SampleDesc.Count = 1;
	swapChainDesc.SampleDesc.Quality = 0;

	// Set to full screen or windowed mode.
	if (fullscreen)
	{
		swapChainDesc.Windowed = false;
	}
	else
	{
		swapChainDesc.Windowed = true;
	}

	m_isFullscreen = fullscreen;

	// Set the scan line ordering and scaling to unspecified.
	swapChainDesc.BufferDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
	swapChainDesc.BufferDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;

	// Discard the back buffer contents after presenting.
	swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

	// Don't set the advanced flags.
	swapChainDesc.Flags = 0;

	// Set the feature level to DirectX 11.
	featureLevel = D3D_FEATURE_LEVEL_11_0;

	// Create the swap chain, Direct3D device, and Direct3D device context.
	result = D3D11CreateDeviceAndSwapChain(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, &featureLevel, 1,
		D3D11_SDK_VERSION, &swapChainDesc, &m_swapChain, &m_device, NULL, &m_deviceContext);
	if (FAILED(result))
	{
		return false;
	}

	// Create and initialize the ShaderManager owned by this renderer.
	// Use a unique_ptr to enforce single ownership and avoid dangling raw pointers.
	try {
		m_shaderManager = std::make_unique<ShaderManager>();
		m_shaderManager.get()->Initialize(m_device, Engine.GetWindow()->GetHWND());
	}
	catch (const std::exception&)
	{
		// If allocation or initialization fails, fail renderer initialization.
		OutputDebugStringA("DirectX2D::Initialize: failed to create ShaderManager\n");
		return false;
	}

	// Get the pointer to the back buffer.
	result = m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&backBufferPtr);
	if (FAILED(result))
	{
		return false;
	}

	// Create the render target view with the back buffer pointer.
	result = m_device->CreateRenderTargetView(backBufferPtr, NULL, &m_renderTargetView);
	if (FAILED(result))
	{
		return false;
	}

	// Release pointer to the back buffer as we no longer need it.
	backBufferPtr->Release();
	backBufferPtr = nullptr;

	// Bind the render target view and depth stencil buffer to the output render pipeline.
	// nullptr means we don't have a depth stencil buffer, which is the case for a 2D renderer
	m_deviceContext->OMSetRenderTargets(1, &m_renderTargetView, nullptr);

	// Setup the raster description which will determine how and what polygons will be drawn.
	rasterDesc.AntialiasedLineEnable = false;
	rasterDesc.CullMode = D3D11_CULL_NONE;
	rasterDesc.DepthBias = 0;
	rasterDesc.DepthBiasClamp = 0.0f;
	rasterDesc.DepthClipEnable = true;
	rasterDesc.FillMode = D3D11_FILL_SOLID;
	rasterDesc.FrontCounterClockwise = false;
	rasterDesc.MultisampleEnable = false;
	rasterDesc.ScissorEnable = false;
	rasterDesc.SlopeScaledDepthBias = 0.0f;

	// Create the rasterizer state from the description we just filled out.
	result = m_device->CreateRasterizerState(&rasterDesc, &m_rasterState);
	if (FAILED(result))
	{
		return false;
	}

	// Now set the rasterizer state.
	m_deviceContext->RSSetState(m_rasterState);

	D3D11_BLEND_DESC blendDesc = {};
	blendDesc.RenderTarget[0].BlendEnable = TRUE;
	blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
	blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

	ID3D11BlendState* blendState = nullptr;
	result = m_device->CreateBlendState(&blendDesc, &blendState);
	if (FAILED(result))
		return false;

	float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	m_deviceContext->OMSetBlendState(blendState, blendFactor, 0xFFFFFFFF);
	blendState->Release();

	D3D11_SAMPLER_DESC samplerDesc = {};
	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	samplerDesc.BorderColor[0] = 1.0f;
	samplerDesc.BorderColor[1] = 1.0f;
	samplerDesc.BorderColor[2] = 1.0f;
	samplerDesc.BorderColor[3] = 1.0f;
	samplerDesc.ComparisonFunc = D3D11_COMPARISON_NEVER;
	samplerDesc.MinLOD = 0;
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

	result = m_device->CreateSamplerState(&samplerDesc, &m_pointSampler);
	if (FAILED(result))
		return false;

	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;

	result = m_device->CreateSamplerState(&samplerDesc, &m_linearSampler);
	if (FAILED(result))
		return false;

	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;

	result = m_device->CreateSamplerState(&samplerDesc, &m_linearClampSampler);
	if (FAILED(result))
		return false;

	// Setup the viewport for rendering.
	m_viewport.Width = (float)screenWidth;
	m_viewport.Height = (float)screenHeight;
	m_viewport.MinDepth = 0.0f;
	m_viewport.MaxDepth = 1.0f;
	m_viewport.TopLeftX = 0.0f;
	m_viewport.TopLeftY = 0.0f;

	// Create the viewport.
	m_deviceContext->RSSetViewports(1, &m_viewport);

	m_gameCamera = Camera();
	m_gameCamera.viewportWidth = m_viewport.Width;
	m_gameCamera.viewportHeight = m_viewport.Height;
	m_gameCamera.nearZ = m_viewport.MinDepth;
	m_gameCamera.farZ = m_viewport.MaxDepth;

#ifdef CLOVER_EDITOR
	m_editorCamera = Camera();
	m_editorCamera.viewportWidth = m_viewport.Width;
	m_editorCamera.viewportHeight = m_viewport.Height;
	m_editorCamera.nearZ = m_viewport.MinDepth;
	m_editorCamera.farZ = m_viewport.MaxDepth;
#endif

	ResourceManager* resManager = Engine.GetResourceManager();
	LoadShader("default",
		resManager->GetPath(Dir::SharedAssets, "shaders/color.vs.hlsl"),
		resManager->GetPath(Dir::SharedAssets, "shaders/color.ps.hlsl"));
	LoadShader("light",
		resManager->GetPath(Dir::SharedAssets, "shaders/post.vs.hlsl"),
		resManager->GetPath(Dir::SharedAssets, "shaders/light.ps.hlsl"));
	LoadShader("composite",
		resManager->GetPath(Dir::SharedAssets, "shaders/post.vs.hlsl"),
		resManager->GetPath(Dir::SharedAssets, "shaders/composite.ps.hlsl"));
	LoadShader("passthrough", 
		resManager->GetPath(Dir::SharedAssets, "shaders/post.vs.hlsl"), 
		resManager->GetPath(Dir::SharedAssets, "shaders/post.ps.hlsl"));
	LoadShader("occlusion", 
		resManager->GetPath(Dir::SharedAssets, "shaders/occlusion.vs.hlsl"), 
		resManager->GetPath(Dir::SharedAssets, "shaders/occlusion.ps.hlsl"));
	LoadShader("shadow_map_directional", 
		resManager->GetPath(Dir::SharedAssets, "shaders/post.vs.hlsl"), 
		resManager->GetPath(Dir::SharedAssets, "shaders/shadow_map_directional.ps.hlsl"));
	LoadShader("shadow_map_point", 
		resManager->GetPath(Dir::SharedAssets, "shaders/post.vs.hlsl"), 
		resManager->GetPath(Dir::SharedAssets, "shaders/shadow_map_point.ps.hlsl"));
	LoadShader("letterbox", 
		resManager->GetPath(Dir::SharedAssets, "shaders/post.vs.hlsl"), 
		resManager->GetPath(Dir::SharedAssets, "shaders/letterbox.ps.hlsl"));
	LoadShader("id_pick", 
		resManager->GetPath(Dir::SharedAssets, "shaders/id_pick.vs.hlsl"), 
		resManager->GetPath(Dir::SharedAssets, "shaders/id_pick.ps.hlsl"));
	LoadShader("debug_line",
		resManager->GetPath(Dir::SharedAssets, "shaders/color.vs.hlsl"),
		resManager->GetPath(Dir::SharedAssets, "shaders/debug_line.ps.hlsl"));


	m_shaderManager.get()->SetPostProcessShader(L"passthrough");

	m_framebuffer = new Framebuffer();
	result = m_framebuffer->Initialize(m_device, screenWidth, screenHeight);
	if (!result)
	{
		MessageBox(Engine.GetWindow()->GetHWND(), L"Could not initialize the framebuffer", L"Error", MB_OK);
		return false;
	}

	m_occluderMaskFramebuffer = new Framebuffer();
	result = m_occluderMaskFramebuffer->Initialize(m_device, screenWidth, screenHeight);
	if (!result)
	{
		MessageBox(Engine.GetWindow()->GetHWND(), L"Could not initialize the occluder mask framebuffer", L"Error", MB_OK);
		return false;
	}

	int lightSize = LIGHT_SIZE;

	m_shadowMapSingleFb = new Framebuffer();
	result = m_shadowMapSingleFb->Initialize(m_device, lightSize, MAX_LIGHTS);
	if (!result)
	{
		MessageBox(Engine.GetWindow()->GetHWND(), L"Could not initialize the single shadow map framebuffer", L"Error", MB_OK);
		return false;
	}

	for (int i = 0; i < MAX_LIGHTS; i++) {
		m_occlusionFramebuffers[i] = new Framebuffer();
		Framebuffer* fbo = m_occlusionFramebuffers[i];
		result = fbo->Initialize(m_device, lightSize, lightSize);
		if (!result)
		{
			MessageBox(Engine.GetWindow()->GetHWND(), L"Could not initialize occlusion framebuffers", L"Error", MB_OK);
			return false;
		}
	}

	m_lightFramebuffer = new Framebuffer();
	result = m_lightFramebuffer->Initialize(m_device, screenWidth, screenHeight, DXGI_FORMAT_R16G16B16A16_FLOAT);
	if (!result)
	{
		MessageBox(Engine.GetWindow()->GetHWND(), L"Could not initialize light framebuffer", L"Error", MB_OK);
		return false;
	}

	m_postFramebuffer = new Framebuffer();
	result = m_postFramebuffer->Initialize(m_device, screenWidth, screenHeight);
	if (!result)
	{
		MessageBox(Engine.GetWindow()->GetHWND(), L"Could not initialize post processing framebuffer", L"Error", MB_OK);
		return false;
	}

	m_letterboxFramebuffer = new Framebuffer();
	result = m_letterboxFramebuffer->Initialize(m_device, screenWidth, screenHeight);
	if (!result)
	{
		MessageBox(Engine.GetWindow()->GetHWND(), L"Could not initialize letterbox framebuffer", L"Error", MB_OK);
		return false;
	}

	m_finalFramebuffer = new Framebuffer();
	result = m_finalFramebuffer->Initialize(m_device, screenWidth, screenHeight);
	if (!result)
	{
		MessageBox(Engine.GetWindow()->GetHWND(), L"Could not initialize final framebuffer", L"Error", MB_OK);
		return false;
	}

	m_idFramebuffer = new Framebuffer();
	result = m_idFramebuffer->Initialize(m_device, screenWidth, screenHeight);
	if (!result)
	{
		MessageBox(Engine.GetWindow()->GetHWND(), L"Could not initialize ID framebuffer", L"Error", MB_OK);
		return false;
	}

	D3D11_TEXTURE2D_DESC stagingDesc = {};
	stagingDesc.Width = 1;              // only ever reading a single pixel at a time
	stagingDesc.Height = 1;
	stagingDesc.MipLevels = 1;
	stagingDesc.ArraySize = 1;
	stagingDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM; // matches m_idFramebuffer's format
	stagingDesc.SampleDesc.Count = 1;
	stagingDesc.Usage = D3D11_USAGE_STAGING;
	stagingDesc.BindFlags = 0;                        // staging resources can't bind to the pipeline at all
	stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

	result = m_device->CreateTexture2D(&stagingDesc, nullptr, &m_idStagingTexture);
	if (FAILED(result))
	{
		MessageBox(Engine.GetWindow()->GetHWND(), L"Could not initialize ID staging texture", L"Error", MB_OK);
		return false;
	}

	InitializeQuadBuffers();

	m_spriteBatcher = new SpriteBatcher();
	result = m_spriteBatcher->Initialize(m_device, m_deviceContext);
	if (!result)
	{
		MessageBox(Engine.GetWindow()->GetHWND(), L"Could not initialize the sprite batcher", L"Error", MB_OK);
		return false;
	}

	m_textureAtlas = new TextureAtlas();
	if (!m_textureAtlas->Initialize(m_device, m_deviceContext, ATLAS_MAX_SIZE, ATLAS_MAX_SIZE))
		return false;

	m_mvpCb.Init(m_device);
	m_lightCb.Init(m_device);

	return true;
}

bool DirectX2D::InitializeQuadBuffers()
{
	Vertex vertices[] =
	{
		{ XMFLOAT3(-1.0f,  1.0f, 0.5f), XMFLOAT2(0.0f, 0.0f), XMFLOAT4(1,1,1,1) },
		{ XMFLOAT3(1.0f,  1.0f, 0.5f), XMFLOAT2(1.0f, 0.0f), XMFLOAT4(1,1,1,1) },
		{ XMFLOAT3(1.0f, -1.0f, 0.5f), XMFLOAT2(1.0f, 1.0f), XMFLOAT4(1,1,1,1) },
		{ XMFLOAT3(-1.0f, -1.0f, 0.5f), XMFLOAT2(0.0f, 1.0f), XMFLOAT4(1,1,1,1) },
	};

	unsigned int indices[] = { 0, 1, 2, 2, 3, 0 };

	D3D11_BUFFER_DESC vbDesc = {};
	vbDesc.Usage = D3D11_USAGE_DEFAULT;
	vbDesc.ByteWidth = sizeof(Vertex) * 4;
	vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;

	D3D11_SUBRESOURCE_DATA vbData = {};
	vbData.pSysMem = vertices;

	HRESULT result = m_device->CreateBuffer(&vbDesc, &vbData, &m_fullscreenQuadVB);
	if (FAILED(result)) return false;

	D3D11_BUFFER_DESC ibDesc = {};
	ibDesc.Usage = D3D11_USAGE_DEFAULT;
	ibDesc.ByteWidth = sizeof(unsigned int) * 6;
	ibDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

	D3D11_SUBRESOURCE_DATA ibData = {};
	ibData.pSysMem = indices;

	result = m_device->CreateBuffer(&ibDesc, &ibData, &m_fullscreenQuadIB);
	if (FAILED(result)) return false;

	D3D11_BUFFER_DESC unbatchedVBDesc = {};
	unbatchedVBDesc.Usage = D3D11_USAGE_DYNAMIC;
	unbatchedVBDesc.ByteWidth = sizeof(Vertex) * 4;
	unbatchedVBDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	unbatchedVBDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	result = m_device->CreateBuffer(&unbatchedVBDesc, nullptr, &m_unbatchedQuadVB);
	if (FAILED(result)) return false;

	D3D11_BUFFER_DESC lineDesc = {};
	lineDesc.Usage = D3D11_USAGE_DYNAMIC;
	lineDesc.ByteWidth = sizeof(Vertex) * kMaxDebugVerts;
	lineDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	lineDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	result = m_device->CreateBuffer(&lineDesc, nullptr, &m_debugLineVB);
	if (FAILED(result)) return false;

	return true;
}

void DirectX2D::Shutdown()
{
	// Before shutting down set to windowed mode or when you release the swap chain it will throw an exception.
	if (m_swapChain)
	{
		m_swapChain->SetFullscreenState(false, NULL);
	}

	if (m_linearClampSampler)
	{
		m_linearClampSampler->Release();
		m_linearClampSampler = nullptr;
	}

	if (m_linearSampler)
	{
		m_linearSampler->Release();
		m_linearSampler = nullptr;
	}

	if (m_pointSampler)
	{
		m_pointSampler->Release();
		m_pointSampler = nullptr;
	}

	if (m_textureAtlas)
	{
		m_textureAtlas->Shutdown();
		delete m_textureAtlas;
		m_textureAtlas = nullptr;
	}

	if (m_spriteBatcher)
	{
		m_spriteBatcher->Shutdown();
		delete m_spriteBatcher;
		m_spriteBatcher = nullptr;
	}

	if (m_fullscreenQuadVB) { m_fullscreenQuadVB->Release(); m_fullscreenQuadVB = nullptr; }
	if (m_fullscreenQuadIB) { m_fullscreenQuadIB->Release(); m_fullscreenQuadIB = nullptr; }

	if (m_idStagingTexture) { m_idStagingTexture->Release(); m_idStagingTexture = nullptr; }

	if (m_idFramebuffer)
	{
		m_idFramebuffer->Shutdown();
		delete m_idFramebuffer;
		m_idFramebuffer = nullptr;
	}

	if (m_finalFramebuffer)
	{
		m_finalFramebuffer->Shutdown();
		delete m_finalFramebuffer;
		m_finalFramebuffer = nullptr;
	}

	if (m_postFramebuffer)
	{
		m_postFramebuffer->Shutdown();
		delete m_postFramebuffer;
		m_postFramebuffer = nullptr;
	}

	if (m_letterboxFramebuffer)
	{
		m_letterboxFramebuffer->Shutdown();
		delete m_letterboxFramebuffer;
		m_letterboxFramebuffer = nullptr;
	}

	if (m_lightFramebuffer)
	{
		m_lightFramebuffer->Shutdown();
		delete m_lightFramebuffer;
		m_lightFramebuffer = nullptr;
	}

	if (m_shadowMapSingleFb)
	{
		m_shadowMapSingleFb->Shutdown();
		delete m_shadowMapSingleFb;
		m_shadowMapSingleFb = nullptr;
	}

	for (int i = 0; i < MAX_LIGHTS; i++)
	{
		if (m_occlusionFramebuffers[i])
		{
			m_occlusionFramebuffers[i]->Shutdown();
			delete m_occlusionFramebuffers[i];
			m_occlusionFramebuffers[i] = nullptr;
		}
	}

	if (m_occluderMaskFramebuffer)
	{
		m_occluderMaskFramebuffer->Shutdown();
		delete m_occluderMaskFramebuffer;
		m_occluderMaskFramebuffer = nullptr;
	}

	if (m_framebuffer)
	{
		m_framebuffer->Shutdown();
		delete m_framebuffer;
		m_framebuffer = nullptr;
	}

	if (m_shaderManager.get())
	{
		m_shaderManager.get()->Shutdown();
		m_shaderManager.reset();
		m_shaderManager = nullptr;
	}

	if (m_rasterState)
	{
		m_rasterState->Release();
		m_rasterState = nullptr;
	}
	if (m_renderTargetView)
	{
		m_renderTargetView->Release();
		m_renderTargetView = nullptr;
	}
	if (m_deviceContext)
	{
		m_deviceContext->Release();
		m_deviceContext = nullptr;
	}
	if (m_device)
	{
		m_device->Release();
		m_device = nullptr;
	}
	if (m_swapChain)
	{
		m_swapChain->Release();
		m_swapChain = nullptr;
	}
}

void DirectX2D::BeginScene(float red, float green, float blue, float alpha)
{
	float clearColor[4];
	// Setup the color to clear the buffer to.
	clearColor[0] = red;
	clearColor[1] = green;
	clearColor[2] = blue;
	clearColor[3] = alpha;

	m_framebuffer->Bind(m_deviceContext);
	m_deviceContext->ClearRenderTargetView(m_framebuffer->GetRTV(), clearColor);

	m_spriteBatcher->BeginScene();
}

void* DirectX2D::RenderScene()
{
	unsigned int stride = sizeof(Vertex);
	unsigned int offset = 0;

	OcclusionRender();

	m_occluderMaskFramebuffer->Bind(m_deviceContext);
	float maskClear[4] = { 1.0f, 1.0f, 1.0f, 0.0f };
	m_deviceContext->ClearRenderTargetView(m_occluderMaskFramebuffer->GetRTV(), maskClear);

	m_shaderManager.get()->GetShader(L"occlusion")->Bind(m_deviceContext);

	BufferType::MVPBufferType maskMvp = { GetWorldMatrix(), GetViewMatrix(), GetProjectionMatrix() };
	m_mvpCb.Update(m_deviceContext, maskMvp.Transposed());
	m_mvpCb.BindVS(m_deviceContext, 0);
	ID3D11ShaderResourceView* srv = m_textureAtlas->GetSRV();
	m_deviceContext->PSSetShaderResources(0, 1, &srv);
	m_deviceContext->PSSetSamplers(0, 1, &m_pointSampler);
	m_spriteBatcher->DrawOccludersToRT();

	// Render lights to light framebuffer

	m_shaderManager.get()->GetShader(L"light")->Bind(m_deviceContext);

	float color[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	m_lightFramebuffer->Bind(m_deviceContext);
	m_deviceContext->ClearRenderTargetView(m_lightFramebuffer->GetRTV(), color);

	m_lightCb.BindPS(m_deviceContext, 1);

	struct M
	{
		XMMATRIX invViewProjection;
		XMFLOAT2 screenSize;
		float zoomedLightSize;
		float invZoom;
		float directionalLightSize;
		XMFLOAT2 camPosition;
		float _pad;
	};

	float invZoom = 1.f / GetActiveCamera().zoom;

	M invVPData = { XMMatrixTranspose(XMMatrixInverse(nullptr, GetViewMatrix() * GetProjectionMatrix())),
										  XMFLOAT2(m_viewport.Width, m_viewport.Height),
										  static_cast<float>(LIGHT_SIZE) * invZoom,
										  invZoom,
										  static_cast<float>(LIGHT_SIZE) * invZoom,
										  GetActiveCamera().transform.GetWorldPosition(),
										  0.0f
	};
	ConstantBuffer<M> invVPCB;
	invVPCB.Init(m_device);
	invVPCB.Update(m_deviceContext, invVPData);
	invVPCB.BindPS(m_deviceContext, 2);

	ID3D11ShaderResourceView* shadowSrv = m_shadowMapSingleFb->GetSRV();
	m_deviceContext->PSSetShaderResources(0, 1, &shadowSrv);
	ID3D11ShaderResourceView* maskSrv = m_occluderMaskFramebuffer->GetSRV();
	m_deviceContext->PSSetShaderResources(1, 1, &maskSrv);

	m_deviceContext->PSSetSamplers(0, 1, &m_pointSampler);
	m_deviceContext->IASetVertexBuffers(0, 1, &m_fullscreenQuadVB, &stride, &offset);
	m_deviceContext->IASetIndexBuffer(m_fullscreenQuadIB, DXGI_FORMAT_R32_UINT, 0);
	m_deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_deviceContext->DrawIndexed(6, 0, 0);

	// Composite the light framebuffer with the main framebuffer

	m_postFramebuffer->Bind(m_deviceContext);
	m_deviceContext->ClearRenderTargetView(m_postFramebuffer->GetRTV(), color);

	m_shaderManager.get()->GetShader(L"composite")->Bind(m_deviceContext);

	ID3D11ShaderResourceView* srvs[2] = { m_framebuffer->GetSRV(), m_lightFramebuffer->GetSRV() };
	m_deviceContext->PSSetShaderResources(0, 1, &srvs[0]);
	m_deviceContext->PSSetShaderResources(1, 1, &srvs[1]);
	m_deviceContext->PSSetSamplers(0, 1, &m_linearSampler);

	m_deviceContext->IASetVertexBuffers(0, 1, &m_fullscreenQuadVB, &stride, &offset);
	m_deviceContext->IASetIndexBuffer(m_fullscreenQuadIB, DXGI_FORMAT_R32_UINT, 0);
	m_deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_deviceContext->DrawIndexed(6, 0, 0);

	DrawDebugLines();

	m_shaderManager.get()->GetPostProcessShader()->Bind(m_deviceContext);

	m_letterboxFramebuffer->Bind(m_deviceContext);
	m_deviceContext->ClearRenderTargetView(m_letterboxFramebuffer->GetRTV(), color);

	if (debugBool)
		srv = m_idFramebuffer->GetSRV();
	else
		srv = m_postFramebuffer->GetSRV();
	m_deviceContext->PSSetShaderResources(0, 1, &srv);
	m_deviceContext->PSSetSamplers(0, 1, &m_pointSampler);

	// Draw fullscreen quad
	m_deviceContext->IASetVertexBuffers(0, 1, &m_fullscreenQuadVB, &stride, &offset);
	m_deviceContext->IASetIndexBuffer(m_fullscreenQuadIB, DXGI_FORMAT_R32_UINT, 0);
	m_deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_deviceContext->DrawIndexed(6, 0, 0);

	// final pass: render the letterboxed image into m_finalFramebuffer.
	// This is the texture that should be displayed in ImGui::Image() in editor mode,
	// and the regular backbuffer in game mode.
	struct ResolutionBuffer
	{
		XMFLOAT2 screenSize;
		float aspectRatio;
		float padding;
	};

	ConstantBuffer<ResolutionBuffer> resolutionBuffer;
#ifdef CLOVER_EDITOR
	// TODO: Draw gizmos here, after the scene is rendered but before ImGui::End() so they appear on top of the scene
	Engine.GetECS()->GetSystem<SceneManager>().Draw();

	m_finalFramebuffer->Bind(m_deviceContext);
	m_deviceContext->ClearRenderTargetView(m_finalFramebuffer->GetRTV(), color);

	m_shaderManager.get()->GetShader(L"letterbox")->Bind(m_deviceContext);

	srv = m_letterboxFramebuffer->GetSRV();
	m_deviceContext->PSSetShaderResources(0, 1, &srv);
	m_deviceContext->PSSetSamplers(0, 1, &m_pointSampler);

	ResolutionBuffer resolution = { m_sceneWindowSize, 16.f / 9.f, 0.0f };
	resolutionBuffer.Init(m_device);
	resolutionBuffer.Update(m_deviceContext, resolution);
	resolutionBuffer.BindPS(m_deviceContext, 0);

	m_deviceContext->IASetVertexBuffers(0, 1, &m_fullscreenQuadVB, &stride, &offset);
	m_deviceContext->IASetIndexBuffer(m_fullscreenQuadIB, DXGI_FORMAT_R32_UINT, 0);
	m_deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_deviceContext->DrawIndexed(6, 0, 0);

	return (void*)m_finalFramebuffer->GetSRV();
#else 
	SetBackBufferRenderTarget();

	m_shaderManager.get()->GetShader(L"letterbox")->Bind(m_deviceContext);

	srv = m_letterboxFramebuffer->GetSRV();
	m_deviceContext->PSSetShaderResources(0, 1, &srv);
	m_deviceContext->PSSetSamplers(0, 1, &m_pointSampler);

	ResolutionBuffer resolution = { m_currentWindowSize, 16.f / 9.f, 0.0f };
	resolutionBuffer.Init(m_device);
	resolutionBuffer.Update(m_deviceContext, resolution);
	resolutionBuffer.BindPS(m_deviceContext, 0);

	m_deviceContext->IASetVertexBuffers(0, 1, &m_fullscreenQuadVB, &stride, &offset);
	m_deviceContext->IASetIndexBuffer(m_fullscreenQuadIB, DXGI_FORMAT_R32_UINT, 0);
	m_deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_deviceContext->DrawIndexed(6, 0, 0);

	return (void*)nullptr; // don't need to return a texture in game mode, since we render directly to the backbuffer
#endif
}

void DirectX2D::EndScene() {
	m_spriteBatcher->EndScene();

	// Present the back buffer to the screen since rendering is complete.
	if (m_vsyncEnabled)
	{
		// Lock to screen refresh rate.
		m_swapChain->Present(1, 0);
	}
	else
	{
		// Present as fast as possible.
		m_swapChain->Present(0, 0);
	}

	if (m_isFullscreen)
	{
		BOOL actuallyFullscreen = FALSE;
		m_swapChain->GetFullscreenState(&actuallyFullscreen, nullptr);
		if (!actuallyFullscreen)
		{
			// DXGI kicked us out without us asking — sync our state to match.
			m_isFullscreen = false;
		}
	}
}

void DirectX2D::OcclusionRender()
{
	// Render occlusion maps to occlusion framebuffers
	ConstantBuffer<BufferType::MVPBufferType> occlusionMVPBuffer;
	occlusionMVPBuffer.Init(m_device);

	D3D11_VIEWPORT lightViewport = {};
	float lightSize = static_cast<float>(LIGHT_SIZE);
	lightViewport.Width = lightSize;
	lightViewport.Height = lightSize;
	lightViewport.MinDepth = 0.0f;
	lightViewport.MaxDepth = 1.0f;

	Camera occlusionCamera = GetActiveCamera();
	occlusionCamera.viewportWidth = lightViewport.Width;
	occlusionCamera.viewportHeight = lightViewport.Height;
	occlusionCamera.nearZ = lightViewport.MinDepth;
	occlusionCamera.farZ = lightViewport.MaxDepth;
	occlusionCamera.transform.rotation = 0.0f;
	occlusionCamera.zoom = 1.0f;

	// set up viewport and camera for occlusion rendering for directional lights
	D3D11_VIEWPORT directionalLightViewport = {};
	float size = static_cast<float>(DIRECTIONAL_LIGHT_SIZE); //max(m_viewport.Width, m_viewport.Height);
	directionalLightViewport.Width = size;
	directionalLightViewport.Height = size;
	directionalLightViewport.MinDepth = 0.0f;
	directionalLightViewport.MaxDepth = 1.0f;

	Camera directionalOcclusionCamera = GetActiveCamera();
	directionalOcclusionCamera.viewportWidth = directionalLightViewport.Width;
	directionalOcclusionCamera.viewportHeight = directionalLightViewport.Height;
	directionalOcclusionCamera.nearZ = directionalLightViewport.MinDepth;
	directionalOcclusionCamera.farZ = directionalLightViewport.MaxDepth;
	directionalOcclusionCamera.transform.rotation = 0.0f;

	// Set shader to occlusion shader

	float occlusionClearColor[4] = { 1.0f, 1.0f, 1.0f, 0.0f };
	float shadowClearColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

	struct ResolutionBuffer
	{
		XMFLOAT2 screenSize;
		XMFLOAT2 _pad;
	};

	ConstantBuffer<ResolutionBuffer> lightResolutionBuffer;
	lightResolutionBuffer.Init(m_device);
	lightResolutionBuffer.Update(m_deviceContext, { XMFLOAT2(lightViewport.Width, lightViewport.Height), XMFLOAT2(0.0f, 0.0f) });

	ConstantBuffer<ResolutionBuffer> directionalResolutionBuffer;
	directionalResolutionBuffer.Init(m_device);
	directionalResolutionBuffer.Update(m_deviceContext, { XMFLOAT2(directionalLightViewport.Width, directionalLightViewport.Height), XMFLOAT2(0.0f, 0.0f) });

	unsigned int stride = sizeof(Vertex);
	unsigned int offset = 0;

	ID3D11ShaderResourceView* srv = m_textureAtlas->GetSRV();
	m_deviceContext->PSSetShaderResources(0, 1, &srv);
	m_deviceContext->PSSetSamplers(0, 1, &m_pointSampler);

	for (int i = 0; i < m_lights.lightCount; i++) {
		Framebuffer* fbo = m_occlusionFramebuffers[i];
		fbo->Bind(m_deviceContext);
		// Clear the occlusion framebuffer to white (no occlusion)
		m_deviceContext->ClearRenderTargetView(fbo->GetRTV(), occlusionClearColor);

		m_shaderManager.get()->GetShader(L"occlusion")->Bind(m_deviceContext);

		if (m_lights.lights[i].type == 0.0f) {
			m_deviceContext->RSSetViewports(1, &directionalLightViewport);

			XMFLOAT2 dir = { m_lights.lights[i].direction.x, m_lights.lights[i].direction.y };
			XMVECTOR dirVec = XMVector2Normalize(XMLoadFloat2(&dir));
			XMStoreFloat2(&dir, dirVec);

			directionalOcclusionCamera.transform.rotation = atan2f(dir.x, -dir.y);
			BufferType::MVPBufferType mvpData = directionalOcclusionCamera.GetMVPBufferData();
			occlusionMVPBuffer.Update(m_deviceContext, mvpData.Transposed());
			occlusionMVPBuffer.BindVS(m_deviceContext, 0);
			m_spriteBatcher->DrawOccludersToRT();
		}
		else if (m_lights.lights[i].type == 1.0f) {
			m_deviceContext->RSSetViewports(1, &lightViewport);
			// Move the camera to the light's position and set the viewport to the light's size
			occlusionCamera.transform.position = { m_lights.lights[i].direction.x, m_lights.lights[i].direction.y };

			BufferType::MVPBufferType mvpData = occlusionCamera.GetMVPBufferData();
			occlusionMVPBuffer.Update(m_deviceContext, mvpData.Transposed());
			occlusionMVPBuffer.BindVS(m_deviceContext, 0);
			m_spriteBatcher->DrawOccludersToRT();
		}
	}

	Framebuffer* shadowFbo = m_shadowMapSingleFb;
	shadowFbo->Bind(m_deviceContext);
	m_deviceContext->ClearRenderTargetView(shadowFbo->GetRTV(), shadowClearColor);

	D3D11_VIEWPORT rowViewport = {};
	rowViewport.MinDepth = 0.0f;
	rowViewport.MaxDepth = 1.0f;
	rowViewport.TopLeftX = 0.0f;
	rowViewport.Height = 1.0f;

	for (int i = 0; i < m_lights.lightCount; i++)
	{
		rowViewport.TopLeftY = static_cast<float>(i);
		Framebuffer* fbo = m_occlusionFramebuffers[i];

		if (m_lights.lights[i].type == 0.0f) // directional
		{
			rowViewport.Width = directionalLightViewport.Width;
			m_deviceContext->RSSetViewports(1, &rowViewport);

			m_shaderManager.get()->GetShader(L"shadow_map_directional")->Bind(m_deviceContext);
			directionalResolutionBuffer.BindPS(m_deviceContext, 0);
		}
		else if (m_lights.lights[i].type == 1.0f) // point
		{
			rowViewport.Width = lightViewport.Width;
			m_deviceContext->RSSetViewports(1, &rowViewport);

			m_shaderManager.get()->GetShader(L"shadow_map_point")->Bind(m_deviceContext);
			lightResolutionBuffer.BindPS(m_deviceContext, 0);
		}
		else
		{
			continue; // unsupported light type -- skip, leave its row blank
		}

		ID3D11ShaderResourceView* srv = fbo->GetSRV();
		m_deviceContext->PSSetShaderResources(0, 1, &srv);
		m_deviceContext->PSSetSamplers(0, 1, &m_pointSampler);

		m_deviceContext->IASetVertexBuffers(0, 1, &m_fullscreenQuadVB, &stride, &offset);
		m_deviceContext->IASetIndexBuffer(m_fullscreenQuadIB, DXGI_FORMAT_R32_UINT, 0);
		m_deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		m_deviceContext->DrawIndexed(6, 0, 0);
	}

	ResetViewport();
}

void DirectX2D::SubmitDebugLines(const std::vector<DebugLine>& lines)
{
	m_debugLines.insert(m_debugLines.end(), lines.begin(), lines.end());
}

void DirectX2D::DrawDebugLines()
{
	if (m_debugLines.empty()) return;

	// Each line is 2 vertices; cap to buffer size. (std::min) avoids the Windows macro.
	const size_t lineCount = (std::min) (m_debugLines.size(), size_t(kMaxDebugVerts / 2));

	D3D11_MAPPED_SUBRESOURCE mapped = {};
	if (FAILED(m_deviceContext->Map(m_debugLineVB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		return;

	Vertex* v = static_cast<Vertex*>(mapped.pData);
	for (size_t i = 0; i < lineCount; ++i)
	{
		const DebugLine& l = m_debugLines[i];
		v[i * 2] = { XMFLOAT3(l.a.x, l.a.y, 0.5f), XMFLOAT2(0, 0), l.color };
		v[i * 2 + 1] = { XMFLOAT3(l.b.x, l.b.y, 0.5f), XMFLOAT2(0, 0), l.color };
	}
	m_deviceContext->Unmap(m_debugLineVB, 0);

	m_shaderManager.get()->GetShader(L"debug_line")->Bind(m_deviceContext);

	BufferType::MVPBufferType mvp = { GetWorldMatrix(), GetViewMatrix(), GetProjectionMatrix() };
	m_mvpCb.Update(m_deviceContext, mvp.Transposed());
	m_mvpCb.BindVS(m_deviceContext, 0);

	unsigned int stride = sizeof(Vertex), offset = 0;
	m_deviceContext->IASetVertexBuffers(0, 1, &m_debugLineVB, &stride, &offset);
	m_deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);
	m_deviceContext->Draw(static_cast<UINT>(lineCount * 2), 0);

	m_debugLines.clear();
}

void DirectX2D::BeginIDPass()
{
	m_idFramebuffer->Bind(m_deviceContext);

	float idClearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	m_deviceContext->ClearRenderTargetView(m_idFramebuffer->GetRTV(), idClearColor);

	m_shaderManager.get()->GetShader(L"id_pick")->Bind(m_deviceContext);
}

void DirectX2D::DrawSpriteID(const Sprite& sprite, const Transform& transform, const SpriteLayer& layer, uint32_t entityID)
{
	// Build the same quad as DrawUnbatchedSprite — world-space corners, no UVs/color needed here
	float halfWidth = sprite.size.x * 0.5f;
	float halfHeight = sprite.size.y * 0.5f;

	XMFLOAT2 corners[4] = {
		{ -halfWidth, -halfHeight },
		{  halfWidth, -halfHeight },
		{  halfWidth,  halfHeight },
		{ -halfWidth,  halfHeight }
	};

	const XMMATRIX world = transform.GetWorld();

	Vertex verts[4];
	for (int i = 0; i < 4; ++i)
	{
		XMVECTOR local = XMVectorSet(corners[i].x, corners[i].y, 0.5f, 1.0f);
		XMVECTOR worldPos = XMVector3Transform(local, world);
		XMStoreFloat3(&verts[i].position, worldPos);
		verts[i].uv = XMFLOAT2(0, 0);       // unused
		verts[i].color = XMFLOAT4(1, 1, 1, 1); // unused
	}

	D3D11_MAPPED_SUBRESOURCE mapped = {};
	m_deviceContext->Map(m_unbatchedQuadVB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
	memcpy(mapped.pData, verts, sizeof(verts));
	m_deviceContext->Unmap(m_unbatchedQuadVB, 0);

	BufferType::IDBufferType idData;
	idData.mvp = XMMatrixTranspose(GetWorldMatrix() * GetLayerViewMatrix(layer) * GetProjectionMatrix());
	idData.entityID = entityID;

	ConstantBuffer<BufferType::IDBufferType> idCb; // consider caching this as a member instead of
	idCb.Init(m_device);                           // constructing+Init'ing one per draw call (perf)
	idCb.Update(m_deviceContext, idData);
	idCb.BindVS(m_deviceContext, 0);
	idCb.BindPS(m_deviceContext, 0);

	unsigned int stride = sizeof(Vertex);
	unsigned int offset = 0;
	m_deviceContext->IASetVertexBuffers(0, 1, &m_unbatchedQuadVB, &stride, &offset);
	m_deviceContext->IASetIndexBuffer(m_fullscreenQuadIB, DXGI_FORMAT_R32_UINT, 0);
	m_deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_deviceContext->DrawIndexed(6, 0, 0);
}

void DirectX2D::EndIDPass()
{
	ResetViewport(); // id pass should've rendered at full screen res — restore the normal viewport/RT state
	SetBackBufferRenderTarget(); // or m_framebuffer->Bind(...) depending on what should be active after this
}

struct IDPixel { uint8_t r, g, b, a; };

std::optional<uint32_t> DirectX2D::PickEntityAtPixel(int x, int y)
{
	if (x < 0 || x >= static_cast<int>(m_currentWindowSize.x) || y < 0 || y >= static_cast<int>(m_currentWindowSize.y))
		return std::nullopt; // out of bounds

	D3D11_BOX box = { (UINT)x, (UINT)y, 0, (UINT)x + 1, (UINT)y + 1, 1 };
	m_deviceContext->CopySubresourceRegion(m_idStagingTexture, 0, 0, 0, 0, m_idFramebuffer->GetTexture(), 0, &box);

	D3D11_MAPPED_SUBRESOURCE mapped;
	if (FAILED(m_deviceContext->Map(m_idStagingTexture, 0, D3D11_MAP_READ, 0, &mapped)))
		return std::nullopt;

	IDPixel pixel = *reinterpret_cast<IDPixel*>(mapped.pData);
	m_deviceContext->Unmap(m_idStagingTexture, 0);

	if (pixel.a == 0)
		return std::nullopt; // nothing drawn here — background

	uint32_t id = (pixel.r << 16) | (pixel.g << 8) | (pixel.b << 0);
	return id;
}

std::optional<uint32_t> DirectX2D::PickEntityAtNormalizedCoords(float normX, float normY)
{
	int pixelX = static_cast<int>(normX * m_currentWindowSize.x);
	int pixelY = static_cast<int>(normY * m_currentWindowSize.y);
	return PickEntityAtPixel(pixelX, pixelY);
}

XMMATRIX DirectX2D::GetLayerViewMatrix(const SpriteLayer& layer)
{
	// check if layer is null
	if (layer.layerName.empty())
	{
		return GetViewMatrix();
	}
	Transform newTransform = GetActiveCamera().transform;
	newTransform.position = {
		newTransform.GetWorldPosition().x * layer.parallaxFactor,
		newTransform.GetWorldPosition().y * layer.parallaxFactor
	};
	return XMMatrixInverse(nullptr, newTransform.GetWorld());
}

void DirectX2D::SetupLayer(const SpriteLayer& layer)
{
	m_shaderManager.get()->GetActiveShader()->Bind(m_deviceContext);

	ID3D11ShaderResourceView* srv = m_textureAtlas->GetSRV();
	m_deviceContext->PSSetShaderResources(0, 1, &srv);
	m_deviceContext->PSSetSamplers(0, 1, &m_pointSampler);

	BufferType::MVPBufferType mvpData = { GetWorldMatrix(), GetLayerViewMatrix(layer), GetProjectionMatrix() };
	m_mvpCb.Update(m_deviceContext, mvpData.Transposed());
	m_mvpCb.BindVS(m_deviceContext, 0);

	m_spriteBatcher->BeginLayer();
}

void DirectX2D::DrawLayer(const SpriteLayer& layer)
{
	m_spriteBatcher->EndLayer();
	m_spriteBatcher->DrawLayerToRT();
}

void DirectX2D::DrawSprite(const Sprite& sprite, const Transform& transform, const SpriteLayer& layer, const Transform& cameraTransform) { m_spriteBatcher->DrawSprite(sprite, transform, layer, cameraTransform); }

void DirectX2D::DrawUnbatchedSprite(const Sprite& sprite, const Transform& transform, const SpriteLayer& layer, const bool UISprite)
{
	if (!sprite.texture)
		return; // nothing to bind — bail rather than draw garbage

	m_shaderManager.get()->GetShader(L"default")->Bind(m_deviceContext);

	// Same parallax-adjusted view as the batched path for this layer
	BufferType::MVPBufferType mvpData = { GetWorldMatrix(), GetLayerViewMatrix(layer), GetProjectionMatrix(UISprite) };
	m_mvpCb.Update(m_deviceContext, mvpData.Transposed());
	m_mvpCb.BindVS(m_deviceContext, 0);

	ID3D11ShaderResourceView* srv = sprite.texture->GetSRV();
	m_deviceContext->PSSetShaderResources(0, 1, &srv);
	m_deviceContext->PSSetSamplers(0, 1, &m_linearClampSampler);

	// Build the quad exactly like SpriteBatcher::DrawSprite does —
	// corners transformed into world space, uvRect mapped to the same winding
	float halfWidth = sprite.size.x * 0.5f;
	float halfHeight = sprite.size.y * 0.5f;

	float uvLeft = sprite.uvRect.x;
	float uvTop = sprite.uvRect.y;
	float uvRight = sprite.uvRect.x + sprite.uvRect.z;
	float uvBottom = sprite.uvRect.y + sprite.uvRect.w;


	if (sprite.flipX)
		std::swap(uvLeft, uvRight);

	if (sprite.flipY)
		std::swap(uvTop, uvBottom);

	XMFLOAT2 corners[4] = {
		{ -halfWidth, -halfHeight },
		{  halfWidth, -halfHeight },
		{  halfWidth,  halfHeight },
		{ -halfWidth,  halfHeight }
	};

	XMFLOAT2 uvs[4] = {
		{ uvLeft,  uvBottom }, { uvRight, uvBottom },
		{ uvRight, uvTop    }, { uvLeft,  uvTop    }
	};

	const XMMATRIX world = transform.GetWorld();

	Vertex verts[4];
	for (int i = 0; i < 4; ++i)
	{
		XMVECTOR local = XMVectorSet(corners[i].x, corners[i].y, 0.5f, 1.0f);
		XMVECTOR worldPos = XMVector3Transform(local, world);
		XMStoreFloat3(&verts[i].position, worldPos);
		verts[i].uv = uvs[i];
		verts[i].color = sprite.color;
	}

	D3D11_MAPPED_SUBRESOURCE mapped = {};
	m_deviceContext->Map(m_unbatchedQuadVB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped);
	memcpy(mapped.pData, verts, sizeof(verts));
	m_deviceContext->Unmap(m_unbatchedQuadVB, 0);

	unsigned int stride = sizeof(Vertex);
	unsigned int offset = 0;
	m_deviceContext->IASetVertexBuffers(0, 1, &m_unbatchedQuadVB, &stride, &offset);
	m_deviceContext->IASetIndexBuffer(m_fullscreenQuadIB, DXGI_FORMAT_R32_UINT, 0); // reused: same {0,1,2,2,3,0} pattern
	m_deviceContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	m_deviceContext->DrawIndexed(6, 0, 0);
}

void DirectX2D::SetActiveShader(const std::wstring& name) {
	if (m_shaderManager.get() != nullptr)
	{
		m_shaderManager.get()->SetActiveShader(name);
	}
}

void DirectX2D::SetPostProcessShader(const std::wstring& name) { if (m_shaderManager.get()) m_shaderManager.get()->SetPostProcessShader(name); }

bool DirectX2D::LoadShader(const std::string& name, const std::string& vsFilename, const std::string& psFilename)
{
	/*if (m_shaderManager.get() == nullptr) {
	OutputDebugStringA("DirectX2D::LoadShader: m_shaderManager is null\n");
	return false;
	}*/
	return m_shaderManager.get()->LoadShader(wstring(name.begin(), name.end()), ToWString(vsFilename).c_str(), ToWString(psFilename).c_str());
}

bool DirectX2D::ReloadShaders() { return m_shaderManager.get() ? m_shaderManager.get()->ReloadAll() : false; }

int DirectX2D::AddTexture(ResourceManager::Directory dir, const std::string& relativeName)
{
	return m_textureAtlas->AddTexture(dir, relativeName);
}

std::shared_ptr<Texture> DirectX2D::LoadTexture(ResourceManager::Directory dir, const std::string& relativeName)
{
	auto* rm = Engine.GetResourceManager();
	const std::string fullPath = rm->GetPath(dir, relativeName);
	return rm->Load<Texture>(m_device, ToWString(fullPath).c_str());
}

bool DirectX2D::BuildAtlas()
{
	return m_textureAtlas->Build();
}

ID3D11Device* DirectX2D::GetDevice()
{
	return m_device;
}

ID3D11DeviceContext* DirectX2D::GetDeviceContext()
{
	return m_deviceContext;
}

XMMATRIX DirectX2D::GetProjectionMatrix(bool noZoom)
{
	return GetActiveCamera().GetProjectionMatrix(noZoom);
}

XMMATRIX DirectX2D::GetWorldMatrix()
{
	return  GetActiveCamera().GetWorldMatrix();
}

XMMATRIX DirectX2D::GetViewMatrix()
{
	return GetActiveCamera().GetViewMatrix();
}

Camera& DirectX2D::GetActiveCamera()
{
#ifdef CLOVER_EDITOR
	return (Engine.GetEngineMode() == EngineMode::Editing) ? m_editorCamera : m_gameCamera;
#else
	return m_gameCamera; // standalone builds never have an editor camera at all
#endif
}

void DirectX2D::GetVideoCardInfo(char* cardName, int& memory)
{
	strcpy_s(cardName, 128, m_videoCardDescription);
	memory = m_videoCardMemory;
	return;
}

void DirectX2D::SetBackBufferRenderTarget()
{
	// Bind the render target view and depth stencil buffer to the output render pipeline.
	m_deviceContext->OMSetRenderTargets(1, &m_renderTargetView, nullptr);

	float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	m_deviceContext->ClearRenderTargetView(m_renderTargetView, clearColor);

	return;
}

void DirectX2D::ResetViewport()
{
	// Set the viewport.
	m_deviceContext->RSSetViewports(1, &m_viewport);

	return;
}

void DirectX2D::UpdateWindowSize(float w, float h)
{
	if (w <= 0.0f || h <= 0.0f) return; // ignore invalid sizes
	if (m_currentWindowSize.x != static_cast<float>(w) || m_currentWindowSize.y != static_cast<float>(h)) // only resize if the size has actually changed
		ResizeBuffers(static_cast<int>(w), static_cast<int>(h));
}

void DirectX2D::UpdateSceneWindowSize(float w, float h)
{
	if (w <= 0.0f || h <= 0.0f) return; // ignore invalid sizes
	if (m_sceneWindowSize.x != static_cast<float>(w) || m_sceneWindowSize.y != static_cast<float>(h)) m_sceneWindowSize = XMFLOAT2(w, h);
}

void DirectX2D::ResizeBuffers(int width, int height)
{
	// Prevent crashes if called before initialization finishes or if minimized
	if (!m_swapChain || width == 0 || height == 0) return;

	// 1. Unbind active render target from the pipeline context
	m_deviceContext->OMSetRenderTargets(0, nullptr, nullptr);

	// 2. Release the old back buffer reference
	if (m_renderTargetView)
	{
		m_renderTargetView->Release();
		m_renderTargetView = nullptr;
	}

	// 3. Resize DXGI SwapChain buffers to match new Win32 size
	// Passing 0 for format/flags tells DXGI to preserve current configurations
	HRESULT hr = m_swapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
	if (FAILED(hr)) return;

	// 4. Recreate the Main Render Target View from the back buffer
	ID3D11Texture2D* backBuffer = nullptr;
	hr = m_swapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&backBuffer));
	if (SUCCEEDED(hr))
	{
		m_device->CreateRenderTargetView(backBuffer, nullptr, &m_renderTargetView);
		backBuffer->Release();
	}

	// 5. Resize the full-screen-resolution intermediate render targets to match.
	// These are fixed-size textures created in Initialize() at screenWidth/screenHeight —
	// they don't auto-follow the swapchain, so each needs to release its old
	// texture/RTV/SRV and recreate at the new dimensions.
	m_framebuffer->Resize(m_device, width, height);
	m_occluderMaskFramebuffer->Resize(m_device, width, height);
	m_lightFramebuffer->Resize(m_device, width, height); // keep DXGI_FORMAT_R16G16B16A16_FLOAT
	m_postFramebuffer->Resize(m_device, width, height);
	m_letterboxFramebuffer->Resize(m_device, width, height);
	m_finalFramebuffer->Resize(m_device, width, height);
	m_idFramebuffer->Resize(m_device, width, height);

	// NOTE: m_shadowMapSingleFb and m_occlusionFramebuffers[] are intentionally
	// NOT resized here — they're sized off LIGHT_SIZE/DIRECTIONAL_LIGHT_SIZE,
	// not screen resolution, and stay fixed regardless of window size.

	// 6. Sync class state metrics with actual viewport dimensions
	m_currentWindowSize = XMFLOAT2(static_cast<float>(width), static_cast<float>(height));
	m_aspectRatio = static_cast<float>(width) / static_cast<float>(height);
	m_viewport.Width = static_cast<float>(width);
	m_viewport.Height = static_cast<float>(height);
	m_viewport.MinDepth = 0.0f;
	m_viewport.MaxDepth = 1.0f;
	m_viewport.TopLeftX = 0.0f;
	m_viewport.TopLeftY = 0.0f;

	ResetViewport();
}

bool DirectX2D::SetFullscreen(bool fullscreen)
{
	if (fullscreen == m_isFullscreen)
		return true; // already in the requested state

	if (fullscreen)
	{
		// Query the output (monitor) currently associated with the swap chain
		// so we target its native resolution rather than assuming primary adapter output 0.
		IDXGIOutput* output = nullptr;
		HRESULT result = m_swapChain->GetContainingOutput(&output);
		if (FAILED(result))
			return false;

		DXGI_OUTPUT_DESC outputDesc;
		output->GetDesc(&outputDesc);

		// DesktopCoordinates gives us the monitor's native resolution.
		int nativeWidth = outputDesc.DesktopCoordinates.right - outputDesc.DesktopCoordinates.left;
		int nativeHeight = outputDesc.DesktopCoordinates.bottom - outputDesc.DesktopCoordinates.top;

		output->Release();

		DXGI_MODE_DESC modeDesc = {};
		modeDesc.Width = nativeWidth;
		modeDesc.Height = nativeHeight;
		modeDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		modeDesc.RefreshRate.Numerator = 0;   // let DXGI pick the closest supported refresh rate
		modeDesc.RefreshRate.Denominator = 1;
		modeDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
		modeDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;

		// ResizeTarget first: this tells DXGI which display mode we want BEFORE
		// entering exclusive fullscreen, otherwise it just stretches the current
		// windowed size to fill the screen instead of switching to native res.
		result = m_swapChain->ResizeTarget(&modeDesc);
		if (FAILED(result))
			return false;

		result = m_swapChain->SetFullscreenState(TRUE, nullptr);
		if (FAILED(result))
			return false;

		// SetFullscreenState triggers a WM_SIZE, which should route through
		// Window's resize callback -> UpdateWindowSize -> ResizeBuffers.
		// We don't call ResizeBuffers directly here to avoid double-resizing.
	}
	else
	{
		HRESULT result = m_swapChain->SetFullscreenState(FALSE, nullptr);
		if (FAILED(result))
			return false;

		// Restore to a sane windowed size; adjust to whatever your Window class
		// considers the "last windowed resolution" if you track that separately.
		DXGI_MODE_DESC modeDesc = {};
		modeDesc.Width = static_cast<UINT>(m_currentWindowSize.x);
		modeDesc.Height = static_cast<UINT>(m_currentWindowSize.y);
		modeDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		modeDesc.RefreshRate.Numerator = 0;
		modeDesc.RefreshRate.Denominator = 1;
		m_swapChain->ResizeTarget(&modeDesc);
	}

	m_isFullscreen = fullscreen;
	return true;
}