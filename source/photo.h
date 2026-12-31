// The photo mode: live picture, all settings of the cameras, self-timer, 3D.
// Runs its own loop until closed. The video camera must be stopped meanwhile.
#pragma once
#include <stdbool.h>
void photo_run(int video_quality);         // the JPEG quality to go back to
void photo_pause(void);                    // the HOME Menu opens or the lid closes
