#include "NPCDistributor.h"

namespace NPCDistributor {
    // Track which actors we've already processed
    std::unordered_set<RE::FormID> processedActors;
    std::shared_mutex processedActorsMutex;

    // Configuration
    DistributionSettings settings;
    std::shared_mutex settingsMutex;

    void SetDistributionSettings(const DistributionSettings& newSettings) {
        std::unique_lock lock(settingsMutex);
        settings = newSettings;

        // Validate and warn about invalid settings
        if (settings.temperChanceMin > settings.temperChanceMax) {
            logger::warn("temperChanceMin ({}) > temperChanceMax ({}), swapping values", settings.temperChanceMin,
                         settings.temperChanceMax);
            std::swap(settings.temperChanceMin, settings.temperChanceMax);
        }

        if (settings.temperChanceMin < 0.0f || settings.temperChanceMin > 1.0f) {
            logger::warn("temperChanceMin ({}) out of range [0.0, 1.0], clamping", settings.temperChanceMin);
            settings.temperChanceMin = std::clamp(settings.temperChanceMin, 0.0f, 1.0f);
        }

        if (settings.temperChanceMax < 0.0f || settings.temperChanceMax > 1.0f) {
            logger::warn("temperChanceMax ({}) out of range [0.0, 1.0], clamping", settings.temperChanceMax);
            settings.temperChanceMax = std::clamp(settings.temperChanceMax, 0.0f, 1.0f);
        }

        logger::info(
            "Distribution settings updated: Fine=Lv{}, Superior=Lv{}, Exquisite=Lv{}, Flawless=Lv{}, Epic=Lv{}, "
            "Legendary=Lv{}, Chance={:.0f}%-{:.0f}%, Armors={}, Weapons={}",
            settings.fineLevel, settings.superiorLevel, settings.exquisiteLevel, settings.flawlessLevel,
            settings.epicLevel, settings.legendaryLevel, settings.temperChanceMin * 100, settings.temperChanceMax * 100,
            settings.enableArmors, settings.enableWeapons);
    }

    bool IsAlreadyProcessed(RE::FormID a_formID) {
        std::shared_lock lock(processedActorsMutex);
        return processedActors.contains(a_formID);
    }

    void MarkAsProcessed(RE::FormID a_formID) {
        std::unique_lock lock(processedActorsMutex);
        processedActors.insert(a_formID);
    }

    bool IsTemperableItem(RE::TESBoundObject* a_object) {
        if (!a_object) {
            return false;
        }

        auto formType = a_object->GetFormType();

        // Weapons are always temperable
        if (formType == RE::FormType::Weapon) {
            std::shared_lock lock(settingsMutex);
            return settings.enableWeapons;
        }

        // For armor, we need to check if it's actually armor (not clothing/jewelry)
        if (formType == RE::FormType::Armor) {
            std::shared_lock lock(settingsMutex);
            if (!settings.enableArmors) {
                return false;
            }

            auto armor = a_object->As<RE::TESObjectARMO>();
            if (!armor) {
                return false;
            }

            // Check if the armor has a valid armor rating (clothing and jewelry have 0)
            // Also check that it's not a shield (shields are temperable but have different mechanics)
            auto armorRating = armor->GetArmorRating();

            // Clothing and jewelry typically occupy specific slots
            // We want to exclude items that are only in jewelry slots (amulets, rings, circlets)
            // or pure clothing slots without armor rating
            auto slotMask = std::to_underlying(armor->GetSlotMask());

            // Jewelry slots: Amulet (0x20), Ring (0x40), Circlet (0x1000)
            constexpr std::uint32_t jewelrySlots = 0x20 | 0x40 | 0x1000;

            // If it's only jewelry, exclude it
            if ((slotMask & jewelrySlots) && !(slotMask & ~jewelrySlots)) {
                return false;
            }

            // If it has no armor rating and is not a shield, it's clothing
            if (armorRating <= 0.0f && !armor->IsShield()) {
                return false;
            }

            return true;
        }

        return false;
    }

