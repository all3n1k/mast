// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A program with Direct3D 9 and 11, whose DLLs may be of two engines: D3DMetal has no Direct3D 9. In the build for Rosetta 2 their
// functions have different calling conventions, and each object has to be called as its own engine says. Deadlock is such a program.
// It also draws its world by NVAPI's draws of several, which every engine that shows an NVIDIA card has to have.
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <d3d9.h>
#include <d3d11_3.h>
#include <dxgi1_2.h>
#include <d3dcompiler.h>
#include <stdio.h>

static int wrong;
static void is(const char *what, HRESULT r) { if (r) { wrong++; printf("  wrong: %s %lx\n", what, r); fflush(stdout); } }
#define ASK(o, i, to) is(#i, IUnknown_QueryInterface((IUnknown *)(o), &IID_##i, (void **)(to)))
typedef int (__cdecl *several)(ID3D11DeviceContext *, UINT, ID3D11Buffer *, UINT, UINT);

// Four draws of one call, each of its own quarter: the instance they start with says which.
static void draw_several(ID3D11Device *device, ID3D11DeviceContext *context) {
    static const char code[] =
        "float4 vs(float2 at : AT, float2 to : TO) : SV_Position { return float4(at + to, 0, 1); }"
        "float4 ps() : SV_Target { return float4(0, 1, 0, 1); }";
    static const float corners[] = { 0, 0, 0, 1, 1, 0, 1, 1 }, places[] = { -1, -1, 0, -1, -1, 0, 0, 0 };
    static const USHORT order[] = { 0, 1, 2, 2, 1, 3 };
    // The first word is no part of it, and the sixth of each is what the stride skips.
    UINT indexed[1 + 4 * 6], plain[1 + 4 * 5];
    memset(indexed, 0xff, sizeof indexed), memset(plain, 0xff, sizeof plain);
    for (UINT i = 0; i < 4; i++) {
        UINT a[] = { 6, 1, 0, 0, i }, b[] = { 4, 1, 0, i };
        memcpy(indexed + 1 + i * 6, a, sizeof a), memcpy(plain + 1 + i * 5, b, sizeof b);
    }
    HMODULE nvapi = LoadLibraryA("nvapi64.dll");
    void *(__cdecl *query)(UINT) = nvapi ? (void *)GetProcAddress(nvapi, "nvapi_QueryInterface") : NULL;
    several draws[2] = { query ? (several)query(0x59e890f9) : NULL, query ? (several)query(0xd4e26bbf) : NULL };
    is("NvAPI_D3D11_MultiDrawIndexedInstancedIndirect is there", draws[0] ? 0 : E_FAIL);
    is("NvAPI_D3D11_MultiDrawInstancedIndirect is there", draws[1] ? 0 : E_FAIL);
    ID3DBlob *vs = NULL, *ps = NULL;
    is("D3DCompile vs", D3DCompile(code, sizeof code - 1, NULL, NULL, NULL, "vs", "vs_4_0", 0, 0, &vs, NULL));
    is("D3DCompile ps", D3DCompile(code, sizeof code - 1, NULL, NULL, NULL, "ps", "ps_4_0", 0, 0, &ps, NULL));
    if (!vs || !ps) return;
    ID3D11VertexShader *vertex; ID3D11PixelShader *pixel; ID3D11InputLayout *layout; ID3D11RasterizerState *state;
    ID3D11Texture2D *target, *copy; ID3D11RenderTargetView *view; ID3D11Buffer *buffers[5];
    D3D11_INPUT_ELEMENT_DESC in[] = { { "AT", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
                                      { "TO", 0, DXGI_FORMAT_R32G32_FLOAT, 1, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1 } };
    is("CreateVertexShader", ID3D11Device_CreateVertexShader(device, ID3D10Blob_GetBufferPointer(vs), ID3D10Blob_GetBufferSize(vs), NULL, &vertex));
    is("CreatePixelShader", ID3D11Device_CreatePixelShader(device, ID3D10Blob_GetBufferPointer(ps), ID3D10Blob_GetBufferSize(ps), NULL, &pixel));
    is("CreateInputLayout", ID3D11Device_CreateInputLayout(device, in, 2, ID3D10Blob_GetBufferPointer(vs), ID3D10Blob_GetBufferSize(vs), &layout));
    struct { const void *data; UINT size, bind, misc; } of[] = {
        { corners, sizeof corners, D3D11_BIND_VERTEX_BUFFER, 0 }, { places, sizeof places, D3D11_BIND_VERTEX_BUFFER, 0 },
        { order, sizeof order, D3D11_BIND_INDEX_BUFFER, 0 }, { indexed, sizeof indexed, 0, D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS },
        { plain, sizeof plain, 0, D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS } };
    for (int i = 0; i < 5; i++) {
        D3D11_BUFFER_DESC desc = { of[i].size, D3D11_USAGE_DEFAULT, of[i].bind, 0, of[i].misc, 0 };
        D3D11_SUBRESOURCE_DATA data = { of[i].data, 0, 0 };
        is("CreateBuffer", ID3D11Device_CreateBuffer(device, &desc, &data, &buffers[i]));
    }
    D3D11_TEXTURE2D_DESC desc = { 64, 64, 1, 1, DXGI_FORMAT_R8G8B8A8_UNORM, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET, 0, 0 };
    is("CreateTexture2D", ID3D11Device_CreateTexture2D(device, &desc, NULL, &target));
    desc.Usage = D3D11_USAGE_STAGING, desc.BindFlags = 0, desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    is("CreateTexture2D to read", ID3D11Device_CreateTexture2D(device, &desc, NULL, &copy));
    D3D11_RASTERIZER_DESC both = { D3D11_FILL_SOLID, D3D11_CULL_NONE, 0, 0, 0, 0, 1, 0, 0, 0 };
    is("CreateRasterizerState", ID3D11Device_CreateRasterizerState(device, &both, &state));
    if (wrong) return;
    is("CreateRenderTargetView", ID3D11Device_CreateRenderTargetView(device, (ID3D11Resource *)target, NULL, &view));
    D3D11_VIEWPORT port = { 0, 0, 64, 64, 0, 1 };
    UINT strides[] = { 8, 8 }, offsets[] = { 0, 0 };
    ID3D11DeviceContext_OMSetRenderTargets(context, 1, &view, NULL);
    ID3D11DeviceContext_RSSetViewports(context, 1, &port);
    ID3D11DeviceContext_RSSetState(context, state);
    ID3D11DeviceContext_IASetInputLayout(context, layout);
    ID3D11DeviceContext_IASetVertexBuffers(context, 0, 2, buffers, strides, offsets);
    ID3D11DeviceContext_IASetIndexBuffer(context, buffers[2], DXGI_FORMAT_R16_UINT, 0);
    ID3D11DeviceContext_VSSetShader(context, vertex, NULL, 0);
    ID3D11DeviceContext_PSSetShader(context, pixel, NULL, 0);
    for (int plainly = 0; plainly < 2; plainly++) {
        for (UINT count = 0; count <= 4; count += 2) {
            float red[] = { 1, 0, 0, 1 };
            ID3D11DeviceContext_ClearRenderTargetView(context, view, red);
            ID3D11DeviceContext_IASetPrimitiveTopology(context, plainly ? D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP : D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            is("the draws", draws[plainly](context, count, buffers[3 + plainly], 4, plainly ? 20 : 24));
            ID3D11DeviceContext_CopyResource(context, (ID3D11Resource *)copy, (ID3D11Resource *)target);
            D3D11_MAPPED_SUBRESOURCE map;
            is("Map", ID3D11DeviceContext_Map(context, (ID3D11Resource *)copy, 0, D3D11_MAP_READ, 0, &map));
            UINT green = 0;
            for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) green += ((UINT *)((char *)map.pData + y * map.RowPitch))[x] == 0xff00ff00;
            ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)copy, 0);
            if (green != count * 1024) { wrong++; printf("  wrong: %u draws%s made %u pixels, not %u\n", count, plainly ? "" : " with indices", green, count * 1024); }
        }
    }
    is("no buffer is an error", draws[0](context, 1, NULL, 0, 20) ? 0 : E_FAIL);
}

