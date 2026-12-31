#include "HyderabadLifeWorldSubsystem.h"

#include "HyderabadLifeSimulation.h"

#include <string>
#include <utility>

void UHyderabadLifeWorldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Clock = HyderabadLife::WorldClock();
    NPCLife = HyderabadLife::NPCLifeSystem();
    EventBus = HyderabadLife::WorldEventBus();
    NPCMemories = HyderabadLife::NPCMemoryStore();
    DialogueResponses = HyderabadLife::DialogueCache(256);
    Relationships = HyderabadLife::RelationshipGraph();
    Consequences = HyderabadLife::ConsequenceEngine(3);
}

void UHyderabadLifeWorldSubsystem::Deinitialize()
{
    NPCLife = HyderabadLife::NPCLifeSystem();
    EventBus = HyderabadLife::WorldEventBus();
    NPCMemories = HyderabadLife::NPCMemoryStore();
    DialogueResponses = HyderabadLife::DialogueCache(256);
    Super::Deinitialize();
}

std::string UHyderabadLifeWorldSubsystem::ToStableId(const FString& StableId)
{
    const FTCHARToUTF8 Converted(*StableId);
    return std::string(Converted.Get(), static_cast<std::size_t>(Converted.Length()));
}

bool UHyderabadLifeWorldSubsystem::RegisterNPC(
    const FString& StableId,
    const TArray<FHyderabadLifeScheduleEntry>& Schedule,
    EHyderabadLifeSimulationLod InitialLod)
{
    HyderabadLife::NPCState NewNPC;
    NewNPC.StableId = ToStableId(StableId);
    NewNPC.Lod = static_cast<HyderabadLife::SimulationLod>(InitialLod);

    NewNPC.Schedule.reserve(static_cast<std::size_t>(Schedule.Num()));
    for (const FHyderabadLifeScheduleEntry& Entry : Schedule)
    {
        NewNPC.Schedule.push_back({
            Entry.StartMinute,
            static_cast<HyderabadLife::Activity>(Entry.Activity)
        });
    }

    if (!NPCLife.AddOrReplace(std::move(NewNPC)))
    {
        return false;
    }

    // Resolve the NPC immediately against the current authoritative game time.
    NPCLife.Tick(Clock);

    // Consequences are resolved on authoritative game time, never frame time.
    // Their completion is journalled through the same deterministic event bus.
    const auto DueThreads = Consequences.ResolveDue(Clock.TotalGameMinutes());
    for (const auto& Thread : DueThreads)
    {
        HyderabadLife::WorldEvent Event;
        Event.EventId = "consequence:" + Thread.ThreadId;
        Event.Type = HyderabadLife::WorldEventType::SituationResolved;
        Event.GameTimeMinutes = Clock.TotalGameMinutes();
        Event.Participants = {Thread.OwnerPlayerId};
        if (!Thread.TargetNPCId.empty())
        {
            Event.Participants.push_back(Thread.TargetNPCId);
        }
        Event.LocationId = Thread.LocationId;
        Event.SourceSystem = "ConsequenceEngine";
        Event.CorrelationId = Thread.OriginEventId;
        Event.Facts = Thread.Facts;
        Event.Facts["consequence_type"] = Thread.ConsequenceType;
        Event.Facts["thread_id"] = Thread.ThreadId;
        EventBus.Publish(std::move(Event));
    }
    return true;
}

bool UHyderabadLifeWorldSubsystem::SetNPCSimulationLod(
    const FString& StableId,
    EHyderabadLifeSimulationLod NewLod)
{
    const std::string CoreId = ToStableId(StableId);
    const HyderabadLife::NPCState* Existing = NPCLife.Find(CoreId);
    if (Existing == nullptr)
    {
        return false;
    }

    const auto TargetLod = static_cast<HyderabadLife::SimulationLod>(NewLod);
    if (Existing->Lod == HyderabadLife::SimulationLod::Inactive &&
        TargetLod != HyderabadLife::SimulationLod::Inactive)
    {
        NPCLife.ReconcileInactive(CoreId, Clock);
    }

    return NPCLife.SetLod(CoreId, TargetLod);
}

bool UHyderabadLifeWorldSubsystem::AdvanceWorldMinutes(int64 DeltaMinutes)
{
    if (!Clock.Advance(static_cast<std::int64_t>(DeltaMinutes)))
    {
        return false;
    }

    NPCLife.Tick(Clock);
    return true;
}

int64 UHyderabadLifeWorldSubsystem::GetWorldMinutes() const
{
    return static_cast<int64>(Clock.TotalGameMinutes());
}

int64 UHyderabadLifeWorldSubsystem::GetWorldDayIndex() const
{
    return static_cast<int64>(Clock.DayIndex());
}

int32 UHyderabadLifeWorldSubsystem::GetMinuteOfDay() const
{
    return Clock.MinuteOfDay();
}

bool UHyderabadLifeWorldSubsystem::TryGetNPCActivity(
    const FString& StableId,
    EHyderabadLifeActivity& OutActivity) const
{
    const HyderabadLife::NPCState* NPC = NPCLife.Find(ToStableId(StableId));
    if (NPC == nullptr)
    {
        return false;
    }

    OutActivity = static_cast<EHyderabadLifeActivity>(NPC->CurrentActivity);
    return true;
}
