#include "shader-compiler/hlsl/dxc_includer.hpp"

HRESULT STDMETHODCALLTYPE DXCIncluder::LoadSource(LPCWSTR pFilename, IDxcBlob** ppIncludeSource) {
    std::string filename = ToString(pFilename);

    auto content = m_handler.load(filename, "");

    if (!content) {
        return E_FAIL;
    }

    WinSP<IDxcBlobEncoding> blob;
    m_utils->CreateBlob(
        content->data(),
        static_cast<UINT32>(content->size()),
        DXC_CP_UTF8,
        &blob
    );

    *ppIncludeSource = blob.Detach();
    return S_OK;
}

HRESULT STDMETHODCALLTYPE DXCIncluder::QueryInterface(REFIID riid, void** ppvObject) {
    if (ppvObject == nullptr) return E_POINTER;

    if (riid == __uuidof(IUnknown) || riid == __uuidof(IDxcIncludeHandler)) {
        *ppvObject = static_cast<IDxcIncludeHandler*>(this);
        AddRef();
        return S_OK;
    }

    *ppvObject = nullptr;
    return E_NOINTERFACE;
}

ULONG STDMETHODCALLTYPE DXCIncluder::AddRef() {
    return ++m_ref;
}

ULONG STDMETHODCALLTYPE DXCIncluder::Release() {
    ULONG count = --m_ref;
    if (count == 0) delete this;
    return count;
}