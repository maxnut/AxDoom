#pragma once

#include "shader-compiler/include_handler.hpp"
#include "shader-compiler/types.hpp"

class HLSLCompiler {
public:
    std::vector<uint8_t> compile(const ShaderCompileDesc& desc, IIncludeHandler&, std::string& errors);

private:
    static std::wstring getTarget(ShaderType stage);
    
    static std::wstring ToWString(const std::string& s) {
        return std::wstring(s.begin(), s.end());
    }
};