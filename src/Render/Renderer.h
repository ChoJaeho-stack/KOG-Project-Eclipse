#pragma once

#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#include <memory>
#include <string>
#include <string_view>
#include <chrono>
#include "PlayerSprite.h"
#include "EnemySprites.h"
#include "GuardianSprites.h"
#include "ForestTextures.h"
#include "StageArt.h"
#include "CharacterRenderer.h"
#include "MultisampleScene.h"

struct Camera {
    float yaw = 0.65f;
    float distance = 6.0f;
};

class Stage;
struct PanelRect; struct EffectQuad;

enum class PresentResult { Submitted, Occluded, Other };
enum class GraphicsQuality { Low, Medium, High };

class Renderer {
public:
    Renderer(HWND window, UINT width, UINT height, const std::filesystem::path& assets = {});
    ~Renderer();
#ifdef ECLIPSE_VERIFY_STAGE
    Renderer(UINT width, UINT height, const std::filesystem::path& assets);
    std::vector<unsigned char> ReadStagePixels();
    void SetTestPlayerFrame(std::size_t frame) noexcept { testPlayerFrame_ = frame; }
    void SetTestPlayerScale(float scale) noexcept { testPlayerScale_ = scale; }
    unsigned StageDeviceRefs()
    {
        context_->ClearState();
        context_->Flush();
        context_->RSSetViewports(1,&viewport_);
        device_->AddRef();
        const auto references=device_->Release();
        context_->IASetInputLayout(inputLayout_.Get());
        context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context_->VSSetConstantBuffers(0,1,constants_.GetAddressOf());
        context_->VSSetConstantBuffers(1,1,instances_.GetAddressOf());
        return references;
    }
    unsigned FloraFrameForTest() const noexcept { return testFloraFrame_; }
    unsigned FloraPreviousFrameForTest() const noexcept { return testFloraPrevious_; }
    unsigned FloraCharacterQuadsForTest() const noexcept { return testFloraCharacterQuads_; }
    std::array<float, 4> FloraTransformForTest() const noexcept { return testFloraTransform_; }
    float FloraFadeForTest() const noexcept { return testFloraFade_; }
    PracticeLHighlightController::State LHighlightStateForTest() const noexcept
    { return practiceLHighlight_.CurrentState(); }
    float LHighlightAgeForTest() const noexcept { return testLHighlightAge_; }
    float LHighlightTimeForTest() const noexcept { return testLHighlightTime_; }
#endif
#ifdef ECLIPSE_VERIFY_UI
    static bool VerifyPanelRaster();
    static bool VerifyOverlayText(std::wstring_view text);
#endif

    void Resize(UINT width, UINT height);
    void ToggleCharacterMode();
    bool FloraAvailable();
    bool SelectFlora(bool enabled);
    bool FloraSelected() const noexcept { return floraSelected_; }
    void SetFloraPreview(bool picker, bool preview, float seconds) noexcept
    {
        floraPicker_ = picker;
        floraPreview_ = preview;
        floraPreviewSeconds_ = seconds;
    }
    void CycleGraphicsQuality() noexcept;
    GraphicsQuality Quality() const noexcept { return graphicsQuality_; }
    void SetStageCards(bool enabled) noexcept { stageCards_=enabled; }
    void SetHudContext(unsigned kills, unsigned ticks, bool debug = false) noexcept
    { hudKills_=kills; hudTicks_=ticks; campaignHud_=true; debugHud_=debug; }
    void SetTrainingHud(bool debug) noexcept { campaignHud_=false; debugHud_=debug; }
    void TogglePracticeLHighlight(const Stage& stage) noexcept { practiceLHighlight_.Toggle(stage); }
    void ResetPracticeLHighlight() noexcept { practiceLHighlight_.Reset(); }
    PresentResult Draw(const Camera& camera, float rotation);
    PresentResult Draw(const Stage& stage, std::wstring_view overlay = {}, bool modal = false,
        float terminalSeconds = 0, bool title = false, int inventorySelection = -1, bool inventoryChanged = false,
        int growthSelection = -1);

private:
    class OverlayRaster;

