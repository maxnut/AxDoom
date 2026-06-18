#include "shader-compiler/include_handler.hpp"

#ifndef _WIN32
#include <dxc/WinAdapter.h>
template<typename T>
using WinSP = CComPtr<T>;
#else
#define WIN32_LEAN_AND_MEAN
#include <Unknwn.h>
#include <wrl.h>
template<typename T>
using WinSP = Microsoft::WRL::ComPtr<T>;
#endif
#include <dxc/dxcapi.h>

#include <atomic>

class DXCIncluder : public IDxcIncludeHandler {
public:
    DXCIncluder(IDxcUtils* utils, IIncludeHandler& handler) : m_utils(utils), m_handler(handler) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override;
    ULONG STDMETHODCALLTYPE AddRef() override;
    ULONG STDMETHODCALLTYPE Release() override;    

    HRESULT STDMETHODCALLTYPE LoadSource(LPCWSTR pFilename, IDxcBlob** ppIncludeSource) override;

private:
    static std::string ToString(const std::wstring& w) {
        return std::string(w.begin(), w.end());
    }

    static std::string ToString(LPCWSTR w) {
        return ToString(std::wstring(w));
    }

private:
    std::atomic<ULONG> m_ref;
    WinSP<IDxcUtils> m_utils;
    IIncludeHandler& m_handler;
};