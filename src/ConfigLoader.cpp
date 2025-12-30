#include "ConfigLoader.h"

void ConfigLoader::LoadConfigs() {
    logger::info("Loading TemperedItemDistribution config...");

    // Load distribution settings
    auto distributionSettings = LoadDistributionConfig();
    NPCDistributor::SetDistributionSettings(distributionSettings);
}

NPCDistributor::DistributionSettings ConfigLoader::LoadDistributionConfig() {
    NPCDistributor::DistributionSettings settings;  // Use defaults

    std::filesystem::path configPath = "Data/SKSE/Plugins/TemperedItemDistribution.ini";

    if (!std::filesystem::exists(configPath)) {
        logger::info("No TemperedItemDistribution.ini found, using default settings");
        return settings;
    }

    logger::info("Loading distribution config: TemperedItemDistribution.ini");

    try {
        std::ifstream file(configPath);
        if (!file.is_open()) {
            logger::warn("Failed to open TemperedItemDistribution.ini, using defaults");
            return settings;
        }

        std::string line;
        while (std::getline(file, line)) {
            // Trim whitespace
            line.erase(0, line.find_first_not_of(" \t\r\n"));
            line.erase(line.find_last_not_of(" \t\r\n") + 1);

            // Skip empty lines, comments, and section headers
            if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') {
                continue;
            }

            // Parse key = value
            size_t equalPos = line.find('=');
            if (equalPos == std::string::npos) {
                continue;
            }

            std::string key = line.substr(0, equalPos);
            std::string value = line.substr(equalPos + 1);

            // Trim key and value
            key.erase(0, key.find_first_not_of(" \t"));
            key.erase(key.find_last_not_of(" \t") + 1);
            value.erase(0, value.find_first_not_of(" \t"));
            value.erase(value.find_last_not_of(" \t") + 1);

            // Parse values
            try {
                if (key == "temperChanceMin") {
                    settings.temperChanceMin = std::stof(value);
                } else if (key == "temperChanceMax") {
                    settings.temperChanceMax = std::stof(value);
                } else if (key == "fineLevel") {
                    settings.fineLevel = std::stoi(value);
                } else if (key == "superiorLevel") {
                    settings.superiorLevel = std::stoi(value);
                } else if (key == "exquisiteLevel") {
                    settings.exquisiteLevel = std::stoi(value);
                } else if (key == "flawlessLevel") {
                    settings.flawlessLevel = std::stoi(value);
                } else if (key == "epicLevel") {
                    settings.epicLevel = std::stoi(value);
                } else if (key == "legendaryLevel") {
                    settings.legendaryLevel = std::stoi(value);
                } else if (key == "enableArmors") {
                    settings.enableArmors = (value == "true" || value == "1" || value == "True" || value == "TRUE");
                } else if (key == "enableWeapons") {
                    settings.enableWeapons = (value == "true" || value == "1" || value == "True" || value == "TRUE");
                }
            } catch (const std::exception& e) {
                logger::warn("Invalid value for {}: {} ({})", key, value, e.what());
            }
        }

        file.close();

    } catch (const std::exception& e) {
        logger::error("Error loading TemperedItemDistribution.ini: {}, using defaults", e.what());
    }

    return settings;
}
