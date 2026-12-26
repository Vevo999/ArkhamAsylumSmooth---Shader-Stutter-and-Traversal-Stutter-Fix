#pragma once
// Things that show up or change shape too close to the player.
// The game stops drawing an object beyond a distance that its designers chose, and also when it
// is smaller than 25 points of a 1280x720 picture, no matter how large the real picture is: at
// 4K an object that shows up is three times as large. Meshes change to a simpler version with the
// distance. Both distances are multiplied here, for everything that the game draws.
void DistanceInit(unsigned drawPercent, unsigned lodPercent);     // 100 = as in the original game, 0 = by the processor
void DistanceInstall();                                           // main thread, every frame
void DistancePicture(unsigned height);                            // the real picture, any thread

// Every object more costs time on the processor, not on the video card.
inline unsigned DistanceFor(unsigned processors, bool lod) {
    return processors >= 12 ? (lod ? 300 : 400) : processors >= 8 ? (lod ? 250 : 300) : 200;
}

// The smallest object that the game draws, in its points of a 1280x720 picture.
inline float SmallObjectPoints(float original, float draw, unsigned height) {
    const float points = original / draw;
    return height > 720 ? points * 720 / height : points;
}
