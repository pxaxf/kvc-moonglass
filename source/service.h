#pragma once
#include <stdbool.h>
bool service_running(void);
bool service_stop(void);
const char *service_start(void);         // NULL, or why not
bool luma_needs_option(void);            // everything fits, only "loading external FIRMs and modules" is off
const char *luma_switch_on(void);        // NULL: restart now; or why it was not done
