#include "viewer_iface.h"
#include "util.h"
#include <iostream>

using namespace std;

void displayWelcomeBanner() {
    cout << "====================================================================\n"
         << "                THE LAST TRAIN - RESCUE & EXPLORATION               \n"
         << "         CS-1002 Programming Fundamentals Semester Project          \n"
         << "====================================================================\n";
}

void displayHelpMenu() {
    cout << "\nCommands:\n"
         << "  MOVE <F#-R#>              Move to connected room (e.g. MOVE F1-R2)\n"
         << "  INSPECT                   Inspect current room (-1 E, -1 T)\n"
         << "  COLLECT [ITEM]            Pick up item (MASTER_KEY, ENERGY_PACK, TOOLKIT,\n"
         << "                            FUSE, LIFT_PASS, MEDKIT, EMERGENCY_CARD,\n"
         << "                            CAT_CARRIER, OBS_TOKEN)\n"
         << "  USE <TARGET> [ARG]        Use item/puzzle (MASTER_KEY, FUSE, CABINET 427,\n"
         << "                            MEDKIT, CAT_CARRIER, TRAIN_KEY)\n"
         << "  MAP / STATUS / INV        Display facility blueprint, HUD, or inventory\n"
         << "  SAVE [path] / LOAD [path] Save or resume session state (./out/savegame.txt)\n"
         << "  HELP / QUIT               Show help or terminate simulation\n\n";
}

void displayFacilityMap() {
    int f = g_floor;
    int r = g_room;
    cout << "\n--- FACILITY BLUEPRINT (Player at F" << f << "-R" << r << ") ---\n";
    char token[12];
    buildRoomTag(token, sizeof(token), f, r);

    for (int row = 0; row < g_gridRows; ++row) {
        const char* line = g_asciiGrid[row];  //const isliye ke asli map array ko modify nahi karna
        int offset = findSubstrIndex(line, 0, token);
        if (offset >= 0) {
            for (int col = 0; col < g_gridCols; ++col) {
                if (col == offset + 6) cout << '*';
                else if (col == offset + 7) cout << 'P';
                else if (col == offset + 8) cout << '*';
                else cout << line[col];
            }
            cout << "\n";
        } else {
            cout << line << "\n";
        }
    }
    cout << "Legend: D=Door(-2E,-1T) L=Locked W=Window(-3E,-2T) #=Wall S1..S3=Stairs L1/L2=Lifts *P*=You\n";
}

void displayStatusDashboard() {
    int f = g_floor;
    int r = g_room;
    const char* name = "Unknown";
    if (isValidRoomCoords(f, r)) name = g_roomNames[f - 1][r - 1];

    const char* lift2Status = "OFFLINE";
    if (g_fuseInstalled && g_liftPass) lift2Status = "ONLINE";
    else if (g_emergencyCard && g_emergencyTrips > 0) lift2Status = "EMERGENCY";

    cout << "\n--------------------------------------------------------------------\n"
         << "Location : F" << f << "-R" << r << " (" << name << ")   | Step: " << g_steps;
    if (g_godMode) cout << " [GOD MODE]";
    cout << "\n"
         << "Energy   : " << g_energy << "/" << MAX_RESOURCE
         << "   | Time: " << g_time << "/" << MAX_TIME
         << "   | Score: " << g_score << "/" << MAX_TOTAL_SCORE << "\n"
         << "Clues    : [";
    if (g_clue4) cout << '4'; else cout << '_';
    cout << "][";
    if (g_clue2) cout << '2'; else cout << '_';
    cout << "][";
    if (g_clue7) cout << '7'; else cout << '_';
    cout << "] | Lift2: " << lift2Status << " (EmgTrips: " << g_emergencyTrips << ")\n"
         << "Rescue   : Passenger=";
    if (g_passengerRescued) cout << "YES"; else cout << "NO";
    cout << " | Cat=";
    if (g_catSecured) cout << "YES"; else cout << "NO";
    cout << " | TrainKey=";
    if (g_trainKey) cout << "YES"; else cout << "NO";
    cout << "\n--------------------------------------------------------------------\n";
}

void displayInventory() {
    int count = g_inventoryCount;
    cout << "Inventory (" << count << "/" << MAX_INVENTORY << "): ";
    if (count == 0) {
        cout << "[Empty]\n";
        return;
    }
    for (int i = 0; i < count; ++i) {
        if (i > 0) cout << ", ";
        cout << g_inventory[i];
    }
    cout << "\n";
}

void displayRoomExits() {
    int curIdx = roomToIndex(g_floor, g_room);
    if (curIdx < 0) return;
    cout << "Connections: ";
    bool any = false;
    for (int i = 0; i < TOTAL_ROOMS; ++i) {
        int c = g_connections[curIdx][i];
        if (c != CONN_NONE && c != CONN_WALL) {
            int f = 0;
            int r = 0;
            indexToRoom(i, &f, &r);
            if (any) cout << " | ";
            cout << "F" << f << "-R" << r << " [" << connectionTypeName(c) << "]";
            any = true;
        }
    }
    if (!any) cout << "None";
    cout << "\n";
}

void displayActionFeedback(const char* message, bool isSuccess) {
    if (message == nullptr) return;
    if (isSuccess) cout << "[OK] ";
    else cout << "[REJECTED] ";
    cout << message << "\n";
}

void displayFinalOutcome() {
    cout << "\n====================================================================\n";
    switch (g_outcome) {
        case OUTCOME_VICTORY_FULL:
            cout << "  RESULT: FULL MISSION VICTORY! ALL OBJECTIVES & RESCUES COMPLETE\n"; break;
        case OUTCOME_VICTORY_PARTIAL:
            cout << "  RESULT: MISSION COMPLETE (TRAIN DEPARTED / PARTIAL RESCUE)\n"; break;
        case OUTCOME_DEFEAT_ENERGY:
            cout << "  RESULT: MISSION FAILED - ENERGY DEPLETED TO 0\n"; break;
        case OUTCOME_DEFEAT_TIME:
            cout << "  RESULT: MISSION FAILED - TIME EXPIRED TO 0\n"; break;
        case OUTCOME_QUIT:
            cout << "  RESULT: SESSION TERMINATED BY USER\n"; break;
        default:
            cout << "  RESULT: SIMULATION STOPPED\n"; break;
    }
    cout << "  Final Score: " << g_score << " / " << MAX_TOTAL_SCORE
         << " | Energy: " << g_energy
         << " | Time: " << g_time
         << " | Steps: " << g_steps << "\n"
         << "====================================================================\n";
}
