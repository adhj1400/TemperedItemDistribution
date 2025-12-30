#include "ConfigLoader.h"
#include "NPCDistributor.h"

namespace {
    void InitializeLog() {
        auto path = logger::log_directory();
        if (!path) {
            return;
        }

        *path /= "TemperedItemDistribution.log"sv;
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);

        auto log = std::make_shared<spdlog::logger>("global log"s, std::move(sink));
        log->set_level(spdlog::level::info);
        log->flush_on(spdlog::level::info);

        spdlog::set_default_logger(std::move(log));
        spdlog::set_pattern("%g(%#): [%l] %v"s);
    }
}

namespace {
    void OnSave(SKSE::SerializationInterface* a_intfc) { NPCDistributor::Save(a_intfc); }

    void OnLoad(SKSE::SerializationInterface* a_intfc) { NPCDistributor::Load(a_intfc); }

    void OnRevert(SKSE::SerializationInterface* a_intfc) { NPCDistributor::Revert(a_intfc); }
}

SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    InitializeLog();
    logger::info("TemperedItemDistribution v1.0.0");

    SKSE::Init(skse);

    // Setup serialization
    auto serialization = SKSE::GetSerializationInterface();
    serialization->SetUniqueID('TITD');
    serialization->SetSaveCallback(OnSave);
    serialization->SetLoadCallback(OnLoad);
    serialization->SetRevertCallback(OnRevert);

    // Install NPC distribution
    NPCDistributor::Install();

    // Register for game events
    SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* message) {
        if (message->type == SKSE::MessagingInterface::kDataLoaded) {
            logger::info("Data loaded, loading configurations...");
            ConfigLoader::LoadConfigs();
            logger::info("TemperedItemDistribution initialized successfully");
        }
    });

    return true;
}
