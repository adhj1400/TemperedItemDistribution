#pragma once

#include "NPCDistributor.h"

class ConfigLoader {
public:
    ConfigLoader() = delete;

    static void LoadConfigs();
    static NPCDistributor::DistributionSettings LoadDistributionConfig();
};
