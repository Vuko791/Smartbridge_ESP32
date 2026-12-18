#pragma once
#include <Arduino.h>

struct WatchdogConfig {
  bool enabled;
  bool emailEnabled;
  String smtpServer;
  uint16_t smtpPort;
  String emailUser;
  String emailPass;
  String emailRecipient;
};

extern WatchdogConfig wdtConfig;

void loadDefaultWatchdogConfig();
void initWatchdog();
void handleWatchdog();
void triggerRestart(const String &reason);

String getRestartHistory();
void clearRestartHistory();