int main(void) {
    IDirect3D9 *nine = Direct3DCreate9(D3D_SDK_VERSION);
    D3DADAPTER_IDENTIFIER9 card;
    is("Direct3DCreate9", nine ? 0 : E_FAIL);
    if (nine) is("GetAdapterIdentifier", IDirect3D9_GetAdapterIdentifier(nine, 0, 0, &card));
    IDXGIFactory1 *factory = NULL;
    IDXGIFactory2 *factory2 = NULL;
    IDXGIAdapter *adapter = NULL;
    is("CreateDXGIFactory1", CreateDXGIFactory1(&IID_IDXGIFactory1, (void **)&factory));
    ASK(factory, IDXGIFactory2, &factory2);
    is("EnumAdapters", IDXGIFactory1_EnumAdapters(factory, 0, &adapter));
    ID3D11Device *device = NULL;
    ID3D11Device1 *device1 = NULL;
    ID3D11DeviceContext *context = NULL;
    is("D3D11CreateDevice", D3D11CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, NULL, 0, NULL, 0, D3D11_SDK_VERSION, &device, NULL, &context));
    if (wrong) return 1;
    ASK(device, ID3D11Device1, &device1);
    D3D11_RASTERIZER_DESC how = { D3D11_FILL_SOLID, D3D11_CULL_BACK, 0, 0, 0, 0, 1, 0, 0, 0 };
    ID3D11RasterizerState *state = NULL;
    ID3D11RasterizerState1 *state1 = NULL;
    is("CreateRasterizerState", ID3D11Device_CreateRasterizerState(device, &how, &state));
    ASK(state, ID3D11RasterizerState1, &state1);
    // By the methods that only the newer interfaces have.
    D3D11_RASTERIZER_DESC1 how1 = { D3D11_FILL_SOLID, D3D11_CULL_NONE, 1, 0, 0, 0, 1, 0, 0, 0, 0 }, got = { 0 };
    ID3D11RasterizerState1 *other = NULL;
    is("CreateRasterizerState1", ID3D11Device1_CreateRasterizerState1(device1, &how1, &other));
    if (other) { ID3D11RasterizerState1_GetDesc1(other, &got); is("GetDesc1", memcmp(&got, &how1, sizeof got) ? E_FAIL : 0); }
    draw_several(device, context);
    if (nine) IDirect3D9_Release(nine);
    printf("mixed: %d wrong\n", wrong);
    return wrong != 0;
}
