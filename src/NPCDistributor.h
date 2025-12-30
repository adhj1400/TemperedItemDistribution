#pragma once

namespace NPCDistributor {
    struct DistributionSettings {
        float temperChanceMin = 0.5f;
        float temperChanceMax = 0.9f;
        int legendaryLevel = 50;
        int epicLevel = 40;
        int flawlessLevel = 30;
        int exquisiteLevel = 20;
        int superiorLevel = 10;
        int fineLevel = 5;
        bool enableArmors = true;
        bool enableWeapons = true;
    };

    void SetDistributionSettings(const DistributionSettings& settings);
    void Install();
    void Clear();

    // Process actor's inventory if not already done (called from InitWornArmor hook)
    void ProcessActorIfNeeded(RE::Actor* a_actor);

    // Serialization
    void Save(SKSE::SerializationInterface* a_intfc);
    void Load(SKSE::SerializationInterface* a_intfc);
    void Revert(SKSE::SerializationInterface* a_intfc);
}
