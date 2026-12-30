#pragma once

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace HyderabadLife
{
    class WorldClock
    {
    public:
        explicit WorldClock(std::int64_t InitialTotalMinutes = 6 * 60) noexcept
            : TotalMinutes(InitialTotalMinutes < 0 ? 0 : InitialTotalMinutes)
        {
        }

        bool Advance(std::int64_t DeltaMinutes) noexcept
        {
            if (DeltaMinutes < 0 ||
                DeltaMinutes > std::numeric_limits<std::int64_t>::max() - TotalMinutes)
            {
                return false;
            }

            TotalMinutes += DeltaMinutes;
            return true;
        }

        std::int64_t TotalGameMinutes() const noexcept { return TotalMinutes; }
        std::int64_t DayIndex() const noexcept { return TotalMinutes / MinutesPerDay; }

        int MinuteOfDay() const noexcept
        {
            return static_cast<int>(TotalMinutes % MinutesPerDay);
        }

        static constexpr std::int64_t MinutesPerDay = 24 * 60;

    private:
        std::int64_t TotalMinutes;
    };

    // V3 simulation levels: L0 nearby, L1 active district,
    // L2 distant aggregation, and L3 event-driven inactive.
    enum class SimulationLod : std::uint8_t
    {
        Near = 0,
        District = 1,
        Distant = 2,
        Inactive = 3
    };

    enum class Activity : std::uint8_t
    {
        Home = 0,
        Work = 1,
        Leisure = 2,
        Travel = 3
    };

    struct ScheduleEntry
    {
        int StartMinute = 0;
        Activity State = Activity::Home;
    };

    struct NPCState
    {
        std::string StableId;
        std::vector<ScheduleEntry> Schedule;
        SimulationLod Lod = SimulationLod::District;
        Activity CurrentActivity = Activity::Home;
        std::int64_t LastSimulatedMinute = -1;
        std::uint64_t SimulationSteps = 0;
    };

    inline Activity ResolveActivity(const NPCState& Npc, int MinuteOfDay)
    {
        if (Npc.Schedule.empty())
        {
            return Activity::Home;
        }

        const auto It = std::upper_bound(
            Npc.Schedule.begin(),
            Npc.Schedule.end(),
            MinuteOfDay,
            [](int Minute, const ScheduleEntry& Entry)
            {
                return Minute < Entry.StartMinute;
            });

        return It == Npc.Schedule.begin() ? Npc.Schedule.back().State : std::prev(It)->State;
    }

    class NPCLifeSystem
    {
    public:
        bool AddOrReplace(NPCState Npc)
        {
            if (Npc.StableId.empty())
            {
                return false;
            }

            for (const auto& Entry : Npc.Schedule)
            {
                if (Entry.StartMinute < 0 || Entry.StartMinute >= WorldClock::MinutesPerDay)
                {
                    return false;
                }
            }

            std::stable_sort(
                Npc.Schedule.begin(),
                Npc.Schedule.end(),
                [](const ScheduleEntry& A, const ScheduleEntry& B)
                {
                    return A.StartMinute < B.StartMinute;
                });

            for (std::size_t Index = 1; Index < Npc.Schedule.size(); ++Index)
            {
                if (Npc.Schedule[Index - 1].StartMinute == Npc.Schedule[Index].StartMinute)
                {
                    return false;
                }
            }

            const auto It = std::lower_bound(
                Npcs.begin(),
                Npcs.end(),
                Npc.StableId,
                [](const NPCState& Existing, const std::string& Id)
                {
                    return Existing.StableId < Id;
                });

            if (It != Npcs.end() && It->StableId == Npc.StableId)
            {
                *It = std::move(Npc);
            }
            else
            {
                Npcs.insert(It, std::move(Npc));
            }

            return true;
        }

        bool SetLod(const std::string& StableId, SimulationLod Lod)
        {
            auto* Npc = FindMutable(StableId);
            if (!Npc)
            {
                return false;
            }

            Npc->Lod = Lod;
            return true;
        }

        void Tick(const WorldClock& Clock)
        {
            const auto Now = Clock.TotalGameMinutes();
            const auto MinuteOfDay = Clock.MinuteOfDay();

            for (auto& Npc : Npcs)
            {
                if (Npc.Lod == SimulationLod::Inactive ||
                    Now <= Npc.LastSimulatedMinute)
                {
                    continue;
                }

                Npc.CurrentActivity = ResolveActivity(Npc, MinuteOfDay);
                Npc.LastSimulatedMinute = Now;
                ++Npc.SimulationSteps;
            }
        }

        void ReconcileInactive(const WorldClock& Clock)
        {
            const auto Now = Clock.TotalGameMinutes();
            const auto MinuteOfDay = Clock.MinuteOfDay();

            for (auto& Npc : Npcs)
            {
                if (Npc.Lod != SimulationLod::Inactive ||
                    Now <= Npc.LastSimulatedMinute)
                {
                    continue;
                }

                Npc.CurrentActivity = ResolveActivity(Npc, MinuteOfDay);
                Npc.LastSimulatedMinute = Now;
                ++Npc.SimulationSteps;
            }
        }

        // Targeted catch-up used when one NPC is promoted from L3 to an
        // active simulation scale. Other inactive NPCs remain untouched.
        bool ReconcileInactive(const std::string& StableId, const WorldClock& Clock)
        {
            auto* Npc = FindMutable(StableId);
            if (!Npc || Npc->Lod != SimulationLod::Inactive ||
                Clock.TotalGameMinutes() <= Npc->LastSimulatedMinute)
            {
                return false;
            }

            Npc->CurrentActivity = ResolveActivity(*Npc, Clock.MinuteOfDay());
            Npc->LastSimulatedMinute = Clock.TotalGameMinutes();
            ++Npc->SimulationSteps;
            return true;
        }

        const std::vector<NPCState>& GetNPCs() const noexcept { return Npcs; }

        const NPCState* Find(const std::string& StableId) const noexcept
        {
            const auto It = std::lower_bound(
                Npcs.begin(),
                Npcs.end(),
                StableId,
                [](const NPCState& Existing, const std::string& Id)
                {
                    return Existing.StableId < Id;
                });

            return It != Npcs.end() && It->StableId == StableId ? &*It : nullptr;
        }

    private:
        std::vector<NPCState> Npcs;

        NPCState* FindMutable(const std::string& StableId) noexcept
        {
            const auto It = std::lower_bound(
                Npcs.begin(),
                Npcs.end(),
                StableId,
                [](const NPCState& Existing, const std::string& Id)
                {
                    return Existing.StableId < Id;
                });

            return It != Npcs.end() && It->StableId == StableId ? &*It : nullptr;
        }
    };
}
