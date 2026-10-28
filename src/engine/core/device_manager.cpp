#include "engine/core/device_manager.hpp"

void NvrhiMessageCallback::message(nvrhi::MessageSeverity severity, const char* messageText) {
    switch(severity) {
        case nvrhi::MessageSeverity::Info: spdlog::info(messageText); break;
        case nvrhi::MessageSeverity::Warning: spdlog::warn(messageText); break;
        case nvrhi::MessageSeverity::Error: spdlog::error(messageText); break;
        case nvrhi::MessageSeverity::Fatal: spdlog::critical(messageText); break;
    }
}