    void CreatePipeline();
    void CreateTargets(UINT width, UINT height);
    void BeginFrame(const float* color = nullptr, bool msaa = false);
    ID3D11RenderTargetView* SceneTarget() const noexcept;
    ID3D11DepthStencilView* SceneDepth() const noexcept;
    void ResolveScene();
    PresentResult EndFrame();
    void DrawOverlay(std::wstring_view text, bool modal);
    void DrawHud(const Stage& stage);
    void BeginPanels(unsigned fade);
    void DrawPanelQuad(ID3D11ShaderResourceView* view, const PanelRect& rect);
    void EndPanels(unsigned fade);
    void DrawPanelRect(ID3D11ShaderResourceView* view, const PanelRect& rect, unsigned fade = 4);
    struct HudPanel {
        Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
        std::array<unsigned long long,10> key{};
    };
    std::array<HudPanel,4> hudPanels_;
    std::unique_ptr<OverlayRaster> hudRaster_;
    unsigned hudKills_=0, hudTicks_=0;
    bool campaignHud_=false, debugHud_=false, stageCards_=false, overlayWasCards_=false;
    void DrawInventory(const Stage& stage, std::size_t selection, bool changed);
    void DrawGrowth(const Stage& stage, std::wstring_view text, int selection);
    void DrawMagic(const Stage& stage, const StageArt& art);
    void DrawSprites(ID3D11ShaderResourceView* texture, const EffectQuad* batch, UINT count);
    void DrawFlora(const Stage& stage, const StageArt& art, bool title, float terminalSeconds,
        const LHighlightOverride* lHighlight);
    void DrawFloraPortrait(PanelRect rect, bool closeUp = false);
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> floraAtlas_;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> floraVs_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> floraPs_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> floraConstants_;
    bool triedFlora_ = false, floraSelected_ = false, floraPicker_ = false, floraPreview_ = false;
    float floraPreviewSeconds_ = 0;
    const Stage* floraStage_ = nullptr;
    unsigned floraDrawTick_ = 0, floraBlendTick_ = 0, floraFrame_ = 0, floraPrevious_ = 0;
    bool triedMagic_ = false;
    PracticeLHighlightController practiceLHighlight_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> magicAtlas_;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> magicVs_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> magicPs_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> magicConstants_;
    void DrawPlayer(const Stage& stage, const StageArt& art, float terminalSeconds, bool title);
    bool DrawLandscape(const ForestTextures& texture, const StageArt& art, const ForestBatch& batch);
    void CreateOverlaySurface(UINT height, Microsoft::WRL::ComPtr<ID3D11Texture2D>& texture,
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& view);
    void DrawPanel(ID3D11ShaderResourceView* view, UINT height, float maxWidth, bool modal, bool badge = false);

    Microsoft::WRL::ComPtr<ID3D11Device> device_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> context_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swapChain_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> renderTarget_;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> depthView_;
    Character3D::MultisampleScene msaa_;
    bool useMsaa_ = false, triedMsaa_ = false, allowMsaa_ = true;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> vertexShader_;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> stageShader_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> pixelShader_;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> inputLayout_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> vertices_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> indices_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> stageVertices_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> stageIndices_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> instances_;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> overlayVs_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> overlayPs_;
    std::array<Microsoft::WRL::ComPtr<ID3D11Buffer>,4> panelFades_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> overlayTexture_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> overlayView_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> overlaySampler_;
    Microsoft::WRL::ComPtr<ID3D11BlendState> overlayBlend_;
    Microsoft::WRL::ComPtr<ID3D11BlendState> spriteBlend_;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> spriteDepth_;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> spriteVs_;
    void DrawCharacterMode();
    void LoadPlayerSprites();
    PlayerSprite playerSprite_;
    PlayerSprite playerHd_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> playerHdPs_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> playerHdLight_;
    EnemySprites enemySprites_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> guardianPs_; GuardianSprites guardian_; bool triedGuardian_=false;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> enemyVs_;
    Character3D::ModelRenderer character_;
    enum class CharacterMode { Sprite, Hd, Model, Unavailable };
    CharacterMode characterMode_ = CharacterMode::Sprite;
#ifdef ECLIPSE_VERIFY_STAGE
    std::size_t testPlayerFrame_ = PlayerFrameCount;
    float testPlayerScale_ = HdCharacterDisplayScale;
    unsigned testFloraFrame_ = 0, testFloraPrevious_ = 0, testFloraCharacterQuads_ = 0;
    std::array<float, 4> testFloraTransform_{};
    float testFloraFade_ = 1.0f;
    float testLHighlightAge_ = 0.0f, testLHighlightTime_ = 0.0f;
#endif
    Character3D::LoadError characterError_ = Character3D::LoadError::None;
    std::wstring badgeText_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> badgeTexture_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> badgeView_;
    std::filesystem::path assets_;
    std::array<ForestTextures,3> landscapes_;
    std::array<bool,3> triedLandscape_{};
    ForestQuality forestQuality_ = ForestQuality::Full;
    GraphicsQuality graphicsQuality_ = GraphicsQuality::Medium;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> forestVs_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> forestPs_;
    std::unique_ptr<OverlayRaster> overlayRaster_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> inventoryTexture_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> inventoryView_;
    std::unique_ptr<OverlayRaster> inventoryRaster_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> growthTexture_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> growthView_;
    std::unique_ptr<OverlayRaster> growthRaster_;
    std::wstring growthText_;
    int growthSelection_ = -1;
    int panelKind_ = -1;
    std::chrono::steady_clock::time_point panelStarted_{};
    std::wstring overlayText_;
    D3D11_VIEWPORT viewport_{};
};







