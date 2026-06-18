#include "shader-compiler/shader_compiler.hpp"
#include "shader-compiler/file_include_handler.hpp"
// #include "shader-compiler/glsl/glsl_compiler.hpp"
#include "shader-compiler/hlsl/hlsl_compiler.hpp"

ShaderCompileResult ShaderCompiler::compile(const ShaderCompileDesc& desc) {
    ShaderCompileResult result;

    FileIncludeHandler includes(desc.includeDirs);

    std::string errors;
    std::vector<uint8_t> spirv;

    if (desc.language == ShaderLanguage::GLSL) {
        errors = "GLSL not supported";
        // GLSLCompiler compiler;
        // spirv = compiler.compile(desc, includes, errors);
    } else {
        HLSLCompiler compiler;
        spirv = compiler.compile(desc, includes, errors);
    }

    if (spirv.empty()) {
        result.errors = errors;
        return result;
    }

    result.spirv = std::move(spirv);
    result.success = true;
    return result;
}