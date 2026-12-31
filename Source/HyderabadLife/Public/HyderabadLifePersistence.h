#pragma once

#include "HyderabadLifeSimulation.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace HyderabadLife
{
    // Portable, versioned snapshot format for deterministic world time and NPC
    // simulation state. Unreal SaveGame integration can store these bytes as a
    // payload without making the simulation core depend on Unreal types.
    struct WorldSnapshot
    {
        std::int64_t WorldMinutes = 360;
        std::vector<NPCState> NPCs;
    };

    namespace PersistenceDetail
    {
        class Writer
        {
        public:
            void U8(std::uint8_t V) { Bytes.push_back(V); }
            void U32(std::uint32_t V)
            {
                for (int I = 0; I < 4; ++I) U8(static_cast<std::uint8_t>(V >> (I * 8)));
            }
            void U64(std::uint64_t V)
            {
                for (int I = 0; I < 8; ++I) U8(static_cast<std::uint8_t>(V >> (I * 8)));
            }
            void String(const std::string& V)
            {
                U32(static_cast<std::uint32_t>(V.size()));
                Bytes.insert(Bytes.end(), V.begin(), V.end());
            }
            std::vector<std::uint8_t> Bytes;
        };

        class Reader
        {
        public:
            explicit Reader(const std::vector<std::uint8_t>& In) : Data(In) {}
            bool U8(std::uint8_t& V)
            {
                if (Offset >= Data.size()) return false;
                V = Data[Offset++];
                return true;
            }
            bool U32(std::uint32_t& V)
            {
                V = 0;
                for (int I = 0; I < 4; ++I)
                {
                    std::uint8_t B = 0;
                    if (!U8(B)) return false;
                    V |= static_cast<std::uint32_t>(B) << (I * 8);
                }
                return true;
            }
            bool U64(std::uint64_t& V)
            {
                V = 0;
                for (int I = 0; I < 8; ++I)
                {
                    std::uint8_t B = 0;
                    if (!U8(B)) return false;
                    V |= static_cast<std::uint64_t>(B) << (I * 8);
                }
                return true;
            }
            bool String(std::string& V)
            {
                std::uint32_t Size = 0;
                if (!U32(Size) || Size > MaxStringBytes || Size > Data.size() - Offset) return false;
                V.assign(reinterpret_cast<const char*>(Data.data() + Offset), Size);
                Offset += Size;
                return true;
            }
            bool Finished() const { return Offset == Data.size(); }
        private:
            static constexpr std::uint32_t MaxStringBytes = 1024 * 1024;
            const std::vector<std::uint8_t>& Data;
            std::size_t Offset = 0;
        };

        inline std::uint32_t Checksum(const std::vector<std::uint8_t>& Data)
        {
            std::uint32_t Hash = 2166136261u;
            for (const auto Byte : Data) { Hash ^= Byte; Hash *= 16777619u; }
            return Hash;
        }

        inline bool Valid(const WorldSnapshot& Snapshot)
        {
            if (Snapshot.WorldMinutes < 0 || Snapshot.NPCs.size() > 100000) return false;
            std::string Previous;
            bool First = true;
            for (const auto& Npc : Snapshot.NPCs)
            {
                if (Npc.StableId.empty() || Npc.StableId.size() > 1024 * 1024 ||
                    (!First && Npc.StableId <= Previous) ||
                    static_cast<std::uint8_t>(Npc.Lod) > static_cast<std::uint8_t>(SimulationLod::Inactive) ||
                    static_cast<std::uint8_t>(Npc.CurrentActivity) > static_cast<std::uint8_t>(Activity::Travel) ||
                    Npc.LastSimulatedMinute < -1 || Npc.LastSimulatedMinute > Snapshot.WorldMinutes ||
                    Npc.Schedule.size() > 10000)
                    return false;
                int LastStart = -1;
                for (const auto& Entry : Npc.Schedule)
                {
                    if (Entry.StartMinute <= LastStart || Entry.StartMinute < 0 ||
                        Entry.StartMinute >= WorldClock::MinutesPerDay ||
                        static_cast<std::uint8_t>(Entry.State) > static_cast<std::uint8_t>(Activity::Travel))
                        return false;
                    LastStart = Entry.StartMinute;
                }
                Previous = Npc.StableId;
                First = false;
            }
            return true;
        }
    }

    inline bool EncodeWorldSnapshot(const WorldSnapshot& Snapshot, std::vector<std::uint8_t>& Out)
    {
        if (!PersistenceDetail::Valid(Snapshot)) return false;
        PersistenceDetail::Writer W;
        W.U8('H'); W.U8('Y'); W.U8('D'); W.U8('S');
        W.U32(1); // schema version
        W.U64(static_cast<std::uint64_t>(Snapshot.WorldMinutes));
        W.U32(static_cast<std::uint32_t>(Snapshot.NPCs.size()));
        for (const auto& Npc : Snapshot.NPCs)
        {
            W.String(Npc.StableId);
            W.U8(static_cast<std::uint8_t>(Npc.Lod));
            W.U8(static_cast<std::uint8_t>(Npc.CurrentActivity));
            W.U64(Npc.LastSimulatedMinute < 0 ? 0u : static_cast<std::uint64_t>(Npc.LastSimulatedMinute) + 1u);
            W.U64(Npc.SimulationSteps);
            W.U32(static_cast<std::uint32_t>(Npc.Schedule.size()));
            for (const auto& Entry : Npc.Schedule)
            {
                W.U32(static_cast<std::uint32_t>(Entry.StartMinute));
                W.U8(static_cast<std::uint8_t>(Entry.State));
            }
        }
        const auto Hash = PersistenceDetail::Checksum(W.Bytes);
        W.U32(Hash);
        Out = std::move(W.Bytes);
        return true;
    }

    inline bool DecodeWorldSnapshot(const std::vector<std::uint8_t>& Bytes, WorldSnapshot& Out)
    {
        if (Bytes.size() < 24) return false;
        const std::size_t PayloadSize = Bytes.size() - 4;
        std::vector<std::uint8_t> Payload(Bytes.begin(), Bytes.begin() + PayloadSize);
        PersistenceDetail::Reader CheckReader(Bytes);
        // Read checksum from the final four bytes (little-endian).
        std::uint32_t StoredHash = 0;
        for (int I = 0; I < 4; ++I)
            StoredHash |= static_cast<std::uint32_t>(Bytes[PayloadSize + I]) << (I * 8);
        if (PersistenceDetail::Checksum(Payload) != StoredHash) return false;

        PersistenceDetail::Reader R(Payload);
        std::uint8_t Magic[4]{};
        for (auto& B : Magic) if (!R.U8(B)) return false;
        if (Magic[0] != 'H' || Magic[1] != 'Y' || Magic[2] != 'D' || Magic[3] != 'S') return false;
        std::uint32_t Version = 0, Count = 0;
        std::uint64_t Minutes = 0;
        if (!R.U32(Version) || Version != 1 || !R.U64(Minutes) ||
            Minutes > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) ||
            !R.U32(Count) || Count > 100000) return false;

        WorldSnapshot Candidate;
        Candidate.WorldMinutes = static_cast<std::int64_t>(Minutes);
        Candidate.NPCs.reserve(Count);
        for (std::uint32_t I = 0; I < Count; ++I)
        {
            NPCState Npc;
            std::uint8_t Lod = 0, State = 0;
            std::uint64_t Last = 0, Steps = 0;
            std::uint32_t ScheduleCount = 0;
            if (!R.String(Npc.StableId) || !R.U8(Lod) || !R.U8(State) ||
                !R.U64(Last) || !R.U64(Steps) || !R.U32(ScheduleCount) ||
                ScheduleCount > 10000 || Last > static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) + 1u)
                return false;
            Npc.Lod = static_cast<SimulationLod>(Lod);
            Npc.CurrentActivity = static_cast<Activity>(State);
            Npc.LastSimulatedMinute = Last == 0 ? -1 : static_cast<std::int64_t>(Last - 1);
            Npc.SimulationSteps = Steps;
            for (std::uint32_t J = 0; J < ScheduleCount; ++J)
            {
                std::uint32_t Start = 0;
                std::uint8_t ActivityValue = 0;
                if (!R.U32(Start) || !R.U8(ActivityValue) ||
                    Start > static_cast<std::uint32_t>(std::numeric_limits<int>::max())) return false;
                Npc.Schedule.push_back({static_cast<int>(Start), static_cast<Activity>(ActivityValue)});
            }
            Candidate.NPCs.push_back(std::move(Npc));
        }
        if (!R.Finished() || !PersistenceDetail::Valid(Candidate)) return false;
        Out = std::move(Candidate); // transactional: caller state changes only on full validation
        return true;
    }
}
