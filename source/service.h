#pragma once
#include <stdbool.h>
bool service_running(void);
bool service_stop(void);
const char *service_start(void);         // NULL, or why not
