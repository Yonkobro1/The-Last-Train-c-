#include "config.h"
#include "level.h"
#include "logger.h"
#include "simulator.h"
#include "state.h"
#include "util.h"
#include "viewer_iface.h"
#include <iostream>

using namespace std;

int g_startFloor = DEFAULT_START_FLOOR;
int g_startRoom = DEFAULT_START_ROOM;
int g_floor = DEFAULT_START_FLOOR;
int g_room = DEFAULT_START_ROOM;
int g_energy = DEFAULT_ENERGY;
int g_time = DEFAULT_TIME;
int g_score = DEFAULT_SCORE;
int g_steps = 0;
int g_emergencyTrips = 0;
int g_outcome = OUTCOME_IN_PROGRESS;
int g_running = 1;
int g_inventoryCount = 0;
int g_auditCount = 0;

bool g_hasMasterKey = false;
bool g_doorUnlocked = false;
bool g_energyPack1 = false;
bool g_energyPack2 = false;
bool g_toolkitTaken = false;
bool g_clue4 = false;
bool g_clue2 = false;
bool g_clue7 = false;
bool g_hasFuse = false;
bool g_fuseInstalled = false;
bool g_liftPass = false;
bool g_emergencyCard = false;
bool g_medkit = false;
bool g_passengerRescued = false;
bool g_catCarrier = false;
bool g_catSecured = false;
bool g_cabinetUnlocked = false;
bool g_trainKey = false;
bool g_obsToken = false;
bool g_trainBoarded = false;
bool g_fullVictory = false;
bool g_godMode = false;

char g_inventory[MAX_INVENTORY][MAX_NAME_LEN];
bool g_inspected[MAX_FLOORS][MAX_ROOMS];

char g_roomNames[MAX_FLOORS][MAX_ROOMS][MAX_NAME_LEN];
char g_roomEntities[MAX_FLOORS][MAX_ROOMS][16];
bool g_roomExists[MAX_FLOORS][MAX_ROOMS];
int g_connections[TOTAL_ROOMS][TOTAL_ROOMS];
char** g_asciiGrid = nullptr;
int g_gridRows = 0;
int g_gridCols = 0;

int g_auditSteps[MAX_AUDIT];
char g_auditCommands[MAX_AUDIT][64];
int g_auditEnergy[MAX_AUDIT];
int g_auditTime[MAX_AUDIT];
int g_auditScore[MAX_AUDIT];
char g_auditResults[MAX_AUDIT][MAX_MSG_LEN];

int main() {
    ensureProjectWorkingDirectory();
    initDefaultGameState();

    if (!loadBuildingMap(DEFAULT_MAP_PATH)) {
        char errMsg[256];
        safeCopyStr(errMsg, sizeof(errMsg), "Fatal Error: Failed to load or validate building map from ");
        appendStr(errMsg, sizeof(errMsg), DEFAULT_MAP_PATH);
        cerr << errMsg << "\n";
        showGuiStartupError(errMsg);
        freeBuildingMap();
        return 1;
    }
    if (!loadInitialStateFromFile(DEFAULT_INIT_PATH)) {
        char errMsg[256];
        safeCopyStr(errMsg, sizeof(errMsg), "Fatal Error: Failed to load valid initial state from ");
        appendStr(errMsg, sizeof(errMsg), DEFAULT_INIT_PATH);
        cerr << errMsg << "\n";
        showGuiStartupError(errMsg);
        freeBuildingMap();
        return 1;
    }
    if (!validateStartingRoom(g_startFloor, g_startRoom)) {
        char errMsg[256];
        safeCopyStr(errMsg, sizeof(errMsg), "Fatal Error: Invalid starting room F");
        appendInt(errMsg, sizeof(errMsg), g_startFloor);
        appendStr(errMsg, sizeof(errMsg), "-R");
        appendInt(errMsg, sizeof(errMsg), g_startRoom);
        cerr << errMsg << "\n";
        showGuiStartupError(errMsg);
        freeBuildingMap();
        return 1;
    }

    int exitCode = runGuiSimulation(DEFAULT_SAVE_PATH, DEFAULT_SUMMARY_PATH);

    freeBuildingMap();
    return exitCode;
}
