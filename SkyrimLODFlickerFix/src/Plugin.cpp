#include "PCH.h"
#include "Hooks.h"

namespace
{
    void InitializeLogging()
    {
        auto path = SKSE::log::log_directory();
        if (!path) {
            SKSE::stl::report_and_fail("Failed to find SKSE log directory");
        }
        
        *path /= fmt::format("{}.log"sv, SKSE::PluginDeclaration::GetSingleton()->GetName());
        
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
        auto log = std::make_shared<spdlog::logger>("global log"s, std::move(sink));
        
        log->set_level(spdlog::level::info);
        log->flush_on(spdlog::level::info);
        
        spdlog::set_default_logger(std::move(log));
        spdlog::set_pattern("[%H:%M:%S.%e] [%l] %v"s);
        
        SKSE::log::info("{} v{}.{}.{}"sv, 
            SKSE::PluginDeclaration::GetSingleton()->GetName(),
            SKSE::PluginDeclaration::GetSingleton()->GetVersion().major(),
            SKSE::PluginDeclaration::GetSingleton()->GetVersion().minor(),
            SKSE::PluginDeclaration::GetSingleton()->GetVersion().patch());
    }

    void MessageHandler(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kDataLoaded:
            SKSE::log::info("Data loaded");
            break;
        case SKSE::MessagingInterface::kPostLoad:
            SKSE::log::info("Post load");
            break;
        case SKSE::MessagingInterface::kPostPostLoad:
            SKSE::log::info("Post post load - installing hooks");
            Hooks::Install();
            break;
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    InitializeLogging();
    
    SKSE::log::info("Loading LOD Flicker Fix");
    
    SKSE::Init(a_skse);
    
    // Register for SKSE messages
    auto messaging = SKSE::GetMessagingInterface();
    if (!messaging->RegisterListener(MessageHandler)) {
        SKSE::log::error("Failed to register messaging listener");
        return false;
    }
    
    // Allocate trampoline space for hooks
    SKSE::AllocTrampoline(128);
    
    SKSE::log::info("LOD Flicker Fix loaded successfully");
    
    return true;
}
