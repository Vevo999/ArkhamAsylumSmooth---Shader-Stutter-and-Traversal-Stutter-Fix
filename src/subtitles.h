#pragma once
// The game draws subtitles with letters of a fixed number of pixels, chosen for a height of
// 720 lines. This draws the same text, in the same place, larger on larger pictures.
// percent: 100 = as large as at 1280x720, 0 = leaves the game as it is.
void SubtitlesInit(unsigned percent);
void SubtitlesInstall();                 // main thread, once the game is running
double SubtitleScaleFor(int width, int height, unsigned percent);
void SubtitlesPicture(int width, int height);     // the size of the picture is known: prepares the letters
void SubtitlesReport();
