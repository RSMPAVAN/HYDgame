#include "HyderabadLifeHistory.h"

#include <cassert>
#include <iostream>
#include <string>
#include <vector>

using namespace HyderabadLife;

int main()
{
    WorldEventBus Bus;
    std::vector<std::string> DispatchOrder;

    assert(Bus.Subscribe(WorldEventType::PlayerHelpedNPC, "handler-z",
        [&](const WorldEvent& Event)
        {
            DispatchOrder.push_back("z:" + std::to_string(Event.Sequence));
        }));

    assert(Bus.Subscribe(WorldEventType::PlayerHelpedNPC, "handler-a",
        [&](const WorldEvent& Event)
        {
            DispatchOrder.push_back("a:" + std::to_string(Event.Sequence));
        }));

    assert(Bus.Subscribe(WorldEventType::PlayerHelpedNPC, "handler-relay",
        [&](const WorldEvent& Event)
        {
            DispatchOrder.push_back("relay:" + std::to_string(Event.Sequence));
            if (Event.EventId == "evt_help_001")
            {
                WorldEvent FollowUp;
                FollowUp.EventId = "evt_relationship_002";
                FollowUp.Type = WorldEventType::RelationshipChanged;
                FollowUp.GameTimeMinutes = 900;
                FollowUp.SourceSystem = "RelationshipGraph";
                assert(Bus.Publish(FollowUp));
            }
        }));

    assert(Bus.Subscribe(WorldEventType::RelationshipChanged, "relationship-handler",
        [&](const WorldEvent& Event)
        {
            DispatchOrder.push_back("relationship:" + std::to_string(Event.Sequence));
        }));

    // Handler IDs sort lexically, and re-entrant publishes are queued until
    // every handler has received the parent event.
    WorldEvent Helped;
    Helped.EventId = "evt_help_001";
    Helped.Type = WorldEventType::PlayerHelpedNPC;
    Helped.GameTimeMinutes = 900;
    Helped.Participants = {"player_01", "npc_102"};
    Helped.LocationId = "market_block_01";
    Helped.SourceSystem = "PlayerInteraction";
    Helped.Facts = {{"action", "helped_after_accident"}};
    assert(Bus.Publish(Helped));
    assert(Bus.GetJournal().size() == 2);
    assert(Bus.GetJournal()[0].Sequence == 1);
    assert(Bus.GetJournal()[1].Sequence == 2);
    assert(DispatchOrder.size() == 4);
    assert(DispatchOrder[0] == "a:1");
    assert(DispatchOrder[1] == "relay:1");
    assert(DispatchOrder[2] == "z:1");
    assert(DispatchOrder[3] == "relationship:2");

    // Event IDs are idempotency keys; game time cannot move backwards.
    assert(!Bus.Publish(Helped));
    WorldEvent Backdated;
    Backdated.EventId = "evt_backdated";
    Backdated.GameTimeMinutes = 899;
    Backdated.SourceSystem = "Test";
    assert(!Bus.Publish(Backdated));

    WorldEvent Invalid;
    Invalid.EventId = "evt_invalid";
    Invalid.GameTimeMinutes = 901;
    assert(!Bus.Publish(Invalid)); // Source system is required.

    NPCMemoryStore Memories;
    const auto& CommittedEvent = Bus.GetJournal().front();
    assert(Memories.Remember(
        "npc_102",
        CommittedEvent,
        KnowledgeSource::WitnessedDirectly,
        MemoryCategory::WorldChanging,
        85,
        "The player helped after the incident."));

    // Knowledge is per-NPC, not globally broadcast.
    assert(Memories.KnowsEvent("npc_102", "evt_help_001"));
    assert(!Memories.KnowsEvent("npc_103", "evt_help_001"));
    assert(!Memories.Remember(
        "npc_102",
        CommittedEvent,
        KnowledgeSource::WitnessedDirectly,
        MemoryCategory::WorldChanging,
        85,
        "Duplicate memory."));
    assert(!Memories.Remember(
        "npc_103",
        CommittedEvent,
        KnowledgeSource::Rumour,
        MemoryCategory::Episodic,
        101,
        "Invalid emotional significance."));

    const auto* NPC102Memories = Memories.FindMemories("npc_102");
    assert(NPC102Memories != nullptr);
    assert(NPC102Memories->size() == 1);
    assert(NPC102Memories->front().Source == KnowledgeSource::WitnessedDirectly);
    assert(NPC102Memories->front().Facts.at("action") == "helped_after_accident");

    // Dialogue cache keys include content, memory and relationship revisions.
    DialogueCache Cache(2);
    DialogueCacheKey Key;
    Key.NPCId = "npc_102";
    Key.Locale = "te-IN";
    Key.SituationId = "market_help_followup";
    Key.ContentVersion = 1;
    Key.MemoryRevision = 4;
    Key.RelationshipRevision = 7;

    assert(Cache.Store(Key, "Thank you for helping me.", 901));
    assert(Cache.Find(Key) != nullptr);
    assert(Cache.Find(Key)->Response == "Thank you for helping me.");

    DialogueCacheKey ChangedMemoryKey = Key;
    ChangedMemoryKey.MemoryRevision = 5;
    assert(Cache.Find(ChangedMemoryKey) == nullptr);

    // Replacing an entry does not consume another slot or change FIFO order.
    assert(Cache.Store(Key, "I remember what you did.", 902));
    assert(Cache.NumEntries() == 1);
    assert(Cache.Find(Key)->Response == "I remember what you did.");

    DialogueCacheKey SecondKey = Key;
    SecondKey.SituationId = "market_job_offer";
    assert(Cache.Store(SecondKey, "There is work available.", 903));
    DialogueCacheKey ThirdKey = Key;
    ThirdKey.SituationId = "supplier_intro";
    assert(Cache.Store(ThirdKey, "Meet the supplier tomorrow.", 904));
    assert(Cache.NumEntries() == 2);
    assert(Cache.Find(Key) == nullptr); // Oldest inserted key was evicted.
    assert(Cache.Find(SecondKey) != nullptr);
    assert(Cache.Find(ThirdKey) != nullptr);

    assert(!Cache.Store(ThirdKey, "", 905));
    Cache.Clear();
    assert(Cache.NumEntries() == 0);

    std::cout << "HyderabadLife event, memory and dialogue cache tests passed\n";
    return 0;
}
