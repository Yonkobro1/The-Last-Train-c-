#include "physics.h"
#include "level.h"
#include "util.h"

using namespace std;

static void appendRoomPairMsg(char* out, int size, const char* prefix, int f1, int r1, int f2, int r2) {
    char tag1[12];
    char tag2[12];
    buildRoomTag(tag1, sizeof(tag1), f1, r1); // util.cpp mein likha hai
    buildRoomTag(tag2, sizeof(tag2), f2, r2); 
    safeCopyStr(out, size, prefix);           //out mein hai: "Blocked by solid wall (#) between "
    appendStr(out, size, tag1);
    appendStr(out, size, " and ");
    appendStr(out, size, tag2);
    appendStr(out, size, ".");
}

void applyResourceDelta(int* energy, int* timeLeft, int deltaEnergy, int deltaTime) {
    if (g_godMode) {
        g_energy = MAX_RESOURCE;
        g_time = MAX_TIME;
        return;
    }
    if (energy != nullptr) *energy = clampInt(*energy + deltaEnergy, MIN_RESOURCE, MAX_RESOURCE);  //util.cpp mein likha hai
    if (timeLeft != nullptr) *timeLeft = clampInt(*timeLeft + deltaTime, MIN_RESOURCE, MAX_TIME);
}

void checkTerminationResources() {
    if (g_running == 0 || g_trainBoarded) return;
    if (g_energy <= MIN_RESOURCE) {
        g_energy = MIN_RESOURCE;
        g_outcome = OUTCOME_DEFEAT_ENERGY;
        g_running = 0;
    } else if (g_time <= MIN_RESOURCE) {
        g_time = MIN_RESOURCE;
        g_outcome = OUTCOME_DEFEAT_TIME;
        g_running = 0;
    }
}

bool canTraverseConnection(int targetFloor, int targetRoom,
                           int* outConnType, bool* outUsesEmergencyTrip,
                           char* outReason, int reasonSize) {
    if (outConnType != nullptr) *outConnType = CONN_NONE;
    if (outUsesEmergencyTrip != nullptr) *outUsesEmergencyTrip = false;
    if (outReason == nullptr || reasonSize <= 0) return false;

    if (!isValidRoomCoords(targetFloor, targetRoom)) {
        safeCopyStr(outReason, reasonSize, "Invalid target room coordinates. Use F1-R1 through F5-R4.");
        return false;
    }

    int curFloor = g_floor;
    int curRoom = g_room;
    if (targetFloor == curFloor && targetRoom == curRoom) {
        safeCopyStr(outReason, reasonSize, "Already inside the target room.");
        return false;
    }

    int conn = getConnection(curFloor, curRoom, targetFloor, targetRoom);
    if (outConnType != nullptr) *outConnType = conn;

    if (g_godMode) return true;

    if (conn == CONN_NONE) {
        char tag1[12];
        char tag2[12];
        buildRoomTag(tag1, sizeof(tag1), curFloor, curRoom);
        buildRoomTag(tag2, sizeof(tag2), targetFloor, targetRoom);
        safeCopyStr(outReason, reasonSize, "No direct passage from ");
        appendStr(outReason, reasonSize, tag1);
        appendStr(outReason, reasonSize, " to ");
        appendStr(outReason, reasonSize, tag2);
        appendStr(outReason, reasonSize, ".");
        return false;
    }
    if (conn == CONN_WALL) {
        appendRoomPairMsg(outReason, reasonSize, "Blocked by solid wall (#) between ",
                          curFloor, curRoom, targetFloor, targetRoom);
        return false;
    }
    if (conn == CONN_LOCKED_DOOR && !g_doorUnlocked) {
        if (g_hasMasterKey) {
            safeCopyStr(outReason, reasonSize,
                        "Door is locked. Run 'USE MASTER_KEY' first to unlock F3-R1 <-> F3-R2.");
        } else {
            safeCopyStr(outReason, reasonSize,
                        "Locked Door (L): Master Key (<) from F1-R2 is required.");
        }
        return false;
    }
    if (conn == CONN_LIFT2 && !(g_fuseInstalled && g_liftPass)) {
        if (g_emergencyCard && g_emergencyTrips > 0) {
            if (outUsesEmergencyTrip != nullptr) *outUsesEmergencyTrip = true;
        } else {
            safeCopyStr(outReason, reasonSize,
                        "Lift 2 offline: requires Fuse installed at F3-R4 Control Panel + Lift Pass (or Emergency Card trips).");
            return false;
        }
    }
    return true;
}

bool executeMoveTransition(int targetFloor, int targetRoom, char* outMsg, int msgSize) {
    if (outMsg == nullptr || msgSize <= 0) return false;
    if (g_running == 0) {
        safeCopyStr(outMsg, msgSize, "Simulation is not active.");
        return false;
    }

    int conn = CONN_NONE;
    bool usesEmergency = false;
    if (!canTraverseConnection(targetFloor, targetRoom, &conn, &usesEmergency, outMsg, msgSize)) {
        return false;
    }

    int eCost = COST_DOOR_STAIR_ENERGY;
    int tCost = COST_DOOR_STAIR_TIME;
    if (conn == CONN_WINDOW) {
        eCost = COST_WINDOW_ENERGY;
        tCost = COST_WINDOW_TIME;
    } else if (conn == CONN_LIFT1 || conn == CONN_LIFT2) {
        eCost = COST_LIFT_ENERGY;
        tCost = COST_LIFT_TIME;
    }
    if (g_godMode) {
        eCost = 0;
        tCost = 0;
    }

    int prevF = g_floor;
    int prevR = g_room;
    g_floor = targetFloor;
    g_room = targetRoom;
    if (usesEmergency && g_emergencyTrips > 0) {
        g_emergencyTrips -= 1;
        if (g_emergencyTrips == 0) {
            g_emergencyCard = false;
            removeInventoryItem("Emergency Access Card");
        }
    }

    applyResourceDelta(&g_energy, &g_time, -eCost, -tCost);

    char prevTag[12];
    char destTag[12];
    buildRoomTag(prevTag, sizeof(prevTag), prevF, prevR);
    buildRoomTag(destTag, sizeof(destTag), targetFloor, targetRoom);

    safeCopyStr(outMsg, msgSize, "Moved ");
    appendStr(outMsg, msgSize, prevTag);
    appendStr(outMsg, msgSize, " -> ");
    appendStr(outMsg, msgSize, destTag);
    appendStr(outMsg, msgSize, " (");
    appendStr(outMsg, msgSize, g_roomNames[targetFloor - 1][targetRoom - 1]);
    appendStr(outMsg, msgSize, ") via ");
    if (usesEmergency) {
        appendStr(outMsg, msgSize, "Lift 2 Emergency Trip (");
        appendInt(outMsg, msgSize, g_emergencyTrips);
        appendStr(outMsg, msgSize, " trips left).");
    } else if (g_godMode && conn == CONN_NONE) {
        appendStr(outMsg, msgSize, "God Mode Teleport.");
    } else {
        appendStr(outMsg, msgSize, connectionTypeName(conn));
        appendStr(outMsg, msgSize, ".");
    }
    appendStr(outMsg, msgSize, " (-");
    appendInt(outMsg, msgSize, eCost);
    appendStr(outMsg, msgSize, " E, -");
    appendInt(outMsg, msgSize, tCost);
    appendStr(outMsg, msgSize, " T)");

    checkTerminationResources();
    return true;
}
