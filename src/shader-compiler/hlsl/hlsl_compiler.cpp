#include "shader-compiler/hlsl/hlsl_compiler.hpp"
#include "shader-compiler/hlsl/dxc_includer.hpp"

#include <dxc/dxcapi.h>

std::vector<uint8_t> HLSLCompiler::compile(const ShaderCompileDesc& desc, IIncludeHandler& includes, std::string& errors) {
    WinSP<IDxcUtils> utils;
    WinSP<IDxcCompiler3> compiler;

    DxcCreateInstance(CLSID_DxcUtils, IID_PPV_ARGS(&utils));
    DxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&compiler));

    DxcBuffer buffer{};
    buffer.Ptr = desc.source.data();
    buffer.Size = desc.source.size();
    buffer.Encoding = DXC_CP_UTF8;

    std::vector<LPCWSTR> args;

    args.push_back(L"-spirv");
    // args.push_back(L"-fvk-use-dx-layout");
    args.push_back(L"-fspv-target-env=vulkan1.2");
    #define SHIFT(num) \
    args.push_back(L"-fvk-u-shift"); args.push_back(L"384"); args.push_back(num); \
    args.push_back(L"-fvk-b-shift"); args.push_back(L"256"); args.push_back(num); \
    args.push_back(L"-fvk-s-shift"); args.push_back(L"128"); args.push_back(num) 

    SHIFT(L"0");
    SHIFT(L"1");
    SHIFT(L"2");
    SHIFT(L"3");
    SHIFT(L"4");
    SHIFT(L"5");
    SHIFT(L"6");
    SHIFT(L"7");

    args.push_back(L"-DSPIRV");

    if (desc.optimize)
        args.push_back(L"-O3");
    else
        args.push_back(L"-Od");

    if (desc.debugInfo)
        args.push_back(L"-Zi");

    std::wstring entry = ToWString(desc.entryPoint);
    std::wstring target = getTarget(desc.stage);

    args.push_back(L"-E");
    args.push_back(entry.c_str());

    args.push_back(L"-T");
    args.push_back(target.c_str());

    // Defines
    std::vector<std::wstring> defineStorage;
    for (auto& d : desc.defines) {
        defineStorage.push_back(L"-D");
        defineStorage.push_back(ToWString(d.name + "=" + d.value));
    }
    for (auto& s : defineStorage)
        args.push_back(s.c_str());

    // Include handler
#ifdef _WIN32
    WinSP<DXCIncluder> includeHandler =
        new DXCIncluder(utils.Get(), includes);

    WinSP<IDxcResult> result;
    compiler->Compile(
        &buffer,
        args.data(),
        static_cast<UINT32>(args.size()),
        includeHandler.Get(),
        IID_PPV_ARGS(&result)
    );
#else
    WinSP<DXCIncluder> includeHandler =
        new DXCIncluder(utils, includes);

    WinSP<IDxcResult> result;
    compiler->Compile(
        &buffer,
        args.data(),
        static_cast<UINT32>(args.size()),
        includeHandler,
        IID_PPV_ARGS(&result)
    );
#endif

    // Errors
    WinSP<IDxcBlobUtf8> errBlob;
    result->GetOutput(DXC_OUT_ERRORS, IID_PPV_ARGS(&errBlob), nullptr);

    if (errBlob && errBlob->GetStringLength() > 0) {
        errors = errBlob->GetStringPointer();
    }

    HRESULT status;
    result->GetStatus(&status);
    if (FAILED(status)) {
        return {};
    }

    // SPIR-V
    WinSP<IDxcBlob> spirvBlob;
    result->GetOutput(DXC_OUT_OBJECT, IID_PPV_ARGS(&spirvBlob), nullptr);

    size_t count = spirvBlob->GetBufferSize() / sizeof(uint8_t);

    std::vector<uint8_t> spirv(count);
    memcpy(spirv.data(), spirvBlob->GetBufferPointer(), spirvBlob->GetBufferSize());

    return spirv;
}

std::wstring HLSLCompiler::getTarget(ShaderType stage) {
    switch (stage) {
        case ShaderType::Vertex: return L"vs_6_0";
        case ShaderType::Pixel: return L"ps_6_0";
        case ShaderType::Compute: return L"cs_6_0";
        case ShaderType::Count: break;
    }
    return L"";
}