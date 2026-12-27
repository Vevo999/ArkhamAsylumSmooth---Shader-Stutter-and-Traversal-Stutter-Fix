#pragma once
// When the game cleans its memory it takes leave of every object of the area that was left, in one
// frame. This spreads that over the next frames, before the objects are freed.
void PurgeInit(bool enabled);
void PurgeInstall();
void PurgeReport();
