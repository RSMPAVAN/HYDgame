#pragma once

#include "HyderabadLifeHistory.h"

#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace HyderabadLife
{
    // Directional relationship state: A's opinion of B is independent of B's
    // opinion of A. Revisions let dialogue cache keys invalidate deterministically.
    struct RelationshipState
    {
        std::string ObserverNPCId;
        std::string TargetId;
        std::int16_t Trust = 0;       // -100..100
        std::int16_t Respect = 0;     // -100..100
        std::int16_t Fear = 0;        // 0..100
        std::int16_t Affinity = 0;    // -100..100
        std::uint64_t Revision = 0;
    };

    class RelationshipGraph
    {
    public:
        bool ApplyDelta(
            const std::string& ObserverNPCId,
            const std::string& TargetId,
            int TrustDelta,
            int RespectDelta,
            int FearDelta,
            int AffinityDelta)
        {
            if (ObserverNPCId.empty() || TargetId.empty() || ObserverNPCId == TargetId)
            {
                return false;
            }

            auto Key = std::make_pair(ObserverNPCId, TargetId);
            auto It = Relationships.find(Key);
            if (It == Relationships.end())
            {
                It = Relationships.emplace(Key, RelationshipState{ObserverNPCId, TargetId}).first;
            }

            RelationshipState& State = It->second;
            const auto ClampSigned = [](int Value)
            {
                return static_cast<std::int16_t>(std::max(-100, std::min(100, Value)));
            };
            const auto ClampFear = [](int Value)
            {
                return static_cast<std::int16_t>(std::max(0, std::min(100, Value)));
            };

            const auto NewTrust = ClampSigned(static_cast<int>(State.Trust) + TrustDelta);
            const auto NewRespect = ClampSigned(static_cast<int>(State.Respect) + RespectDelta);
            const auto NewFear = ClampFear(static_cast<int>(State.Fear) + FearDelta);
            const auto NewAffinity = ClampSigned(static_cast<int>(State.Affinity) + AffinityDelta);

            if (NewTrust == State.Trust && NewRespect == State.Respect &&
                NewFear == State.Fear && NewAffinity == State.Affinity)
            {
                return true;
            }
            if (State.Revision == UINT64_MAX)
            {
                return false;
            }

            State.Trust = NewTrust;
            State.Respect = NewRespect;
            State.Fear = NewFear;
            State.Affinity = NewAffinity;
            ++State.Revision;
            return true;
        }

        const RelationshipState* Find(
            const std::string& ObserverNPCId,
            const std::string& TargetId) const noexcept
        {
            const auto It = Relationships.find({ObserverNPCId, TargetId});
            return It == Relationships.end() ? nullptr : &It->second;
        }

        std::size_t NumRelationships() const noexcept { return Relationships.size(); }

    private:
        std::map<std::pair<std::string, std::string>, RelationshipState> Relationships;
    };

    enum class ConsequenceStatus : std::uint8_t
    {
        Active = 0,
        Resolved = 1,
        Cancelled = 2
    };

    struct ConsequenceThread
    {
        std::string ThreadId;
        std::string OriginEventId;
        std::string OwnerPlayerId;
        std::string TargetNPCId;
        std::string LocationId;
        std::string ConsequenceType;
        std::int64_t CreatedAtGameMinute = 0;
        std::int64_t DueAtGameMinute = 0;
        ConsequenceStatus Status = ConsequenceStatus::Active;
        std::map<std::string, std::string> Facts;
    };

    // Bounded active story threads. Due threads are returned in stable
    // (due-time, thread-id) order and marked resolved exactly once.
    class ConsequenceEngine
    {
    public:
        explicit ConsequenceEngine(std::size_t MaxActiveThreads = 3)
            : ActiveLimit(MaxActiveThreads)
        {
        }

        bool Start(ConsequenceThread Thread)
        {
            if (ActiveLimit == 0 || Thread.ThreadId.empty() ||
                Thread.OriginEventId.empty() || Thread.OwnerPlayerId.empty() ||
                Thread.ConsequenceType.empty() || Thread.CreatedAtGameMinute < 0 ||
                Thread.DueAtGameMinute < Thread.CreatedAtGameMinute ||
                Thread.Status != ConsequenceStatus::Active ||
                Threads.find(Thread.ThreadId) != Threads.end() ||
                NumActive() >= ActiveLimit)
            {
                return false;
            }
            Threads.emplace(Thread.ThreadId, std::move(Thread));
            return true;
        }

        std::vector<ConsequenceThread> ResolveDue(std::int64_t CurrentGameMinute)
        {
            std::vector<ConsequenceThread> Due;
            if (CurrentGameMinute < 0)
            {
                return Due;
            }

            for (auto& Pair : Threads)
            {
                ConsequenceThread& Thread = Pair.second;
                if (Thread.Status == ConsequenceStatus::Active &&
                    Thread.DueAtGameMinute <= CurrentGameMinute)
                {
                    Thread.Status = ConsequenceStatus::Resolved;
                    Due.push_back(Thread);
                }
            }

            std::sort(Due.begin(), Due.end(),
                [](const ConsequenceThread& A, const ConsequenceThread& B)
                {
                    return std::tie(A.DueAtGameMinute, A.ThreadId) <
                           std::tie(B.DueAtGameMinute, B.ThreadId);
                });
            return Due;
        }

        bool Cancel(const std::string& ThreadId)
        {
            const auto It = Threads.find(ThreadId);
            if (It == Threads.end() || It->second.Status != ConsequenceStatus::Active)
            {
                return false;
            }
            It->second.Status = ConsequenceStatus::Cancelled;
            return true;
        }

        const ConsequenceThread* Find(const std::string& ThreadId) const noexcept
        {
            const auto It = Threads.find(ThreadId);
            return It == Threads.end() ? nullptr : &It->second;
        }

        std::size_t NumActive() const noexcept
        {
            std::size_t Count = 0;
            for (const auto& Pair : Threads)
            {
                if (Pair.second.Status == ConsequenceStatus::Active)
                {
                    ++Count;
                }
            }
            return Count;
        }

    private:
        std::size_t ActiveLimit;
        std::map<std::string, ConsequenceThread> Threads;
    };
}
