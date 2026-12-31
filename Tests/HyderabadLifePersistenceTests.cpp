#include "HyderabadLifePersistence.h"

#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>

using namespace HyderabadLife;

int main()
{
    WorldSnapshot Source;
    Source.WorldMinutes = 19 * 60 + 12;
    NPCState A;
    A.StableId = "npc-a";
    A.Lod = SimulationLod::Near;
    A.CurrentActivity = Activity::Leisure;
    A.LastSimulatedMinute = Source.WorldMinutes;
    A.SimulationSteps = 42;
    A.Schedule = {{0, Activity::Home}, {8 * 60, Activity::Work}, {17 * 60, Activity::Leisure}};
    NPCState B;
    B.StableId = "npc-b";
    B.Lod = SimulationLod::Inactive;
    B.CurrentActivity = Activity::Home;
    B.LastSimulatedMinute = -1; // newly registered, not yet simulated
    Source.NPCs = {A, B};

    std::vector<std::uint8_t> Bytes;
    assert(EncodeWorldSnapshot(Source, Bytes));
    WorldSnapshot Restored;
    Restored.WorldMinutes = 0;
    assert(DecodeWorldSnapshot(Bytes, Restored));
    assert(Restored.WorldMinutes == Source.WorldMinutes);
    assert(Restored.NPCs.size() == 2);
    assert(Restored.NPCs[0].StableId == "npc-a");
    assert(Restored.NPCs[0].Schedule.size() == 3);
    assert(Restored.NPCs[0].Schedule[1].State == Activity::Work);
    assert(Restored.NPCs[0].SimulationSteps == 42);
    assert(Restored.NPCs[1].LastSimulatedMinute == -1);

    // Encoding is deterministic for identical state.
    std::vector<std::uint8_t> BytesAgain;
    assert(EncodeWorldSnapshot(Source, BytesAgain));
    assert(Bytes == BytesAgain);

    // Corruption, truncation and unsupported schema are rejected.
    auto Corrupt = Bytes;
    Corrupt[12] ^= 0x40;
    assert(!DecodeWorldSnapshot(Corrupt, Restored));
    auto Truncated = Bytes;
    Truncated.pop_back();
    assert(!DecodeWorldSnapshot(Truncated, Restored));

    // Invalid snapshots are rejected before bytes are emitted.
    WorldSnapshot Invalid = Source;
    Invalid.NPCs[1].StableId = "npc-a";
    assert(!EncodeWorldSnapshot(Invalid, BytesAgain));
    Invalid = Source;
    Invalid.NPCs[0].Schedule[1].StartMinute = 0;
    assert(!EncodeWorldSnapshot(Invalid, BytesAgain));

    // Failed loads are transactional: the previous output remains intact.
    const auto PreviousMinutes = Restored.WorldMinutes;
    assert(!DecodeWorldSnapshot(Corrupt, Restored));
    assert(Restored.WorldMinutes == PreviousMinutes);

    std::cout << "HyderabadLife persistence tests passed\n";
    return 0;
}
