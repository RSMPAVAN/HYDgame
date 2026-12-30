#pragma once

#include <algorithm>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace HyderabadLife
{
    enum class WorldEventType : std::uint16_t
    {
        PlayerHelpedNPC = 0,
        NPCWitnessedIncident,
        RelationshipChanged,
        JobChanged,
        BusinessOpened,
        BusinessClosed,
        PurchaseCompleted,
        SituationResolved,
        ScheduleChanged,
        AuthoredWorldEvent
    };

    struct WorldEvent
    {
        std::string EventId;
        std::uint32_t SchemaVersion = 1;
        WorldEventType Type = WorldEventType::AuthoredWorldEvent;
        std::int64_t GameTimeMinutes = 0;
        std::vector<std::string> Participants;
        std::string LocationId;
        std::string SourceSystem;
        std::string CorrelationId;
        std::map<std::string, std::string> Facts;
        std::uint64_t Sequence = 0;
    };

    // Game-thread event bus with stable subscription order, idempotent event
    // IDs, monotonic game-time ordering and safe queued re-entrant publishing.
    class WorldEventBus
    {
    public:
        using Handler = std::function<void(const WorldEvent&)>;

        bool Subscribe(WorldEventType Type, const std::string& StableHandlerId, Handler Callback)
        {
            if (StableHandlerId.empty() || !Callback)
            {
                return false;
            }

            return Handlers[Type].emplace(StableHandlerId, std::move(Callback)).second;
        }

        bool Unsubscribe(WorldEventType Type, const std::string& StableHandlerId)
        {
            const auto EventHandlers = Handlers.find(Type);
            if (EventHandlers == Handlers.end())
            {
                return false;
            }

            const bool Removed = EventHandlers->second.erase(StableHandlerId) > 0;
            if (EventHandlers->second.empty())
            {
                Handlers.erase(EventHandlers);
            }
            return Removed;
        }

        bool Publish(WorldEvent Event)
        {
            if (NextSequence == 0 ||
                !IsValid(Event) ||
                SeenEventIds.find(Event.EventId) != SeenEventIds.end())
            {
                return false;
            }

            if (!Journal.empty() && Event.GameTimeMinutes < Journal.back().GameTimeMinutes)
            {
                return false;
            }

            Event.Sequence = NextSequence++;
            SeenEventIds.insert(Event.EventId);
            Journal.push_back(Event);
            PendingEvents.push_back(std::move(Event));

            if (IsDispatching)
            {
                return true;
            }

            IsDispatching = true;
            while (!PendingEvents.empty())
            {
                WorldEvent Current = std::move(PendingEvents.front());
                PendingEvents.pop_front();

                const auto EventHandlers = Handlers.find(Current.Type);
                if (EventHandlers == Handlers.end())
                {
                    continue;
                }

                // Snapshot callbacks so a handler can subscribe/unsubscribe
                // without invalidating the current dispatch iteration.
                std::vector<Handler> Snapshot;
                Snapshot.reserve(EventHandlers->second.size());
                for (const auto& Subscription : EventHandlers->second)
                {
                    Snapshot.push_back(Subscription.second);
                }

                for (const auto& Callback : Snapshot)
                {
                    Callback(Current);
                }
            }

            IsDispatching = false;
            return true;
        }

        const std::vector<WorldEvent>& GetJournal() const noexcept
        {
            return Journal;
        }

        std::uint64_t GetLastSequence() const noexcept
        {
            return NextSequence - 1;
        }

    private:
        static bool IsValid(const WorldEvent& Event)
        {
            if (Event.EventId.empty() ||
                Event.SchemaVersion == 0 ||
                Event.GameTimeMinutes < 0 ||
                Event.SourceSystem.empty() ||
                static_cast<std::uint16_t>(Event.Type) >
                    static_cast<std::uint16_t>(WorldEventType::AuthoredWorldEvent))
            {
                return false;
            }

            std::set<std::string> UniqueParticipants;
            for (const auto& Participant : Event.Participants)
            {
                if (Participant.empty() || !UniqueParticipants.insert(Participant).second)
                {
                    return false;
                }
            }

            return true;
        }

        std::map<WorldEventType, std::map<std::string, Handler>> Handlers;
        std::set<std::string> SeenEventIds;
        std::vector<WorldEvent> Journal;
        std::deque<WorldEvent> PendingEvents;
        std::uint64_t NextSequence = 1;
        bool IsDispatching = false;
    };

    enum class MemoryCategory : std::uint8_t
    {
        RecentContext = 0,
        Episodic = 1,
        RelationshipHistory = 2,
        WorldChanging = 3
    };

    enum class KnowledgeSource : std::uint8_t
    {
        WitnessedDirectly = 0,
        ToldByCharacter = 1,
        Rumour = 2,
        ReadInReport = 3,
        DisclosedByPlayer = 4
    };

    struct NPCMemoryRecord
    {
        std::string SourceEventId;
        std::uint64_t EventSequence = 0;
        WorldEventType EventType = WorldEventType::AuthoredWorldEvent;
        std::int64_t GameTimeMinutes = 0;
        std::vector<std::string> Participants;
        std::string LocationId;
        KnowledgeSource Source = KnowledgeSource::WitnessedDirectly;
        MemoryCategory Category = MemoryCategory::Episodic;
        std::uint8_t EmotionalSignificance = 0; // 0-100
        std::string Summary;
        std::map<std::string, std::string> Facts;
    };

    // Memories are stored per NPC. Recording a fact for one NPC never makes
    // it visible to another NPC; the caller must explicitly record disclosure.
    class NPCMemoryStore
    {
    public:
        bool Remember(
            const std::string& OwnerNPCId,
            const WorldEvent& Event,
            KnowledgeSource Source,
            MemoryCategory Category,
            std::uint8_t EmotionalSignificance,
            const std::string& Summary)
        {
            if (OwnerNPCId.empty() ||
                Event.EventId.empty() ||
                Event.Sequence == 0 ||
                Event.GameTimeMinutes < 0 ||
                EmotionalSignificance > 100)
            {
                return false;
            }

            auto& Records = MemoriesByNPC[OwnerNPCId];
            for (const auto& Existing : Records)
            {
                if (Existing.SourceEventId == Event.EventId)
                {
                    return false;
                }
            }

            NPCMemoryRecord Record;
            Record.SourceEventId = Event.EventId;
            Record.EventSequence = Event.Sequence;
            Record.EventType = Event.Type;
            Record.GameTimeMinutes = Event.GameTimeMinutes;
            Record.Participants = Event.Participants;
            Record.LocationId = Event.LocationId;
            Record.Source = Source;
            Record.Category = Category;
            Record.EmotionalSignificance = EmotionalSignificance;
            Record.Summary = Summary;
            Record.Facts = Event.Facts;

            const auto InsertAt = std::lower_bound(
                Records.begin(),
                Records.end(),
                Record.EventSequence,
                [](const NPCMemoryRecord& Existing, std::uint64_t Sequence)
                {
                    return Existing.EventSequence < Sequence;
                });
            Records.insert(InsertAt, std::move(Record));
            return true;
        }

        bool KnowsEvent(const std::string& NPCId, const std::string& EventId) const
        {
            const auto* Records = FindMemories(NPCId);
            if (Records == nullptr)
            {
                return false;
            }

            for (const auto& Record : *Records)
            {
                if (Record.SourceEventId == EventId)
                {
                    return true;
                }
            }
            return false;
        }

        const std::vector<NPCMemoryRecord>* FindMemories(const std::string& NPCId) const noexcept
        {
            const auto It = MemoriesByNPC.find(NPCId);
            return It == MemoriesByNPC.end() ? nullptr : &It->second;
        }

    private:
        std::map<std::string, std::vector<NPCMemoryRecord>> MemoriesByNPC;
    };

    struct DialogueCacheKey
    {
        std::string NPCId;
        std::string Locale;
        std::string SituationId;
        std::uint32_t ContentVersion = 1;
        std::uint64_t MemoryRevision = 0;
        std::uint64_t RelationshipRevision = 0;

        bool operator<(const DialogueCacheKey& Other) const noexcept
        {
            return std::tie(
                NPCId,
                Locale,
                SituationId,
                ContentVersion,
                MemoryRevision,
                RelationshipRevision) <
                std::tie(
                    Other.NPCId,
                    Other.Locale,
                    Other.SituationId,
                    Other.ContentVersion,
                    Other.MemoryRevision,
                    Other.RelationshipRevision);
        }
    };

    struct DialogueCacheEntry
    {
        std::string Response;
        std::int64_t CreatedAtGameMinute = 0;
    };

    // Bounded deterministic FIFO cache. Revision fields invalidate entries
    // naturally when the NPC's memory or relationship context changes.
    class DialogueCache
    {
    public:
        explicit DialogueCache(std::size_t Capacity = 256)
            : MaxEntries(Capacity)
        {
        }

        bool Store(
            const DialogueCacheKey& Key,
            const std::string& Response,
            std::int64_t CreatedAtGameMinute)
        {
            if (MaxEntries == 0 ||
                Key.NPCId.empty() ||
                Key.Locale.empty() ||
                Key.SituationId.empty() ||
                Key.ContentVersion == 0 ||
                Response.empty() ||
                CreatedAtGameMinute < 0)
            {
                return false;
            }

            const auto Existing = Entries.find(Key);
            if (Existing != Entries.end())
            {
                Existing->second = {Response, CreatedAtGameMinute};
                return true;
            }

            Entries.emplace(Key, DialogueCacheEntry{Response, CreatedAtGameMinute});
            InsertionOrder.push_back(Key);

            while (Entries.size() > MaxEntries)
            {
                Entries.erase(InsertionOrder.front());
                InsertionOrder.pop_front();
            }

            return true;
        }

        const DialogueCacheEntry* Find(const DialogueCacheKey& Key) const noexcept
        {
            const auto It = Entries.find(Key);
            return It == Entries.end() ? nullptr : &It->second;
        }

        std::size_t NumEntries() const noexcept { return Entries.size(); }

        void Clear() noexcept
        {
            Entries.clear();
            InsertionOrder.clear();
        }

    private:
        std::size_t MaxEntries;
        std::map<DialogueCacheKey, DialogueCacheEntry> Entries;
        std::deque<DialogueCacheKey> InsertionOrder;
    };
}
