#pragma once

#include "shader-compiler/types.hpp"

#include <span>
#include <spirv-reflect/spirv_reflect.h>

#include <cstdint>


class SPIRVReflector {
public:
    std::shared_ptr<ShaderReflection> reflect(std::span<uint8_t> spirv);

private:
    static DescriptorType convertType(SpvReflectDescriptorType type);
};