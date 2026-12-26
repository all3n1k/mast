// Copyright 2026 MetalSharp
// SPDX-License-Identifier: AGPL-3.0-only
//
// A program with Direct3D 9 and 11, whose DLLs may be of two engines: D3DMetal has no Direct3D 9. In the build for Rosetta 2 their
// functions have different calling conventions, and each object has to be called as its own engine says. Deadlock is such a program.
#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <d3d9.h>
#include <d3d11_3.h>
#include <dxgi1_2.h>
#include <stdio.h>

static int wrong;
static void is(const char *what, HRESULT r) { if (r) { wrong++; printf("  wrong: %s %lx\n", what, r); fflush(stdout); } }
#define ASK(o, i, to) is(#i, IUnknown_QueryInterface((IUnknown *)(o), &IID_##i, (void **)(to)))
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
    if (nine) IDirect3D9_Release(nine);
    printf("mixed: %d wrong\n", wrong);
    return wrong != 0;
}
