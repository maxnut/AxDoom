#include "shader-compiler/spirv_reflector.hpp"
#include "shader-compiler/types.hpp"
#include "spirv-reflect/spirv_reflect.h"

std::shared_ptr<ShaderReflection> SPIRVReflector::reflect(std::span<uint8_t> spirv) {
    auto refl = std::make_shared<ShaderReflection>();

    spvReflectCreateShaderModule(
        spirv.size() * sizeof(uint8_t),
        spirv.data(),
        &refl->m_module
    );
    
    return refl;
}

DescriptorType SPIRVReflector::convertType(SpvReflectDescriptorType type) {
    switch (type) {
        case SPV_REFLECT_DESCRIPTOR_TYPE_UNIFORM_BUFFER:
            return DescriptorType::UniformBuffer;

        case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_BUFFER:
            return DescriptorType::StorageBuffer;

        case SPV_REFLECT_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER:
            return DescriptorType::CombinedImageSampler;

        case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLED_IMAGE:
            return DescriptorType::SampledImage;

        case SPV_REFLECT_DESCRIPTOR_TYPE_STORAGE_IMAGE:
            return DescriptorType::StorageImage;

        case SPV_REFLECT_DESCRIPTOR_TYPE_SAMPLER:
            return DescriptorType::Sampler;

        default:
            return DescriptorType::UniformBuffer;
    }
}