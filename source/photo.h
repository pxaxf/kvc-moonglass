// The photo mode: live picture, all settings of the cameras, self-timer, 3D.
// Runs its own loop until closed. The video camera must be stopped meanwhile.
#pragma once
#include <stdbool.h>
int  photo_run(int video_quality, int *shape);   // the JPEG quality to go back to; a Shape, shared with the videos. Returns the Tab to open
void photo_pause(void);                    // the HOME Menu opens or the lid closes
