#include "HyderabadLifeRelationships.h"

#include <cassert>
#include <iostream>

using namespace HyderabadLife;

int main()
{
    RelationshipGraph Graph;
    assert(Graph.ApplyDelta("npc_ana", "player", 20, 10, 0, 15));
    const auto* AnaView = Graph.Find("npc_ana", "player");
    assert(AnaView != nullptr);
    assert(AnaView->Trust == 20 && AnaView->Respect == 10);
    assert(AnaView->Revision == 1);
    assert(Graph.Find("player", "npc_ana") == nullptr); // Directional.

    assert(Graph.ApplyDelta("npc_ana", "player", 200, -500, 140, -200));
    AnaView = Graph.Find("npc_ana", "player");
    assert(AnaView->Trust == 100 && AnaView->Respect == -100);
    assert(AnaView->Fear == 100 && AnaView->Affinity == -100);
    assert(AnaView->Revision == 2);
    assert(Graph.ApplyDelta("npc_ana", "player", 1, -1, 1, -1));
    assert(AnaView->Revision == 2); // Saturated values do not bump revision.
    assert(!Graph.ApplyDelta("npc_ana", "npc_ana", 1, 1, 1, 1));

    ConsequenceEngine Threads(3);
    ConsequenceThread Rent;
    Rent.ThreadId = "rent-debt";
    Rent.OriginEventId = "evt-rent";
    Rent.OwnerPlayerId = "player";
    Rent.TargetNPCId = "landlord";
    Rent.ConsequenceType = "landlord_followup";
    Rent.CreatedAtGameMinute = 100;
    Rent.DueAtGameMinute = 200;
    assert(Threads.Start(Rent));

    ConsequenceThread Friend;
    Friend.ThreadId = "friend-favour";
    Friend.OriginEventId = "evt-favour";
    Friend.OwnerPlayerId = "player";
    Friend.TargetNPCId = "friend";
    Friend.ConsequenceType = "friend_calls_back";
    Friend.CreatedAtGameMinute = 100;
    Friend.DueAtGameMinute = 150;
    assert(Threads.Start(Friend));

    ConsequenceThread Rival;
    Rival.ThreadId = "rival-notice";
    Rival.OriginEventId = "evt-rival";
    Rival.OwnerPlayerId = "player";
    Rival.TargetNPCId = "rival";
    Rival.ConsequenceType = "rival_confrontation";
    Rival.CreatedAtGameMinute = 100;
    Rival.DueAtGameMinute = 150;
    assert(Threads.Start(Rival));

    ConsequenceThread Overflow = Rent;
    Overflow.ThreadId = "fourth-thread";
    assert(!Threads.Start(Overflow));
    assert(Threads.NumActive() == 3);

    auto Due = Threads.ResolveDue(149);
    assert(Due.empty());
    Due = Threads.ResolveDue(150);
    assert(Due.size() == 2);
    assert(Due[0].ThreadId == "friend-favour");
    assert(Due[1].ThreadId == "rival-notice");
    assert(Threads.NumActive() == 1);
    assert(Threads.ResolveDue(150).empty()); // Exactly once.

    assert(Threads.Cancel("rent-debt"));
    assert(!Threads.Cancel("rent-debt"));
    assert(Threads.NumActive() == 0);

    std::cout << "HyderabadLife relationship and consequence tests passed\n";
    return 0;
}