    float CalculateTemperLevel(RE::Actor* a_actor) {
        if (!a_actor) {
            return 1.0f;
        }

        std::shared_lock lock(settingsMutex);
        auto level = a_actor->GetLevel();

        // Scale tempering quality with NPC level
        // Add some randomness for variety
        thread_local std::mt19937 gen(std::random_device{}());
        std::uniform_real_distribution<float> dist(0.0f, 0.1f);
        float randomBonus = dist(gen);

        // Check each tier in descending order, skip disabled tiers (set to -1)
        if (settings.legendaryLevel >= 0 && level >= settings.legendaryLevel)
            return std::min(1.6f + randomBonus, 1.7f);                                                    // Legendary+
        if (settings.epicLevel >= 0 && level >= settings.epicLevel) return 1.5f + randomBonus;            // Epic
        if (settings.flawlessLevel >= 0 && level >= settings.flawlessLevel) return 1.4f + randomBonus;    // Flawless
        if (settings.exquisiteLevel >= 0 && level >= settings.exquisiteLevel) return 1.3f + randomBonus;  // Exquisite
        if (settings.superiorLevel >= 0 && level >= settings.superiorLevel) return 1.2f + randomBonus;    // Superior
        if (settings.fineLevel >= 0 && level >= settings.fineLevel) return 1.1f + randomBonus;            // Fine

        return 1.0f;  // No tempering if all tiers disabled or below minimum level
    }

    float CalculateTemperChance(RE::Actor* a_actor) {
        if (!a_actor) {
            return 0.0f;
        }

        std::shared_lock lock(settingsMutex);
        auto level = a_actor->GetLevel();

        // Linear interpolation between min and max chance based on level
        float normalizedLevel = std::min(level / 50.0f, 1.0f);
        return settings.temperChanceMin + (settings.temperChanceMax - settings.temperChanceMin) * normalizedLevel;
    }

    void ApplyTempering(RE::InventoryEntryData* a_entry, float a_health) {
        if (!a_entry || !a_entry->extraLists || a_entry->extraLists->empty()) {
            // Can't temper items without existing ExtraDataList
            // The game creates these when items are equipped or modified
            return;
        }

        // Apply tempering to the first extraList
        auto extraList = a_entry->extraLists->front();
        if (!extraList) {
            return;
        }

        auto extraHealth = extraList->GetByType<RE::ExtraHealth>();
        if (!extraHealth) {
            extraHealth = new RE::ExtraHealth(a_health);
            extraList->Add(extraHealth);
            logger::trace("Added ExtraHealth {} to item {:08X}", a_health, a_entry->object->GetFormID());
        } else {
            // Don't override if already tempered (health > 1.0 means already tempered)
            if (extraHealth->health > 1.0f) {
                logger::trace("Item {:08X} already tempered ({}), skipping", a_entry->object->GetFormID(),
                              extraHealth->health);
                return;
            }
            extraHealth->health = a_health;
            logger::trace("Updated ExtraHealth {} for item {:08X}", a_health, a_entry->object->GetFormID());
        }
    }

    void DistributeTempered(RE::Actor* a_actor) {
        if (!a_actor || a_actor->IsPlayerRef()) {
            return;
        }

        auto formID = a_actor->GetFormID();
        if (IsAlreadyProcessed(formID)) {
            return;
        }

        auto inventoryChanges = a_actor->GetInventoryChanges();
        if (!inventoryChanges || !inventoryChanges->entryList) {
            MarkAsProcessed(formID);
            return;
        }

        float temperChance = CalculateTemperChance(a_actor);
        thread_local std::mt19937 gen(std::random_device{}());
        std::uniform_real_distribution<float> chanceDist(0.0f, 1.0f);

        int itemsTempered = 0;
        int itemsChecked = 0;
        int itemsWithoutExtraData = 0;

        for (auto& entry : *inventoryChanges->entryList) {
            if (!entry || !entry->object) {
                continue;
            }

            if (!IsTemperableItem(entry->object)) {
                continue;
            }

            itemsChecked++;

            // Check if item has ExtraDataList - required for tempering
            if (!entry->extraLists || entry->extraLists->empty()) {
                itemsWithoutExtraData++;
                continue;
            }

            // Random chance to temper this item
            if (chanceDist(gen) > temperChance) {
                continue;
            }

            float temperLevel = CalculateTemperLevel(a_actor);
            if (temperLevel > 1.0f) {
                ApplyTempering(entry, temperLevel);
                itemsTempered++;
            }
        }

        if (itemsChecked > 0) {
            if (itemsWithoutExtraData > 0) {
                logger::info(
                    "Processed {} {} (Lv{}): {} items checked, {} tempered, {} without ExtraData (will retry "
                    "later)",
                    a_actor->GetName(), a_actor->GetFormID(), a_actor->GetLevel(), itemsChecked, itemsTempered,
                    itemsWithoutExtraData);
                // Don't mark as fully processed if items are missing ExtraData - they might get it later
                return;
            } else {
                logger::info("Processed {} {} (Lv{}): {} items checked, {} tempered", a_actor->GetName(),
                             a_actor->GetFormID(), a_actor->GetLevel(), itemsChecked, itemsTempered);
            }
        }

        MarkAsProcessed(formID);
    }

