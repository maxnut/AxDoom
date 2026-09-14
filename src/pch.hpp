#pragma once

#define GLFW_INCLUDE_VULKAN
#define IMGUI_DEFINE_MATH_OPERATORS

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <cstdint>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <stdexcept>
#include <iostream>
#include <fstream>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>
#include <glm/gtx/transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>
#include <nvrhi/nvrhi.h>
#include <nvrhi/utils.h>
#include "nvrhi/vulkan.h"
#include <vulkan/vulkan.hpp>
#include <ankerl/unordered_dense.h>
#include <GLFW/glfw3.h>
#include <spdlog/spdlog.h>
#undef PlaySound
#define AUDIO_DEVICE_SAMPLE_RATE           48000
#include "raudio/raudio.h"