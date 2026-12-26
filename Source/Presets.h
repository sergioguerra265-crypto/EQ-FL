#pragma once
// Ganancias (dB) en 20, 100, 1k, 5k y 18k Hz; corte de graves (Hz, 0=no); corte en 300 Hz (dB)
struct Preset { const char* name; float g[5], hp, mud; };
static const Preset factory[] = {
 {"Default",{0,0,0,0,0},0,0}, {"Vocal Clarity",{0,-2,1.5f,3,2},80,-3}, {"Vocal Warmth",{0,3,0,-1.5f,0},60,0},
 {"Vocal Presence",{0,-1,2,4,1},90,-2}, {"Deep Bass",{3,4,0,0,0},25,-2}, {"Punchy Bass",{0,4,1,1.5f,0},35,-3},
 {"Sub Bass",{6,2,0,0,0},22,-2}, {"Bright Mix",{0,0,0,2,4},0,-1}, {"Mastering",{0,1,-0.5f,0.5f,1.5f},22,-1},
 {"Podcast Voice",{0,1,1,3,0},80,-3}, {"Acoustic Guitar",{0,-2,0,2,3},80,-2}, {"Electric Guitar",{0,-1,2.5f,1,-2},90,-2},
 {"Piano",{0,1,0,2,2},30,-2}, {"Drums",{1,3,-2,3,2},30,-2}, {"Kick Punch",{2,5,-3,3,0},30,-4},
 {"Snare Clarity",{0,1,1,4,2},90,-3}, {"Remove Mud",{0,-1,0,1,0},40,-5}, {"Air & Shine",{0,0,0,1,5},0,0}};