    class ObjectLoadedEventHandler : public RE::BSTEventSink<RE::TESObjectLoadedEvent> {
    public:
        RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent* a_event,
                                              RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override {
            if (!a_event || !a_event->loaded) {
                return RE::BSEventNotifyControl::kContinue;
            }

            auto form = RE::TESForm::LookupByID(a_event->formID);
            if (!form) {
                return RE::BSEventNotifyControl::kContinue;
            }

            auto actor = form->As<RE::Actor>();
            if (actor && !actor->IsPlayerRef()) {
                DistributeTempered(actor);
            }

            return RE::BSEventNotifyControl::kContinue;
        }

        static ObjectLoadedEventHandler* GetSingleton() {
            static ObjectLoadedEventHandler singleton;
            return &singleton;
        }
    };

    class EquipEventHandler : public RE::BSTEventSink<RE::TESEquipEvent> {
    public:
        RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* a_event,
                                              RE::BSTEventSource<RE::TESEquipEvent>*) override {
            if (!a_event || !a_event->equipped || !a_event->actor) {
                return RE::BSEventNotifyControl::kContinue;
            }

            auto actor = a_event->actor->As<RE::Actor>();
            if (actor && !actor->IsPlayerRef()) {
                // When an NPC equips an item, try to process them
                // This catches actors that weren't fully processed due to missing ExtraDataLists
                // The DistributeTempered function will skip if already processed
                DistributeTempered(actor);
            }

            return RE::BSEventNotifyControl::kContinue;
        }

        static EquipEventHandler* GetSingleton() {
            static EquipEventHandler singleton;
            return &singleton;
        }
    };

    void Install() {
        auto sourceHolder = RE::ScriptEventSourceHolder::GetSingleton();
        if (sourceHolder) {
            sourceHolder->AddEventSink<RE::TESObjectLoadedEvent>(ObjectLoadedEventHandler::GetSingleton());
            sourceHolder->AddEventSink<RE::TESEquipEvent>(EquipEventHandler::GetSingleton());
            logger::info("NPC Tempering Distribution installed (with equip event handler)");
        } else {
            logger::error("Failed to get ScriptEventSourceHolder for NPC distribution");
        }
    }

    void Clear() {
        std::unique_lock lock(processedActorsMutex);
        processedActors.clear();
    }

    void ProcessActorIfNeeded(RE::Actor* a_actor) {
        if (!a_actor || a_actor->IsPlayerRef()) {
            return;
        }

        // Check if already processed
        auto formID = a_actor->GetFormID();
        if (IsAlreadyProcessed(formID)) {
            return;
        }

        // Process this actor's full inventory now
        DistributeTempered(a_actor);
    }

    // Serialization support
    constexpr std::uint32_t kSerializationVersion = 1;
    constexpr std::uint32_t kNPCDistributorID = 'NPCD';

    void Save(SKSE::SerializationInterface* a_intfc) {
        std::shared_lock lock(processedActorsMutex);

        if (!a_intfc->OpenRecord(kNPCDistributorID, kSerializationVersion)) {
            logger::error("Failed to open NPCDistributor serialization record");
            return;
        }

        std::uint32_t count = static_cast<std::uint32_t>(processedActors.size());
        a_intfc->WriteRecordData(&count, sizeof(count));

        for (auto formID : processedActors) {
            a_intfc->WriteRecordData(&formID, sizeof(formID));
        }

        logger::debug("Saved {} processed NPCs", count);
    }

    void Load(SKSE::SerializationInterface* a_intfc) {
        std::uint32_t type;
        std::uint32_t version;
        std::uint32_t length;

        while (a_intfc->GetNextRecordInfo(type, version, length)) {
            if (type != kNPCDistributorID) {
                continue;
            }

            if (version != kSerializationVersion) {
                logger::warn("Invalid NPCDistributor serialization version: {}", version);
                continue;
            }

            std::uint32_t count;
            if (!a_intfc->ReadRecordData(&count, sizeof(count))) {
                logger::error("Failed to read processed actor count");
                continue;
            }

            std::unique_lock lock(processedActorsMutex);
            processedActors.clear();

            for (std::uint32_t i = 0; i < count; ++i) {
                RE::FormID oldFormID;
                if (!a_intfc->ReadRecordData(&oldFormID, sizeof(oldFormID))) {
                    logger::error("Failed to read processed actor FormID");
                    continue;
                }

                RE::FormID newFormID;
                if (!a_intfc->ResolveFormID(oldFormID, newFormID)) {
                    continue;  // Form no longer exists, skip it
                }

                processedActors.insert(newFormID);
            }

            logger::debug("Loaded {} processed NPCs", processedActors.size());
        }
    }

    void Revert(SKSE::SerializationInterface*) {
        Clear();
        logger::debug("Reverted NPCDistributor data");
    }
}
