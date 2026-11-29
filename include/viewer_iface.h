#ifndef VIEWER_IFACE_H
#define VIEWER_IFACE_H

#include "state.h"

void displayWelcomeBanner();
void displayHelpMenu();
void displayFacilityMap();
void displayStatusDashboard();
void displayInventory();
void displayRoomExits();
void displayActionFeedback(const char* message, bool isSuccess);
void displayFinalOutcome();

void ensureProjectWorkingDirectory();
void showGuiStartupError(const char* message);
int runGuiSimulation(const char* savePath, const char* summaryPath);

#endif
