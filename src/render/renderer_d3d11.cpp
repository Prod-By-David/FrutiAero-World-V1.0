// Direct3D 11 backend (Windows). HLSL sources are compiled at start-up from shaders/hlsl/ with D3DCompileFromFile.
// Direct3D 10/11 is the graphics API of the real Frutiger Aero era (Windows Vista / 7), hence this backend.
#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi.h>
#include <wrl/client.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "render/renderer.hpp"

#ifdef _MSC_VER
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dxgi.lib")
#endif

using Microsoft::WRL::ComPtr;

namespace fruti {
namespace {

// Constant-buffer layouts; they must match shaders/hlsl/common.hlsli exactly (16-byte aligned).
struct FrameCB {
    float viewProj[16];
    float camTime[4], sun[4], fog[4], skyRight[4], skyUp[4], skyFwd[4];
};
struct DrawCB {
    float model[16];
    float tint[4], params[4];
};
struct PostCB {
    float post[4];
    float texelDir[4];
};

struct Mesh {
    ComPtr<ID3D11Buffer> vb, ib;
    UINT count = 0;
};

struct Shader {
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11InputLayout> layout;
};

struct Target {
    ComPtr<ID3D11Texture2D> tex;
    ComPtr<ID3D11RenderTargetView> rtv;
    ComPtr<ID3D11ShaderResourceView> srv;
    int w = 0, h = 0;
};

std::wstring toWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    if (!w.empty() && w.back() == L'\0') w.pop_back();
    return w;
}

constexpr UINT kUiCapacity = 1u << 17;  // vertices

class RendererD3D11 final : public IRenderer {
public:
    RendererD3D11(std::string shaderDir, HWND hwnd, int w, int h) : dir_(std::move(shaderDir)), hwnd_(hwnd), w_(w), h_(h) {}

    bool init() {
        DXGI_SWAP_CHAIN_DESC sd = {};
        sd.BufferCount = 1;
        sd.BufferDesc.Width = static_cast<UINT>(w_);
        sd.BufferDesc.Height = static_cast<UINT>(h_);
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hwnd_;
        sd.SampleDesc.Count = 1;
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;  // classic swap effect: works from Vista to Windows 11

        const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0};
        D3D_FEATURE_LEVEL got;
        HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 1, D3D11_SDK_VERSION,
                                                   &sd, &swap_, &dev_, &got, &ctx_);
        if (FAILED(hr)) {
            std::fprintf(stderr, "[d3d11] device creation failed (0x%08lx)\n", static_cast<unsigned long>(hr));
            return false;
        }
        std::printf("[d3d11] feature level 11.0 device ready\n");

        if (!build("sky", sky_, false) || !build("lit", lit_, true) || !build("water", water_, true) ||
            !build("bubble", bubble_, true) || !build("ui", ui_, true) || !build("post", post_, false))
            return false;

        cbFrame_ = makeConstantBuffer(sizeof(FrameCB));
        cbDraw_ = makeConstantBuffer(sizeof(DrawCB));
        cbPost_ = makeConstantBuffer(sizeof(PostCB));
        if (!cbFrame_ || !cbDraw_ || !cbPost_) return false;

        D3D11_RASTERIZER_DESC rd = {};
        rd.FillMode = D3D11_FILL_SOLID;
        rd.CullMode = D3D11_CULL_NONE;  // two-sided geometry everywhere
        rd.DepthClipEnable = TRUE;
        dev_->CreateRasterizerState(&rd, &rsNoCull_);

        D3D11_DEPTH_STENCIL_DESC dd = {};
        dd.DepthEnable = TRUE;
        dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
        dd.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
        dev_->CreateDepthStencilState(&dd, &dsOpaque_);
        dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        dev_->CreateDepthStencilState(&dd, &dsNoWrite_);
        dd.DepthEnable = FALSE;
        dev_->CreateDepthStencilState(&dd, &dsOff_);

