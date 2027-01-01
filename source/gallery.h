// Shows and plays what is on the SD card. Runs its own loop until closed.
#pragma once
#include <stdbool.h>
int  gallery_run(int turned);              // how the console is held, for tall pictures. Returns the Tab to open
void gallery_pause(void);                  // the HOME Menu opens or the lid closes
