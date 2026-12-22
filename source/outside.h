// Installs, starts and stops the module that records outside the app.
#pragma once
#include <3ds.h>
bool        outside_running(void);
const char *outside_start(void);      // NULL = running, else what went wrong
bool        outside_stop(void);