        D3D11_BLEND_DESC bd = {};
        bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        dev_->CreateBlendState(&bd, &blendOff_);
        bd.RenderTarget[0].BlendEnable = TRUE;
        bd.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
        bd.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
        bd.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
        bd.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
        dev_->CreateBlendState(&bd, &blendAlpha_);

        D3D11_SAMPLER_DESC sm = {};
        sm.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sm.ComparisonFunc = D3D11_COMPARISON_NEVER;
        sm.MaxLOD = D3D11_FLOAT32_MAX;
        dev_->CreateSamplerState(&sm, &sampler_);

        D3D11_BUFFER_DESC ub = {};
        ub.ByteWidth = static_cast<UINT>(kUiCapacity * sizeof(Vertex));
        ub.Usage = D3D11_USAGE_DYNAMIC;
        ub.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        ub.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(dev_->CreateBuffer(&ub, nullptr, &uiVb_))) return false;

        return makeTargets();
    }

    const char* name() const override { return "Direct3D 11 (HLSL)"; }
    bool clipZeroToOne() const override { return true; }
    void setVSync(bool on) override { vsync_ = on; }

    void resize(int w, int h) override {
        if (w <= 0 || h <= 0 || (w == w_ && h == h_)) return;
        w_ = w;
        h_ = h;
        ctx_->OMSetRenderTargets(0, nullptr, nullptr);
        backRtv_.Reset();
        swap_->ResizeBuffers(0, static_cast<UINT>(w), static_cast<UINT>(h), DXGI_FORMAT_UNKNOWN, 0);
        makeTargets();
    }

    MeshId createMesh(const MeshData& m) override {
        if (m.empty()) return {};
        Mesh g;
        g.count = static_cast<UINT>(m.i.size());
        D3D11_BUFFER_DESC bd = {};
        D3D11_SUBRESOURCE_DATA sd = {};
        bd.ByteWidth = static_cast<UINT>(m.v.size() * sizeof(Vertex));
        bd.Usage = D3D11_USAGE_IMMUTABLE;
        bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        sd.pSysMem = m.v.data();
        if (FAILED(dev_->CreateBuffer(&bd, &sd, &g.vb))) return {};
        bd.ByteWidth = static_cast<UINT>(m.i.size() * sizeof(uint32_t));
        bd.BindFlags = D3D11_BIND_INDEX_BUFFER;
        sd.pSysMem = m.i.data();
        if (FAILED(dev_->CreateBuffer(&bd, &sd, &g.ib))) return {};
        meshes_.push_back(g);
        return {static_cast<uint32_t>(meshes_.size())};
    }

    void beginFrame(const FrameParams& f) override {
        frame_ = f;
        resize(f.width, f.height);

        FrameCB cb = {};
        std::memcpy(cb.viewProj, f.viewProj.m, sizeof cb.viewProj);
        set4(cb.camTime, f.camPos.x, f.camPos.y, f.camPos.z, f.time);
        set4(cb.sun, f.sunDir.x, f.sunDir.y, f.sunDir.z, f.sunIntensity);
        set4(cb.fog, f.fogDensity, 0, 0, 0);
        set4(cb.skyRight, f.skyRight.x, f.skyRight.y, f.skyRight.z, 0);
        set4(cb.skyUp, f.skyUp.x, f.skyUp.y, f.skyUp.z, 0);
        set4(cb.skyFwd, f.skyFwd.x, f.skyFwd.y, f.skyFwd.z, 0);
        ctx_->UpdateSubresource(cbFrame_.Get(), 0, nullptr, &cb, 0, 0);

        ID3D11Buffer* bufs[3] = {cbFrame_.Get(), cbDraw_.Get(), cbPost_.Get()};
        ctx_->VSSetConstantBuffers(0, 3, bufs);
        ctx_->PSSetConstantBuffers(0, 3, bufs);
        ctx_->PSSetSamplers(0, 1, sampler_.GetAddressOf());
        ctx_->RSSetState(rsNoCull_.Get());
        ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        ctx_->OMSetRenderTargets(1, scene_.rtv.GetAddressOf(), dsv_.Get());
        setViewport(w_, h_);
        const float clear[4] = {0.80f, 0.96f, 1.0f, 1.0f};
        ctx_->ClearRenderTargetView(scene_.rtv.Get(), clear);
        ctx_->ClearDepthStencilView(dsv_.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

        // Sky: fullscreen triangle generated from SV_VertexID.
        ctx_->OMSetDepthStencilState(dsOff_.Get(), 0);
        ctx_->OMSetBlendState(blendOff_.Get(), nullptr, 0xffffffffu);
        bindShader(sky_);
        ctx_->Draw(3, 0);
        current_ = -1;
    }

    void draw(MeshId mesh, Material material, const Mat4& model, const DrawParams& p) override {
        if (!mesh.valid() || mesh.id > meshes_.size()) return;
        if (current_ != static_cast<int>(material)) {
            current_ = static_cast<int>(material);
            bindShader(material == Material::Lit ? lit_ : (material == Material::Water ? water_ : bubble_));
            if (material == Material::Lit) {
                ctx_->OMSetDepthStencilState(dsOpaque_.Get(), 0);
                ctx_->OMSetBlendState(blendOff_.Get(), nullptr, 0xffffffffu);
            } else {
                ctx_->OMSetDepthStencilState(dsNoWrite_.Get(), 0);
                ctx_->OMSetBlendState(blendAlpha_.Get(), nullptr, 0xffffffffu);
            }
        }
        DrawCB cb = {};
        std::memcpy(cb.model, model.m, sizeof cb.model);
        set4(cb.tint, p.tint.x, p.tint.y, p.tint.z, p.tint.w);
        set4(cb.params, p.gloss, p.windows, p.emissive, 0);
        ctx_->UpdateSubresource(cbDraw_.Get(), 0, nullptr, &cb, 0, 0);

        const Mesh& g = meshes_[mesh.id - 1];
        const UINT stride = sizeof(Vertex), offset = 0;
        ctx_->IASetVertexBuffers(0, 1, g.vb.GetAddressOf(), &stride, &offset);
        ctx_->IASetIndexBuffer(g.ib.Get(), DXGI_FORMAT_R32_UINT, 0);
        ctx_->DrawIndexed(g.count, 0, 0);
    }

    void renderPost() override {
        ctx_->OMSetDepthStencilState(dsOff_.Get(), 0);
        ctx_->OMSetBlendState(blendOff_.Get(), nullptr, 0xffffffffu);
        bindShader(post_);

        const bool bloomOn = frame_.bloom > 0.001f;
        if (bloomOn) {
            pass(bloomA_.rtv.Get(), bloomA_.w, bloomA_.h, scene_.srv.Get(), nullptr, 0, 1.0f / static_cast<float>(w_),
                 1.0f / static_cast<float>(h_), 0, 0);
            const float tx = 1.0f / static_cast<float>(bloomA_.w), ty = 1.0f / static_cast<float>(bloomA_.h);
            for (int i = 0; i < 2; ++i) {  // two blur iterations for a wide, dreamy glow
                pass(bloomB_.rtv.Get(), bloomB_.w, bloomB_.h, bloomA_.srv.Get(), nullptr, 1, tx, ty, 1, 0);
                pass(bloomA_.rtv.Get(), bloomA_.w, bloomA_.h, bloomB_.srv.Get(), nullptr, 1, tx, ty, 0, 1);
            }
        }
        pass(backRtv_.Get(), w_, h_, scene_.srv.Get(), bloomOn ? bloomA_.srv.Get() : scene_.srv.Get(), 2, 0, 0, 0, 0);
    }

    void drawUi(const std::vector<Vertex>& tris) override {
        if (tris.empty()) return;
        const UINT n = static_cast<UINT>(std::min<size_t>(tris.size() / 3 * 3, kUiCapacity));
        D3D11_MAPPED_SUBRESOURCE map;
        if (FAILED(ctx_->Map(uiVb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &map))) return;
        std::memcpy(map.pData, tris.data(), n * sizeof(Vertex));
        ctx_->Unmap(uiVb_.Get(), 0);

        ctx_->OMSetRenderTargets(1, backRtv_.GetAddressOf(), nullptr);
        setViewport(w_, h_);
        ctx_->OMSetDepthStencilState(dsOff_.Get(), 0);
        ctx_->OMSetBlendState(blendAlpha_.Get(), nullptr, 0xffffffffu);
        bindShader(ui_);
        const UINT stride = sizeof(Vertex), offset = 0;
        ctx_->IASetVertexBuffers(0, 1, uiVb_.GetAddressOf(), &stride, &offset);
        ctx_->Draw(n, 0);
    }

    void endFrame() override { swap_->Present(vsync_ ? 1 : 0, 0); }

private:
    static void set4(float* d, float a, float b, float c, float e) { d[0] = a; d[1] = b; d[2] = c; d[3] = e; }

    void setViewport(int w, int h) {
        D3D11_VIEWPORT vp = {0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h), 0.0f, 1.0f};
        ctx_->RSSetViewports(1, &vp);
    }

    void bindShader(const Shader& s) {
        ctx_->IASetInputLayout(s.layout.Get());  // null for the attribute-less sky / post shaders
        ctx_->VSSetShader(s.vs.Get(), nullptr, 0);
        ctx_->PSSetShader(s.ps.Get(), nullptr, 0);
    }

    ComPtr<ID3D11Buffer> makeConstantBuffer(size_t bytes) {
        D3D11_BUFFER_DESC bd = {};
        bd.ByteWidth = static_cast<UINT>((bytes + 15) & ~size_t(15));
        bd.Usage = D3D11_USAGE_DEFAULT;
        bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        ComPtr<ID3D11Buffer> b;
        dev_->CreateBuffer(&bd, nullptr, &b);
        return b;
    }

    bool compile(const std::string& file, const char* entry, const char* profile, ComPtr<ID3DBlob>& blob) {
        ComPtr<ID3DBlob> err;
        const HRESULT hr = D3DCompileFromFile(toWide(file).c_str(), nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, entry, profile,
                                              D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &blob, &err);
        if (FAILED(hr)) {
            std::fprintf(stderr, "[d3d11] %s (%s) failed:\n%s\n", file.c_str(), entry,
                         err ? static_cast<const char*>(err->GetBufferPointer()) : "file not found");
            return false;
        }
        return true;
    }

    bool build(const std::string& name, Shader& s, bool withLayout) {
        const std::string path = dir_ + "/hlsl/" + name + ".hlsl";
        ComPtr<ID3DBlob> vsb, psb;
        if (!compile(path, "VSMain", "vs_5_0", vsb) || !compile(path, "PSMain", "ps_5_0", psb)) return false;
        if (FAILED(dev_->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr, &s.vs))) return false;
        if (FAILED(dev_->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr, &s.ps))) return false;
        if (withLayout) {
            const D3D11_INPUT_ELEMENT_DESC el[] = {
                {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
                {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
            };
            if (FAILED(dev_->CreateInputLayout(el, 3, vsb->GetBufferPointer(), vsb->GetBufferSize(), &s.layout))) return false;
        }
        return true;
    }

    void pass(ID3D11RenderTargetView* dst, int vw, int vh, ID3D11ShaderResourceView* t0, ID3D11ShaderResourceView* t1, int mode,
              float tx, float ty, float dx, float dy) {
        ctx_->OMSetRenderTargets(1, &dst, nullptr);
        setViewport(vw, vh);
        PostCB cb = {};
        set4(cb.post, static_cast<float>(mode), 0.72f, frame_.bloom, 0);
        set4(cb.texelDir, tx, ty, dx, dy);
        ctx_->UpdateSubresource(cbPost_.Get(), 0, nullptr, &cb, 0, 0);
        ID3D11ShaderResourceView* srvs[2] = {t0, t1 ? t1 : t0};
        ctx_->PSSetShaderResources(0, 2, srvs);
        ctx_->Draw(3, 0);
        ID3D11ShaderResourceView* none[2] = {nullptr, nullptr};  // never leave a texture bound while it is a render target
        ctx_->PSSetShaderResources(0, 2, none);
    }

    bool makeTarget(Target& t, int w, int h) {
        t = Target{};
        t.w = w;
        t.h = h;
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = static_cast<UINT>(w);
        d.Height = static_cast<UINT>(h);
        d.MipLevels = 1;
        d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        return SUCCEEDED(dev_->CreateTexture2D(&d, nullptr, &t.tex)) && SUCCEEDED(dev_->CreateRenderTargetView(t.tex.Get(), nullptr, &t.rtv)) &&
               SUCCEEDED(dev_->CreateShaderResourceView(t.tex.Get(), nullptr, &t.srv));
    }

    bool makeTargets() {
        ComPtr<ID3D11Texture2D> back;
        if (FAILED(swap_->GetBuffer(0, IID_PPV_ARGS(&back)))) return false;
        if (FAILED(dev_->CreateRenderTargetView(back.Get(), nullptr, &backRtv_))) return false;

        D3D11_TEXTURE2D_DESC dd = {};
        dd.Width = static_cast<UINT>(w_);
        dd.Height = static_cast<UINT>(h_);
        dd.MipLevels = 1;
        dd.ArraySize = 1;
        dd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
        dd.SampleDesc.Count = 1;
        dd.Usage = D3D11_USAGE_DEFAULT;
        dd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
        depthTex_.Reset();
        dsv_.Reset();
        if (FAILED(dev_->CreateTexture2D(&dd, nullptr, &depthTex_)) || FAILED(dev_->CreateDepthStencilView(depthTex_.Get(), nullptr, &dsv_)))
            return false;

        const int hw = std::max(1, w_ / 2), hh = std::max(1, h_ / 2);
        return makeTarget(scene_, w_, h_) && makeTarget(bloomA_, hw, hh) && makeTarget(bloomB_, hw, hh);
    }

    std::string dir_;
    HWND hwnd_;
    int w_, h_;
    bool vsync_ = true;
    FrameParams frame_;
    int current_ = -1;

    ComPtr<ID3D11Device> dev_;
    ComPtr<ID3D11DeviceContext> ctx_;
    ComPtr<IDXGISwapChain> swap_;
    ComPtr<ID3D11RenderTargetView> backRtv_;
    ComPtr<ID3D11Texture2D> depthTex_;
    ComPtr<ID3D11DepthStencilView> dsv_;
    Target scene_, bloomA_, bloomB_;
    Shader sky_, lit_, water_, bubble_, ui_, post_;
    ComPtr<ID3D11Buffer> cbFrame_, cbDraw_, cbPost_, uiVb_;
    ComPtr<ID3D11RasterizerState> rsNoCull_;
    ComPtr<ID3D11DepthStencilState> dsOpaque_, dsNoWrite_, dsOff_;
    ComPtr<ID3D11BlendState> blendOff_, blendAlpha_;
    ComPtr<ID3D11SamplerState> sampler_;
    std::vector<Mesh> meshes_;
};

}  // namespace

std::unique_ptr<IRenderer> createD3D11Renderer(const std::string& shaderDir, void* nativeWindow, int width, int height) {
    auto r = std::make_unique<RendererD3D11>(shaderDir, static_cast<HWND>(nativeWindow), width, height);
    if (!r->init()) return nullptr;
    return r;
}

}  // namespace fruti

#endif  // _WIN32
