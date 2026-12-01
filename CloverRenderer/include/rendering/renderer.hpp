#pragma once

// Based on the tutorial from http://www.rastertek.com/dx11tut03.html

#include "core/ecs.hpp"
#include <memory>
#include <string>
#include <vector>
#include <core/transform.hpp>
#include "render_components.hpp"
#include "texture.hpp"
#include "texture_atlas.hpp"
#include "render_common.hpp"
#include <resources/resource_manager.hpp>

const bool FULL_SCREEN = false;
const bool VSYNC_ENABLED = true;
const float SCREEN_DEPTH = 1000.0f;
const float SCREEN_NEAR = 0.3f;

namespace clvr
{
	class DirectX2D;

	// abstract interface for the renderer, to allow for different rendering backends in the future
	class IRenderer
	{
	public:
		virtual void* GetNativeDeviceHandle() = 0; // opaque on purpose
		virtual ~IRenderer() = default;
	};

	class Renderer : public System, public IRenderer
	{
	public:
		Renderer();
		Renderer(const Renderer&) = delete;
		Renderer& operator=(const Renderer&) = delete;
		~Renderer();

		bool Initialize(int, int);
		void Shutdown();

		void Update(float dt);
		void Render();
		void SceneEntityPicker(const bool viewportHovered, entt::basic_view<entt::get_t<entt::constness_as_t<entt::storage_type_t<clvr::SpriteComponent, entt::entity, std::allocator<clvr::SpriteComponent>>, clvr::SpriteComponent>, entt::constness_as_t<entt::storage_type_t<clvr::Transform, entt::entity, std::allocator<clvr::Transform>>, clvr::Transform>>, entt::exclude_t<>, void>& view, ImVec2& viewportPos, ImVec2& viewportSize);
		void Inspect(float dt);
		json Save();
		void Load(const json& j);
		void ResolveSprite(Sprite& s);

		void* GetNativeDeviceHandle() override;

		int AddTexture(ResourceManager::Directory dir, const std::string& relativeName);
		std::shared_ptr<Texture> LoadTexture(ResourceManager::Directory dir, const std::string& relativeName);

		void DrawSprite(const Sprite& sprite, const Transform& transform, const SpriteLayer& layer, const Transform& cameraTransform);
		void DrawUnbatchedSprite(const Sprite& sprite, const Transform& transform, const SpriteLayer& layer, const bool UISprite = false);
		void SetActiveShader(const std::wstring& name);
		void SetPostProcessShader(const std::wstring& name);
		bool LoadShader(const std::string& name, const std::string& vsFilename, const std::string& psFilename);
		bool ReloadShaders();
		Camera& GetActiveCamera();
		XMFLOAT2 GetViewportPosition() const;
		XMFLOAT2 GetViewportSize() const;

		bool SetFullscreen(bool fullscreen);
		bool IsFullscreen() const;

		void UpdateLights();
		void SubmitDebugLines(const std::vector<DebugLine>& lines);

		bool BuildAtlas();
		AtlasRegion GetAtlasRegion(const ResourceManager::Directory dir, const std::string filename);
		TextureAtlas* GetTextureAtlas();

		SpriteLayer* CreateSpriteLayer(const unsigned int id, float parallaxFactor = 1.0f, const std::string& layerName = "");
		SpriteLayer* FindSpriteLayer(unsigned int id);
		SpriteLayer* FindOrCreateSpriteLayer(unsigned int id);
		std::vector<SpriteLayer*>& GetSpriteLayers() { return m_spriteLayers; }

		bool GameWindowFocused() const { return m_gameWindowFocused; }

	private:
		void EditorWindowControls(float dt);
		void UpdateGameCamera(float dt);

	private:
		DirectX2D* m_DX2D;
		bool m_fullscreenMemory = false;
		XMFLOAT2 m_scaledMouseNorm = { 0.0f, 0.0f };
		std::vector<SpriteLayer*> m_spriteLayers; // store sprite layers for sorting

		bool m_gameWindowFocused = false;
		XMFLOAT2 m_viewportPosition = { 0.0f, 0.0f };
		XMFLOAT2 m_viewportSize = { 0.0f, 0.0f };

		float m_ambientIntensity = 1.0f;
		XMFLOAT3 m_ambientColor = { 1.0f, 1.0f, 1.0f };

		XMFLOAT4 m_clearColor = { 0.0f, 0.0f, 0.0f, 0.0f };
	};
}