#include "Roulette.h"
#include "../ScriptDraw.h"
#include "../../Audio/AudioEngine.h"
#include "../../Control/commands.h"
#include "../../Control/script.h"
#include "../../Core/Camera.h"
#include "../../Core/General.h"
#include "../../Core/ModelIds.h"
#include "../../Core/Pad.h"
#include "../../Core/Stats.h"
#include "../../Core/Timer.h"
#include "../../Core/World.h"
#include "../../Core/player.h"
#include "../../FrontEnd/Frontend.h"
#include "../../FrontEnd/hud.h"
#include "../../FrontEnd/hud_colour.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Objects/Object.h"
#include "../../Peds/CivilianPed.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/population.h"
#include "../../Renderer/Streaming.h"
#include "../../Task/TaskBasic.h"
#include "../../Task/TaskGoTo.h"

#define ROULETTE_AUDIO_SLOT (4 - 1)
#define ROULETTE_AUDIO_BANK 1813
#define ROULETTE_SOUND_PLACE 1083
#define ROULETTE_SOUND_REMOVE 1084
#define ROULETTE_SOUND_REFUSED 1085
#define ROULETTE_SOUND_SPIN 1086
#define ROULETTE_GAMBLING_STAT 81
#define ROULETTE_DECISION_MAKER 65542
#define NUM_BET_SPOTS 151

// one step of the payout: bet[Mult] *= Factor, then won += bet[Add]. The script's slips, adding a spot other
// than the one it multiplied, are kept
struct PayoutOp
{
    int16 Mult;
    int16 Factor;
    int16 Add;
};

// $3811 to $3869 and $3870 to $3928: the croupiers' lines, as offsets from $3811
enum
{
    SAY_START_SPIN = 0,
    SAY_NO_MONEY = 3,
    SAY_LOW_STAT = 6,
    SAY_WIN = 9,
    SAY_GOODBYE = 15,
    SAY_HELLO = 17,
    SAY_NUMBER = 19,
    SAY_CREDIT = 56,
};

static const PayoutOp PayoutOps[521] = {
    // 0
    {0, 36, 0},
    // 1
    {1, 36, 1},
    {37, 18, 37},
    {61, 18, 61},
    {94, 12, 94},
    {106, 9, 106},
    {128, 3, 128},
    {131, 3, 131},
    {137, 2, 137},
    {134, 2, 134},
    {138, 2, 138},
    {140, 6, 140},
    // 2
    {2, 36, 2},
    {37, 18, 37},
    {38, 18, 38},
    {62, 18, 62},
    {94, 12, 94},
    {106, 9, 106},
    {107, 9, 106},
    {129, 3, 129},
    {131, 3, 131},
    {136, 2, 136},
    {134, 2, 134},
    {139, 2, 139},
    {140, 6, 140},
    // 3
    {3, 36, 3},
    {38, 18, 38},
    {63, 18, 63},
    {94, 12, 94},
    {107, 9, 106},
    {130, 3, 130},
    {131, 3, 131},
    {137, 2, 137},
    {134, 2, 134},
    {138, 2, 138},
    {140, 6, 140},
    // 4
    {4, 36, 4},
    {61, 18, 61},
    {39, 18, 39},
    {64, 18, 64},
    {95, 12, 95},
    {106, 9, 106},
    {108, 9, 108},
    {128, 3, 128},
    {131, 3, 131},
    {136, 2, 136},
    {134, 2, 134},
    {139, 2, 139},
    {140, 6, 140},
    {141, 6, 141},
    // 5
    {5, 36, 5},
    {62, 18, 62},
    {39, 18, 39},
    {40, 18, 40},
    {65, 18, 65},
    {95, 12, 95},
    {106, 9, 106},
    {107, 9, 107},
    {108, 9, 108},
    {109, 9, 109},
    {129, 3, 129},
    {131, 3, 131},
    {137, 2, 137},
    {134, 2, 134},
    {138, 2, 138},
    {140, 6, 140},
    {141, 6, 141},
    // 6
    {6, 36, 6},
    {63, 18, 63},
    {40, 18, 40},
    {66, 18, 66},
    {95, 12, 95},
    {107, 9, 107},
    {109, 9, 109},
    {130, 3, 130},
    {131, 3, 131},
    {136, 2, 136},
    {134, 2, 134},
    {139, 2, 139},
    {140, 6, 140},
    {141, 6, 141},
    // 7
    {7, 36, 7},
    {64, 18, 64},
    {41, 18, 41},
    {67, 18, 67},
    {96, 12, 96},
    {108, 9, 108},
    {110, 9, 110},
    {128, 3, 128},
    {131, 3, 131},
    {137, 2, 137},
    {134, 2, 134},
    {138, 2, 138},
    {141, 6, 141},
    {142, 6, 142},
    // 8
    {8, 36, 8},
    {65, 18, 65},
    {41, 18, 41},
    {42, 18, 42},
    {68, 18, 68},
    {96, 12, 96},
    {108, 9, 108},
    {109, 9, 109},
    {110, 9, 110},
    {111, 9, 111},
    {129, 3, 129},
    {131, 3, 131},
    {136, 2, 136},
    {134, 2, 134},
    {139, 2, 139},
    {141, 6, 141},
    {142, 6, 142},
    // 9
    {9, 36, 9},
    {66, 18, 66},
    {42, 18, 42},
    {69, 18, 69},
    {96, 12, 96},
    {109, 9, 109},
    {111, 9, 111},
    {130, 3, 130},
    {131, 3, 131},
    {137, 2, 137},
    {134, 2, 134},
    {138, 2, 138},
    {141, 6, 141},
    {142, 6, 142},
    // 10
    {10, 36, 10},
    {67, 18, 67},
    {43, 18, 43},
    {70, 18, 70},
    {97, 12, 97},
    {110, 9, 110},
    {112, 9, 112},
    {128, 3, 128},
    {131, 3, 131},
    {136, 2, 136},
    {134, 2, 134},
    {139, 2, 139},
    {142, 6, 142},
    {143, 6, 143},
    // 11
    {11, 36, 11},
    {68, 18, 68},
    {43, 18, 43},
    {44, 18, 44},
    {71, 18, 71},
    {97, 12, 97},
    {110, 9, 110},
    {111, 9, 111},
    {112, 9, 112},
    {113, 9, 113},
    {129, 3, 129},
    {131, 3, 131},
    {137, 2, 137},
    {134, 2, 134},
    {139, 2, 139},
    {142, 6, 142},
    {143, 6, 143},
    // 12
    {12, 36, 12},
    {69, 18, 69},
    {44, 18, 44},
    {72, 18, 72},
    {97, 12, 97},
    {111, 9, 111},
    {113, 9, 113},
    {130, 3, 130},
    {131, 3, 131},
    {136, 2, 136},
    {134, 2, 134},
    {138, 2, 138},
    {142, 6, 142},
    {143, 6, 143},
    // 13
    {13, 36, 13},
    {70, 18, 70},
    {45, 18, 45},
    {73, 18, 73},
    {98, 12, 98},
    {112, 9, 112},
    {114, 9, 114},
    {128, 3, 128},
    {132, 3, 132},
    {137, 2, 137},
    {134, 2, 134},
    {139, 2, 139},
    {143, 6, 143},
    {144, 6, 144},
    // 14
    {14, 36, 14},
    {71, 18, 71},
    {45, 18, 45},
    {46, 18, 46},
    {74, 18, 74},
    {98, 12, 98},
    {112, 9, 112},
    {113, 9, 113},
    {114, 9, 114},
    {115, 9, 115},
    {129, 3, 129},
    {132, 3, 132},
    {136, 2, 136},
    {134, 2, 134},
    {138, 2, 138},
    {143, 6, 143},
    {144, 6, 144},
    // 15
    {15, 36, 15},
    {72, 18, 72},
    {46, 18, 46},
    {75, 18, 75},
    {98, 12, 98},
    {113, 9, 113},
    {115, 9, 115},
    {130, 3, 130},
    {132, 3, 132},
    {137, 2, 137},
    {134, 2, 134},
    {139, 2, 139},
    {143, 6, 143},
    {144, 6, 144},
    // 16
    {16, 36, 16},
    {73, 18, 73},
    {47, 18, 47},
    {76, 18, 76},
    {99, 12, 99},
    {114, 9, 114},
    {116, 9, 116},
    {128, 3, 128},
    {132, 3, 132},
    {136, 2, 136},
    {134, 2, 134},
    {138, 2, 138},
    {144, 6, 144},
    {145, 6, 145},
    // 17
    {17, 36, 17},
    {74, 18, 74},
    {47, 18, 47},
    {48, 18, 48},
    {77, 18, 77},
    {99, 12, 99},
    {114, 9, 114},
    {115, 9, 115},
    {116, 9, 116},
    {117, 9, 117},
    {129, 3, 129},
    {132, 3, 132},
    {137, 2, 137},
    {134, 2, 134},
    {139, 2, 139},
    {144, 6, 144},
    {145, 6, 145},
    // 18
    {18, 36, 18},
    {75, 18, 75},
    {48, 18, 48},
    {78, 18, 78},
    {99, 12, 99},
    {115, 9, 115},
    {117, 9, 117},
    {130, 3, 130},
    {132, 3, 132},
    {136, 2, 136},
    {134, 2, 134},
    {138, 2, 138},
    {144, 6, 144},
    {145, 6, 145},
    // 19
    {19, 36, 19},
    {76, 18, 76},
    {49, 18, 49},
    {79, 18, 79},
    {100, 12, 100},
    {116, 9, 116},
    {118, 9, 118},
    {128, 3, 128},
    {132, 3, 132},
    {137, 2, 137},
    {135, 2, 135},
    {138, 2, 138},
    {145, 6, 145},
    {146, 6, 146},
    // 20
    {20, 36, 20},
    {77, 18, 77},
    {49, 18, 49},
    {50, 18, 50},
    {80, 18, 80},
    {100, 12, 100},
    {116, 9, 116},
    {117, 9, 117},
    {118, 9, 118},
    {119, 9, 119},
    {129, 3, 129},
    {132, 3, 132},
    {136, 2, 136},
    {135, 2, 135},
    {139, 2, 139},
    {145, 6, 145},
    {146, 6, 146},
    // 21
    {21, 36, 21},
    {78, 18, 78},
    {50, 18, 50},
    {81, 18, 81},
    {100, 12, 100},
    {117, 9, 117},
    {119, 9, 119},
    {130, 3, 130},
    {132, 3, 132},
    {137, 2, 137},
    {135, 2, 135},
    {138, 2, 138},
    {145, 6, 145},
    {146, 6, 146},
    // 22
    {22, 36, 22},
    {79, 18, 79},
    {51, 18, 51},
    {82, 18, 82},
    {101, 12, 101},
    {118, 9, 118},
    {120, 9, 120},
    {128, 3, 128},
    {132, 3, 132},
    {136, 2, 136},
    {135, 2, 135},
    {139, 2, 139},
    {146, 6, 146},
    {147, 6, 147},
    // 23
    {23, 36, 23},
    {80, 18, 80},
    {51, 18, 51},
    {52, 18, 52},
    {83, 18, 83},
    {101, 12, 101},
    {118, 9, 118},
    {119, 9, 119},
    {120, 9, 120},
    {121, 9, 121},
    {129, 3, 129},
    {132, 3, 132},
    {137, 2, 137},
    {135, 2, 135},
    {138, 2, 138},
    {146, 6, 146},
    {147, 6, 147},
    // 24
    {24, 36, 24},
    {81, 18, 81},
    {52, 18, 52},
    {84, 18, 84},
    {101, 12, 101},
    {119, 9, 119},
    {121, 9, 121},
    {130, 3, 130},
    {132, 3, 132},
    {136, 2, 136},
    {135, 2, 135},
    {139, 2, 139},
    {146, 6, 146},
    {147, 6, 147},
    // 25
    {25, 36, 25},
    {82, 18, 82},
    {53, 18, 53},
    {85, 18, 85},
    {102, 12, 102},
    {120, 9, 120},
    {122, 9, 122},
    {128, 3, 128},
    {133, 3, 133},
    {137, 2, 137},
    {135, 2, 135},
    {138, 2, 138},
    {147, 6, 147},
    {148, 6, 148},
    // 26
    {26, 36, 26},
    {83, 18, 83},
    {53, 18, 53},
    {54, 18, 54},
    {86, 18, 86},
    {102, 12, 102},
    {120, 9, 120},
    {121, 9, 121},
    {122, 9, 122},
    {123, 9, 123},
    {129, 3, 129},
    {133, 3, 133},
    {136, 2, 136},
    {135, 2, 135},
    {139, 2, 139},
    {147, 6, 147},
    {148, 6, 148},
    // 27
    {27, 36, 27},
    {84, 18, 84},
    {54, 18, 54},
    {87, 18, 87},
    {102, 12, 102},
    {121, 9, 121},
    {123, 9, 123},
    {130, 3, 130},
    {133, 3, 133},
    {137, 2, 137},
    {135, 2, 135},
    {138, 2, 138},
    {147, 6, 147},
    {148, 6, 148},
    // 28
    {28, 36, 28},
    {85, 18, 85},
    {55, 18, 55},
    {88, 18, 88},
    {103, 12, 103},
    {122, 9, 122},
    {124, 9, 124},
    {128, 3, 128},
    {133, 3, 133},
    {136, 2, 136},
    {135, 2, 135},
    {139, 2, 139},
    {148, 6, 148},
    {149, 6, 149},
    // 29
    {29, 36, 29},
    {86, 18, 86},
    {55, 18, 55},
    {56, 18, 56},
    {89, 18, 89},
    {103, 12, 103},
    {122, 9, 122},
    {123, 9, 123},
    {124, 9, 124},
    {125, 9, 125},
    {129, 3, 129},
    {133, 3, 133},
    {137, 2, 137},
    {135, 2, 135},
    {139, 2, 139},
    {148, 6, 148},
    {149, 6, 149},
    // 30
    {30, 36, 30},
    {87, 18, 87},
    {56, 18, 56},
    {90, 18, 90},
    {103, 12, 103},
    {123, 9, 123},
    {125, 9, 125},
    {130, 3, 130},
    {133, 3, 133},
    {136, 2, 136},
    {135, 2, 135},
    {138, 2, 138},
    {148, 6, 148},
    {149, 6, 149},
    // 31
    {31, 36, 31},
    {88, 18, 88},
    {57, 18, 57},
    {91, 18, 91},
    {104, 12, 104},
    {124, 9, 124},
    {126, 9, 126},
    {128, 3, 128},
    {133, 3, 133},
    {137, 2, 137},
    {135, 2, 135},
    {139, 2, 139},
    {149, 6, 149},
    {150, 6, 150},
    // 32
    {32, 36, 32},
    {89, 18, 89},
    {57, 18, 57},
    {58, 18, 58},
    {92, 18, 92},
    {104, 12, 104},
    {124, 9, 124},
    {125, 9, 125},
    {126, 9, 126},
    {127, 9, 127},
    {129, 3, 129},
    {133, 3, 133},
    {136, 2, 136},
    {135, 2, 135},
    {138, 2, 138},
    {149, 6, 149},
    {150, 6, 150},
    // 33
    {33, 36, 33},
    {90, 18, 90},
    {58, 18, 58},
    {93, 18, 93},
    {104, 12, 104},
    {125, 9, 125},
    {127, 9, 127},
    {130, 3, 130},
    {133, 3, 133},
    {137, 2, 137},
    {135, 2, 135},
    {139, 2, 139},
    {149, 6, 149},
    {150, 6, 150},
    // 34
    {34, 36, 34},
    {91, 18, 91},
    {59, 18, 59},
    {105, 12, 105},
    {126, 9, 126},
    {128, 3, 128},
    {133, 3, 133},
    {136, 2, 136},
    {135, 2, 135},
    {138, 2, 138},
    {150, 6, 150},
    // 35
    {35, 36, 35},
    {92, 18, 92},
    {59, 18, 59},
    {60, 18, 60},
    {105, 12, 105},
    {126, 9, 126},
    {127, 9, 127},
    {129, 3, 129},
    {133, 3, 133},
    {137, 2, 137},
    {135, 2, 135},
    {139, 2, 139},
    {150, 6, 150},
    // 36
    {36, 36, 36},
    {93, 18, 93},
    {60, 18, 60},
    {105, 12, 105},
    {127, 9, 127},
    {130, 3, 130},
    {133, 3, 133},
    {136, 2, 136},
    {135, 2, 135},
    {138, 2, 138},
    {150, 6, 150},
};
static const int16 PayoutFirst[38] = {
    0, 1, 12, 25, 36, 50, 67, 81, 95, 112, 126, 140, 157,
    171, 185, 202, 216, 230, 247, 261, 275, 292, 306, 320, 337, 351,
    365, 382, 396, 410, 427, 441, 455, 472, 486, 497, 510, 521,
};
static const float BetGrid[151][2] = {
    {-2.0f, 2.0f},
    {0.0f, 0.0f},
    {-2.0f, 0.0f},
    {-4.0f, 0.0f},
    {0.0f, -2.0f},
    {-2.0f, -2.0f},
    {-4.0f, -2.0f},
    {0.0f, -4.0f},
    {-2.0f, -4.0f},
    {-4.0f, -4.0f},
    {0.0f, -6.0f},
    {-2.0f, -6.0f},
    {-4.0f, -6.0f},
    {0.0f, -8.0f},
    {-2.0f, -8.0f},
    {-4.0f, -8.0f},
    {0.0f, -10.0f},
    {-2.0f, -10.0f},
    {-4.0f, -10.0f},
    {0.0f, -12.0f},
    {-2.0f, -12.0f},
    {-4.0f, -12.0f},
    {0.0f, -14.0f},
    {-2.0f, -14.0f},
    {-4.0f, -14.0f},
    {0.0f, -16.0f},
    {-2.0f, -16.0f},
    {-4.0f, -16.0f},
    {0.0f, -18.0f},
    {-2.0f, -18.0f},
    {-4.0f, -18.0f},
    {0.0f, -20.0f},
    {-2.0f, -20.0f},
    {-4.0f, -20.0f},
    {0.0f, -22.0f},
    {-2.0f, -22.0f},
    {-4.0f, -22.0f},
    {-1.0f, 0.0f},
    {-3.0f, 0.0f},
    {-1.0f, -2.0f},
    {-3.0f, -2.0f},
    {-1.0f, -4.0f},
    {-3.0f, -4.0f},
    {-1.0f, -6.0f},
    {-3.0f, -6.0f},
    {-1.0f, -8.0f},
    {-3.0f, -8.0f},
    {-1.0f, -10.0f},
    {-3.0f, -10.0f},
    {-1.0f, -12.0f},
    {-3.0f, -12.0f},
    {-1.0f, -14.0f},
    {-3.0f, -14.0f},
    {-1.0f, -16.0f},
    {-3.0f, -16.0f},
    {-1.0f, -18.0f},
    {-3.0f, -18.0f},
    {-1.0f, -20.0f},
    {-3.0f, -20.0f},
    {-1.0f, -22.0f},
    {-3.0f, -22.0f},
    {0.0f, -1.0f},
    {-2.0f, -1.0f},
    {-4.0f, -1.0f},
    {0.0f, -3.0f},
    {-2.0f, -3.0f},
    {-4.0f, -3.0f},
    {0.0f, -5.0f},
    {-2.0f, -5.0f},
    {-4.0f, -5.0f},
    {0.0f, -7.0f},
    {-2.0f, -7.0f},
    {-4.0f, -7.0f},
    {0.0f, -9.0f},
    {-2.0f, -9.0f},
    {-4.0f, -9.0f},
    {0.0f, -11.0f},
    {-2.0f, -11.0f},
    {-4.0f, -11.0f},
    {0.0f, -13.0f},
    {-2.0f, -13.0f},
    {-4.0f, -13.0f},
    {0.0f, -15.0f},
    {-2.0f, -15.0f},
    {-4.0f, -15.0f},
    {0.0f, -17.0f},
    {-2.0f, -17.0f},
    {-4.0f, -17.0f},
    {0.0f, -19.0f},
    {-2.0f, -19.0f},
    {-4.0f, -19.0f},
    {0.0f, -21.0f},
    {-2.0f, -21.0f},
    {-4.0f, -21.0f},
    {-5.0f, 0.0f},
    {-5.0f, -2.0f},
    {-5.0f, -4.0f},
    {-5.0f, -6.0f},
    {-5.0f, -8.0f},
    {-5.0f, -10.0f},
    {-5.0f, -12.0f},
    {-5.0f, -14.0f},
    {-5.0f, -16.0f},
    {-5.0f, -18.0f},
    {-5.0f, -20.0f},
    {-5.0f, -22.0f},
    {-1.0f, -1.0f},
    {-3.0f, -1.0f},
    {-1.0f, -3.0f},
    {-3.0f, -3.0f},
    {-1.0f, -5.0f},
    {-3.0f, -5.0f},
    {-1.0f, -7.0f},
    {-3.0f, -7.0f},
    {-1.0f, -9.0f},
    {-3.0f, -9.0f},
    {-1.0f, -11.0f},
    {-3.0f, -11.0f},
    {-1.0f, -13.0f},
    {-3.0f, -13.0f},
    {-1.0f, -15.0f},
    {-3.0f, -15.0f},
    {-1.0f, -17.0f},
    {-3.0f, -17.0f},
    {-1.0f, -19.0f},
    {-3.0f, -19.0f},
    {-1.0f, -21.0f},
    {-3.0f, -21.0f},
    {0.0f, -24.0f},
    {-2.0f, -24.0f},
    {-4.0f, -24.0f},
    {2.0f, -3.0f},
    {2.0f, -11.0f},
    {2.0f, -19.0f},
    {4.0f, -1.0f},
    {4.0f, -21.0f},
    {4.0f, -5.0f},
    {4.0f, -17.0f},
    {4.0f, -9.0f},
    {4.0f, -13.0f},
    {-5.0f, -1.0f},
    {-5.0f, -3.0f},
    {-5.0f, -5.0f},
    {-5.0f, -7.0f},
    {-5.0f, -9.0f},
    {-5.0f, -11.0f},
    {-5.0f, -13.0f},
    {-5.0f, -15.0f},
    {-5.0f, -17.0f},
    {-5.0f, -19.0f},
    {-5.0f, -21.0f},
};
static const int32 SpeechFemale[59] = {
    5408, 5409, 5410, 5405, 5406, 5407, 5451, 5452, 0, 5448,
    5449, 5450, 5462, 5463, 5464, 5453, 5454, 5400, 5401, 5438,
    5439, 5440, 5441, 5442, 5443, 5444, 5445, 5446, 5447, 5411,
    5412, 5413, 5414, 5415, 5416, 5417, 5418, 5419, 5420, 5421,
    5422, 5423, 5424, 5425, 5426, 5427, 5428, 5429, 5430, 5431,
    5432, 5433, 5434, 5435, 5436, 5437, 5402, 5403, 5404,
};
static const int32 SpeechMale[59] = {
    43608, 43609, 43610, 43605, 43606, 43607, 43651, 43652, 0, 43648,
    43649, 43650, 43662, 43663, 43664, 43653, 43654, 43600, 43601, 43638,
    43639, 43640, 43641, 43642, 43643, 43644, 43645, 43646, 43647, 43611,
    43612, 43613, 43614, 43615, 43616, 43617, 43618, 43619, 43620, 43621,
    43622, 43623, 43624, 43625, 43626, 43627, 43628, 43629, 43630, 43631,
    43632, 43633, 43634, 43635, 43636, 43637, 43602, 43603, 43604,
};

// the board's corners in the table's space, as main.scm sets $3490 to $3498
static const float BoardMinX = -0.316f;
static const float BoardMinY = 0.497f;
static const float BoardMaxX = 0.408f;
static const float BoardMaxY = -1.342f;
static const float BoardStepX = (BoardMinX - BoardMaxX) / 6.0f;
static const float BoardStepY = (BoardMinY - BoardMaxY) / 24.0f;
static const float BoardOriginX = BoardMinX - BoardStepX;
static const float BoardOriginY = BoardMinY - BoardStepY;
static const float BoardZ = -0.176f;

// the money window and result sprite, $3477 to $3488 and $3809, $3810
static const float WindowTextX = 36.365f;
static const float WindowTextY = 240.157f;
static const float WindowLineGap = 29.3763f;
static const float WindowValueGap = 20.0589f;
static const float WindowMinX = 28.5106f;
static const float WindowMaxX = 157.224f;
static const float WindowMinY = 220.078f;
static const float WindowMaxY = 409.36f;
static const float LabelScaleX = 0.4714f;
static const float LabelScaleY = 2.5077f;
static const float ValueScaleX = 0.6253f;
static const float ValueScaleY = 2.7876f;
static const float ResultX = 345.359f;
static const float ResultY = 55.3183f;

static int32 ChipModels[5] = {-1, -1, -1, -1, -1};
static int32 MarkerModel = -1;
static int32 WheelModel = -1;

// the script's globals, shared by every table
// $1523, the tables running
static int NumTables;
// $3489, a game in progress
static bool bGameInProgress;
// $3499, $3500: the cursor on the board
static float CursorX;
static float CursorY;
// $3505 and $3506: the spin's stage and timer
static int SpinStage;
static int32 SpinTimer;
// $8398: the bets, $8550 the winnings and $8551 the stake
static int32 Bets[NUM_BET_SPOTS];
static int32 Won;
static int32 Staked;
// $8552, the marker, and $8561, the chip stacks
static CObject *pMarker;
static CObject *Chips[NUM_BET_SPOTS];
// $9325, the run of wins, which blackjack and the wheel of fortune also clear
static int32 WinRun;
static int32 ModelRefs[2];

void CRoulette::Register()
{
    // main.scm's 0929: 100%, range 50
    CBrains::RegisterObjectBrain("ROULETTE_TBL", Create, 50.0f, 100);

    CModelInfo::GetModelInfo("ROULETTE_MARKER", &MarkerModel);
    CModelInfo::GetModelInfo("WHEEL_WEE", &WheelModel);
    // the script's -340 to -344 are past this main.scm's object list: the stacks blackjack uses for the same values
    CModelInfo::GetModelInfo("CHIP_STACK07", &ChipModels[0]);
    CModelInfo::GetModelInfo("CHIP_STACK08", &ChipModels[1]);
    CModelInfo::GetModelInfo("CHIP_STACK09", &ChipModels[2]);
    CModelInfo::GetModelInfo("CHIP_STACK10", &ChipModels[3]);
    CModelInfo::GetModelInfo("CHIP_STACK11", &ChipModels[4]);
}

CObjectBrain *CRoulette::Create(CObject *pObject)
{
    return new CRoulette(pObject);
}

// create_object_no_offset
static CObject *CreateObject(int32 ModelIndex, const CVector &Pos, CObject **ppRef)
{
    if (ModelIndex < 0 || !CStreaming::HasModelLoaded(ModelIndex))
        return NULL;
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(ModelIndex);
    pModel->SetAlpha(255);
    CObject *pObject = CObject::Create(ModelIndex, false);
    if (pObject == NULL)
        return NULL;
    pObject->ObjectCreatedBy = MISSION_BRAIN_OBJECT;
    pObject->SetPosition(Pos.x, Pos.y, Pos.z);
    pObject->SetOrientation(0.0f, 0.0f, 0.0f);
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    if (pModel->AsLodAtomicModelInfoPtr())
        pObject->SetupBigBuilding();
    CTheScripts::ClearSpaceForMissionEntity(Pos, pObject);
    CWorld::Add(pObject);
    *ppRef = pObject;
    REGISTER_REFERENCE(*ppRef, (CEntity **)ppRef);
    return pObject;
}

// delete_object
static void DeleteObject(CObject **ppRef)
{
    CObject *pObject = *ppRef;
    if (pObject == NULL)
        return;
    CLEAR_REFERENCE(*ppRef);
    *ppRef = NULL;
    CWorld::Remove(pObject);
    CWorld::RemoveReferencesToDeletedObject(pObject);
    delete pObject;
}

// is_button_pressed
static bool IsButtonPressed(int Button)
{
    CPad *pPad = CPad::GetPad(0);
    Int16 State = 0;
    switch (Button)
    {
    case 8:
        State = pPad->GetDPadUp();
        break;
    case 9:
        State = pPad->GetDPadDown();
        break;
    case 10:
        State = pPad->GetDPadLeft();
        break;
    case 11:
        State = pPad->GetDPadRight();
        break;
    case 14:
        State = pPad->GetButtonSquare();
        break;
    case 15:
        State = pPad->GetButtonTriangle();
        break;
    case 16:
        State = pPad->GetButtonCross();
        break;
    case 17:
        State = pPad->GetButtonCircle();
        break;
    }
    return State && !pPad->JustOutOfFrontEnd;
}

// report_mission_audio_event_at_position 0 0 0, once slot 4 has the casino bank
static void PlayCasinoSound(int Event)
{
    AudioEngine.PreloadMissionAudio(ROULETTE_AUDIO_SLOT, ROULETTE_AUDIO_BANK);
    if (AudioEngine.GetMissionAudioLoadingStatus(ROULETTE_AUDIO_SLOT) == 1)
    {
        CVector Pos(0.0f, 0.0f, 0.0f);
        AudioEngine.ReportMissionAudioEvent(Event, Pos);
    }
}

// the L18207 gosub: the default line style
static intro_text_line &DefaultTextStyle()
{
    intro_text_line &Line = CScriptDraw::TextStyle();
    Line.ScriptTextColor = CRGBA(180, 180, 180, 255);
    Line.ScriptTextXScale = LabelScaleX;
    Line.ScriptTextYScale = LabelScaleY;
    Line.ScriptTextRightJustify = false;
    Line.ScriptTextJustify = false;
    Line.ScriptTextCentre = false;
    Line.ScriptTextWrapX = 640.0f;
    Line.ScriptTextProportional = true;
    Line.ScriptTextBackgrnd = false;
    return Line;
}

// the L814 gosub: clear the bets, winnings and stake
static void ClearBets()
{
    for (int i = 0; i < NUM_BET_SPOTS; i++)
        Bets[i] = 0;
    Won = 0;
    Staked = 0;
}

static void DeleteChips()
{
    for (int i = 0; i < NUM_BET_SPOTS; i++)
        DeleteObject(&Chips[i]);
}

static bool IsRed(int Number)
{
    switch (Number)
    {
    case 1: case 3: case 5: case 7: case 9: case 12: case 14: case 16: case 18:
    case 19: case 21: case 23: case 25: case 27: case 30: case 32: case 34: case 36:
        return true;
    }
    return false;
}

CRoulette::CRoulette(CObject *pObject)
    : CObjectBrain(pObject), m_State(STATE_REQUEST_CROUPIER), m_RemoveTimer(0), m_RemoveDelay(500), m_CrossHeld(0),
      m_PlaceTimer(0), m_PlaceDelay(500), m_TriangleHeld(0), m_Number(0), m_ThisBet(0), m_fWheelSpeed(0.0f),
      m_fWheelAngle(0.0f), m_pCroupier(NULL), m_pWheel(NULL), m_bSaidCredit(false), m_bModelRequested(false)
{
    for (int i = 0; i < 4; i++)
    {
        m_CursorHeld[i] = 0;
        m_CursorTimer[i] = 0;
    }

    // the table's stake follows the gambling stat; the first and fifth table started are the cheapest it allows
    const float fGambling = CStats::GetStatValue(ROULETTE_GAMBLING_STAT);
    int32 Tier = CGeneral::GetRandomNumberInRange(0, 19);
    NumTables++;
    const bool bCheapTable = NumTables == 1 || NumTables == 5;
    if (1.0f > fGambling)
    {
        if (bCheapTable)
            Tier = 0;
    }
    else if (10.0f > fGambling)
    {
        if (bCheapTable)
            Tier = 5;
    }
    else if (100.0f > fGambling)
    {
        if (bCheapTable)
            Tier = 10;
    }
    else if (1000.0f > fGambling)
    {
        if (bCheapTable)
            Tier = 14;
    }
    else if (bCheapTable)
        Tier = 17;

    // a tier of 19 leaves 17@ and 19@ at 0, as in the script
    m_ChipValue = 0;
    m_ChipModel = -1;
    if (Tier <= 4)
    {
        m_ChipValue = 2;
        m_ChipModel = ChipModels[0];
    }
    else if (Tier <= 9)
    {
        m_ChipValue = 20;
        m_ChipModel = ChipModels[1];
    }
    else if (Tier <= 13)
    {
        m_ChipValue = 200;
        m_ChipModel = ChipModels[2];
    }
    else if (Tier <= 16)
    {
        m_ChipValue = 2000;
        m_ChipModel = ChipModels[3];
    }
    else if (Tier <= 18)
    {
        m_ChipValue = 20000;
        m_ChipModel = ChipModels[4];
    }
    m_TableLimit = m_ChipValue * 50;
    m_CroupierModel = CGeneral::GetRandomNumberInRange(0, 2) == 0 ? MODEL_VBFYCRP : MODEL_VWFYCRP;
    ClearBets();
}

CRoulette::~CRoulette()
{
    CleanUp();
    NumTables--;
}

bool CRoulette::IsCroupierAlive() const
{
    if (m_pCroupier == NULL)
        return false;
    const int32 State = m_pCroupier->GetPedState();
    return State != PED_DEAD && State != PED_DIE && State != PED_DIE_BY_STEALTH;
}

// set_char_say_script on the croupier, from the table for its model
void CRoulette::CroupierSay(int Line)
{
    if (!IsCroupierAlive())
        return;
    const int32 *pTable = m_CroupierModel == MODEL_VBFYCRP ? SpeechFemale : SpeechMale;
    m_pCroupier->SayScript((tAudioEvent)pTable[Line], true, true, false);
}

// the script's cleanup when the player stops playing, leaves the range or the table goes. A game in progress
// keeps $3489, the player's controls and the camera, as in the script
void CRoulette::CleanUp()
{
    if (m_State <= STATE_REQUEST_CROUPIER)
        return;
    if (m_State > STATE_WAIT_FOR_PLAYER)
        CScriptDraw::ClearHelp();
    if (m_pCroupier)
    {
        CPed *pCroupier = m_pCroupier;
        CLEAR_REFERENCE(m_pCroupier);
        m_pCroupier = NULL;
        CTheScripts::RemoveThisPed(pCroupier);
    }
    if (m_bModelRequested)
    {
        m_bModelRequested = false;
        int &Refs = ModelRefs[m_CroupierModel == MODEL_VBFYCRP ? 0 : 1];
        if (--Refs == 0)
            CStreaming::SetMissionDoesntRequireModel(m_CroupierModel);
    }
    ClearBets();
    DeleteChips();
    DeleteObject(&pMarker);
    DeleteObject(&m_pWheel);
    m_State = STATE_REQUEST_CROUPIER;
}

// the player walks away with his stake: the triangle in the betting stage
void CRoulette::EndGame()
{
    CPlayerInfo &Player = CWorld::Players[0];

    SpinStage = 0;
    m_State = STATE_WAIT_FOR_PLAYER;
    CroupierSay(SAY_GOODBYE + CGeneral::GetRandomNumberInRange(0, 2));

    CHud::bScriptDontDisplayRadar = false;
    Player.MakePlayerSafe(false, 10.0f);
    Player.pPed->GetPlayerWanted()->m_EverybodyBackOff = false;
    CWorld::SetAllCarsCanBeDamaged(true);
    TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
    TheCamera.RestoreWithJumpCut();
    CTheScripts::UseTextCommands = 1;
    CScriptDraw::RemoveTextureDictionary();
    CScriptDraw::ClearHelp();
    DeleteObject(&pMarker);
    Player.Score += Staked;
    ClearBets();
    DeleteChips();

    CTheScripts::bMiniGameInProgress = FALSE;
    CTheScripts::bDisplayNonMiniGameHelpMessages = TRUE;
    bGameInProgress = false;
}

// the L8037 gosub: square adds a chip and circle takes one back from the spot under the cursor
void CRoulette::PlaceAndRemoveBets(int32 Now)
{
    CPlayerInfo &Player = CWorld::Players[0];

    for (int i = 0; i < NUM_BET_SPOTS; i++)
    {
        if (CursorX != BetGrid[i][0] || CursorY != BetGrid[i][1])
            continue;

        m_ThisBet = Bets[i];
        if (IsButtonPressed(14))
        {
            if (Now > m_PlaceTimer)
            {
                const int32 Money = Player.Score + 1;
                const int32 Gambling = (int32)CStats::GetStatValue(ROULETTE_GAMBLING_STAT);

                // a good gambler plays on credit
                int32 Credit = 0;
                if (Gambling > 999)
                    Credit = 1000000;
                else if (Gambling > 100)
                    Credit = 100000;
                else if (Gambling > 10)
                    Credit = 10000;
                else if (Gambling > 1)
                    Credit = 1000;
                const int32 Floor = m_ChipValue - Credit;
                if (Credit && 1 > Money && !m_bSaidCredit)
                {
                    CroupierSay(SAY_CREDIT + CGeneral::GetRandomNumberInRange(0, 3));
                    m_bSaidCredit = true;
                }

                if (m_TableLimit > Staked && Money > Floor)
                {
                    PlayCasinoSound(ROULETTE_SOUND_PLACE);
                    m_ThisBet += m_ChipValue;
                    Player.Score -= m_ChipValue;
                    Staked += m_ChipValue;
                    if (m_ChipValue * 26 > m_ThisBet && pMarker)
                    {
                        // the stack grows a chip at a time up to 25
                        CVector Pos = pMarker->GetPosition();
                        Pos.z += -0.14f + (float)(m_ThisBet / m_ChipValue) * 0.005f;
                        DeleteObject(&Chips[i]);
                        CreateObject(m_ChipModel, Pos, &Chips[i]);
                    }
                    m_PlaceTimer = Now + m_PlaceDelay;
                    if (m_PlaceDelay == 500)
                        m_PlaceDelay = 80;
                }
                else
                {
                    if (Floor >= Money)
                        CroupierSay(SAY_NO_MONEY + CGeneral::GetRandomNumberInRange(0, 3));
                    PlayCasinoSound(ROULETTE_SOUND_REFUSED);
                    m_PlaceTimer = Now + 6000000;
                }
            }
        }
        else
        {
            m_PlaceTimer = Now;
            m_PlaceDelay = 500;
            if (IsButtonPressed(17))
            {
                if (Now > m_RemoveTimer)
                {
                    if (m_ThisBet >= m_ChipValue)
                    {
                        PlayCasinoSound(ROULETTE_SOUND_REMOVE);
                        m_ThisBet -= m_ChipValue;
                        Staked -= m_ChipValue;
                        Player.Score += m_ChipValue;
                        if (m_ChipValue * 26 > m_ThisBet)
                        {
                            CVector Pos = pMarker ? pMarker->GetPosition() : CVector(0.0f, 0.0f, 0.0f);
                            Pos.z += -0.14f + (float)(m_ThisBet / m_ChipValue) * 0.005f;
                            DeleteObject(&Chips[i]);
                            if (m_ThisBet > 0)
                                CreateObject(m_ChipModel, Pos, &Chips[i]);
                        }
                    }
                    m_RemoveTimer = Now + m_RemoveDelay;
                    if (m_RemoveDelay == 500)
                        m_RemoveDelay = 80;
                }
            }
            else
            {
                m_RemoveTimer = Now;
                m_RemoveDelay = 500;
            }
        }
        Bets[i] = m_ThisBet;
    }
}

// the L9717 gosub: pay every bet that covers the number
void CRoulette::PayOut()
{
    for (int i = PayoutFirst[m_Number]; i < PayoutFirst[m_Number + 1]; i++)
    {
        Bets[PayoutOps[i].Mult] *= PayoutOps[i].Factor;
        Won += Bets[PayoutOps[i].Add];
    }
    if (m_Number == 0)
        Bets[0] = 0;
}

// the d-pad and left stick walk the cursor over the board's spots, repeating every 80ms
void CRoulette::MoveCursor(int32 Now)
{
    CPad *pPad = CPad::GetPad(0);
    const int32 StickX = pPad->NewState.LeftStickX;
    const int32 StickY = pPad->NewState.LeftStickY;

    // left
    if (IsButtonPressed(10) || -80 > StickX)
    {
        if (m_CursorHeld[0] == 0)
        {
            m_CursorTimer[0] = Now + 80;
            if (0.0f > CursorX)
            {
                if (CursorY != 2.0f && CursorX != 0.0f)
                {
                    if (CursorY == -24.0f)
                        CursorX += 2.0f;
                    else
                        CursorX += 1.0f;
                }
            }
            else if (CursorX == 0.0f)
            {
                if (2.0f > CursorY && CursorY > -7.0f)
                {
                    CursorX += 2.0f;
                    CursorY = -3.0f;
                }
                else if (-6.0f > CursorY && CursorY > -15.0f)
                {
                    CursorX += 2.0f;
                    CursorY = -11.0f;
                }
                else if (-14.0f > CursorY && CursorY > -24.0f)
                {
                    CursorX += 2.0f;
                    CursorY = -19.0f;
                }
            }
            else if (CursorX == 2.0f)
            {
                CursorX += 2.0f;
                CursorY += 2.0f;
            }
            m_CursorHeld[0]++;
        }
        else if (Now > m_CursorTimer[0])
            m_CursorHeld[0] = 0;
    }
    else
        m_CursorHeld[0] = 0;

    // right
    if (IsButtonPressed(11) || StickX > 80)
    {
        if (m_CursorHeld[1] == 0)
        {
            m_CursorTimer[1] = Now + 80;
            if (CursorX > -4.0f)
            {
                if (CursorY != 2.0f && CursorX != -4.0f)
                {
                    if (CursorY == -24.0f || CursorX == 2.0f || CursorX == 4.0f)
                    {
                        if (CursorY == -1.0f || CursorY == -5.0f)
                            CursorY = -3.0f;
                        if (CursorY == -9.0f || CursorY == -13.0f)
                            CursorY = -11.0f;
                        if (CursorY == -17.0f || CursorY == -21.0f)
                            CursorY = -19.0f;
                        CursorX += -2.0f;
                    }
                    else
                        CursorX += -1.0f;
                }
            }
            else if (CursorX == -4.0f)
            {
                if (CursorY > -23.0f && 1.0f > CursorY)
                    CursorX += -1.0f;
            }
            m_CursorHeld[1]++;
        }
        else if (Now > m_CursorTimer[1])
            m_CursorHeld[1] = 0;
    }
    else
        m_CursorHeld[1] = 0;

    // up
    if (IsButtonPressed(8) || -80 > StickY)
    {
        if (m_CursorHeld[2] == 0)
        {
            m_CursorTimer[2] = Now + 80;
            if (0.0f > CursorY)
            {
                if (CursorY == -24.0f)
                    CursorY += 2.0f;
                else if (CursorX == 2.0f)
                {
                    if (CursorY != -3.0f)
                        CursorY += 8.0f;
                }
                else if (CursorX == 4.0f)
                {
                    if (CursorY != -1.0f)
                        CursorY += 4.0f;
                }
                else
                    CursorY += 1.0f;
            }
            else if (CursorY == 0.0f)
            {
                CursorY += 2.0f;
                CursorX = -2.0f;
            }
            m_CursorHeld[2]++;
        }
        else if (Now > m_CursorTimer[2])
            m_CursorHeld[2] = 0;
    }
    else
        m_CursorHeld[2] = 0;

    // down
    if (IsButtonPressed(9) || StickY > 80)
    {
        if (m_CursorHeld[3] == 0)
        {
            m_CursorTimer[3] = Now + 80;
            if (CursorY > -22.0f)
            {
                if (CursorY == 2.0f)
                    CursorY += -2.0f;
                else if (CursorX == 2.0f)
                {
                    if (CursorY != -19.0f)
                        CursorY += -8.0f;
                }
                else if (CursorX == 4.0f)
                {
                    if (CursorY != -21.0f)
                        CursorY += -4.0f;
                }
                else
                    CursorY += -1.0f;
            }
            else if (CursorX == -4.0f || CursorX == 0.0f)
            {
                if (CursorY != -24.0f)
                    CursorY += -2.0f;
            }
            else if (CursorY != -24.0f)
            {
                CursorX = -2.0f;
                CursorY += -2.0f;
            }
            m_CursorHeld[3]++;
        }
        else if (Now > m_CursorTimer[3])
            m_CursorHeld[3] = 0;
    }
    else
        m_CursorHeld[3] = 0;

    if (pMarker)
    {
        CVector Pos = GetOffsetInWorld(BoardOriginX + CursorX * BoardStepX, BoardOriginY + CursorY * BoardStepY, BoardZ);
        Pos.z += 0.01f;
        pMarker->Teleport(Pos, false);
        CTheScripts::ClearSpaceForMissionEntity(Pos, pMarker);
    }
}

// the result sprite and the money window
void CRoulette::DrawBoard()
{
    if (SpinStage > 0)
    {
        CScriptDraw::Sprite(1, ResultX + 2.0f, ResultY + 2.0f, 64.0f, 64.0f, CRGBA(0, 0, 0, 255));
        int Sprite = 1;
        if (m_Number == 0)
            Sprite = 3;
        else if (IsRed(m_Number))
            Sprite = 2;
        CScriptDraw::Sprite(Sprite, ResultX, ResultY, 64.0f, 64.0f, CRGBA(180, 180, 180, 255));

        intro_text_line &Line = DefaultTextStyle();
        Line.ScriptTextXScale = 0.942f;
        Line.ScriptTextYScale = 4.231f;
        Line.ScriptTextCentre = true;
        CScriptDraw::Text(ResultX - 1.668f, ResultY - 30.025f, "NUMBER", m_Number);
    }

    CScriptDraw::Window(WindowMinX, WindowMinY, WindowMaxX, WindowMaxY, "ROUWAGE", 2);

    intro_text_line *pLine = &DefaultTextStyle();
    pLine->ScriptTextColor = CRGBA(134, 155, 184, 255);
    // main.scm's $154, the language at start up
    if (FrontEndMenuManager.m_PrefsLanguage == 3)
    {
        pLine->ScriptTextXScale = 0.42f;
        pLine->ScriptTextYScale = 2.508f;
    }
    CScriptDraw::Text(WindowTextX, WindowTextY, "ROU_MAX");

    float y = WindowTextY + WindowValueGap;
    pLine = &DefaultTextStyle();
    pLine->ScriptTextXScale = ValueScaleX;
    pLine->ScriptTextYScale = ValueScaleY;
    CScriptDraw::Text(WindowTextX, y, "DOLLAR", m_TableLimit);

    y += WindowLineGap;
    pLine = &DefaultTextStyle();
    pLine->ScriptTextColor = CRGBA(134, 155, 184, 255);
    CScriptDraw::Text(WindowTextX, y, "ROUYOUR");

    y += WindowValueGap;
    pLine = &DefaultTextStyle();
    pLine->ScriptTextXScale = ValueScaleX;
    pLine->ScriptTextYScale = ValueScaleY;
    CScriptDraw::Text(WindowTextX, y, "DOLLAR", Staked);

    y += WindowLineGap;
    pLine = &DefaultTextStyle();
    pLine->ScriptTextColor = CRGBA(134, 155, 184, 255);
    CScriptDraw::Text(WindowTextX, y, SpinStage > 0 ? "ROU_WON" : "ROUTHIS");

    y += WindowValueGap;
    pLine = &DefaultTextStyle();
    pLine->ScriptTextXScale = ValueScaleX;
    pLine->ScriptTextYScale = ValueScaleY;
    CScriptDraw::Text(WindowTextX, y, "DOLLAR", SpinStage > 0 ? Won : m_ThisBet);
}

static bool IsPlayerAtTable(CPed *pPlayerPed, const CVector &Corner1, const CVector &Corner2)
{
    // is_char_in_area_on_foot_3d
    if (pPlayerPed->m_nPedFlags.bInVehicle)
        return false;
    const CVector &Pos = pPlayerPed->GetPosition();
    return Pos.x >= MIN(Corner1.x, Corner2.x) && Pos.x <= MAX(Corner1.x, Corner2.x) &&
           Pos.y >= MIN(Corner1.y, Corner2.y) && Pos.y <= MAX(Corner1.y, Corner2.y) &&
           Pos.z >= MIN(Corner1.z, Corner2.z) && Pos.z <= MAX(Corner1.z, Corner2.z);
}

bool CRoulette::Process()
{
    CPlayerInfo &Player = CWorld::Players[0];
    CPed *pPlayerPed = Player.pPed;
    // $16
    const int32 Now = (int32)CTimer::GetTimeInMilliseconds();

    // main.scm's $1249 and $9470 are never set, so their checks are left out
    if (Player.PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING || pPlayerPed == NULL)
    {
        CleanUp();
        return true;
    }

    // locate_char_on_foot_object_2d 5 5
    const CVector &TablePos = m_pObject->GetPosition();
    const CVector &PlayerPos = pPlayerPed->GetPosition();
    const bool bNearTable = !pPlayerPed->m_nPedFlags.bInVehicle && PlayerPos.x >= TablePos.x - 5.0f &&
                            PlayerPos.x <= TablePos.x + 5.0f && PlayerPos.y >= TablePos.y - 5.0f &&
                            PlayerPos.y <= TablePos.y + 5.0f;

    if (m_State == STATE_REQUEST_CROUPIER)
    {
        CStreaming::RequestModel(m_CroupierModel, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
        if (!m_bModelRequested)
        {
            m_bModelRequested = true;
            ModelRefs[m_CroupierModel == MODEL_VBFYCRP ? 0 : 1]++;
        }
        m_State++;
    }

    if (m_State == STATE_CREATE_CROUPIER)
    {
        CStreaming::RequestModel(m_CroupierModel, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
        if (CStreaming::HasModelLoaded(m_CroupierModel))
        {
            // create_char 5 at the table's side, facing it
            CVector Pos = GetOffsetInWorld(1.208f, 0.571f, -1.144f);
            Pos.z += 1.0f;
            CPed *pPed = new CCivilianPed((ePedType)5, m_CroupierModel);
            pPed->GetPedIntelligence()->AddTaskDefault(
                new CTaskSimpleStandStill(SCRIPT_STAND_STILL_FOREVER, true, false, 8.0f), false);
            pPed->SetCharCreatedBy(MISSION_CHAR);
            pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
            pPed->SetPosition(Pos);
            pPed->SetOrientation(0.0f, 0.0f, 0.0f);
            CTheScripts::ClearSpaceForMissionEntity(Pos, pPed);
            CWorld::Add(pPed);
            CPopulation::ms_nTotalMissionPeds++;
            m_pCroupier = pPed;
            REGISTER_REFERENCE(m_pCroupier, (CEntity **)&m_pCroupier);

            pPed->m_nPhysicalFlags.bNotDamagedByBullets = true;
            pPed->m_nPhysicalFlags.bNotDamagedByFlames = true;
            pPed->m_nPhysicalFlags.bIgnoresExplosions = true;
            pPed->m_nPhysicalFlags.bNotDamagedByCollisions = true;
            pPed->m_nPhysicalFlags.bNotDamagedByMelee = true;

            float fHeading = GetHeading() + 90.0f;
            if (fHeading > 360.0f)
                fHeading -= 360.0f;
            pPed->m_fCurrentHeading = DEGTORAD(fHeading);
            pPed->m_fDesiredHeading = DEGTORAD(fHeading);
            pPed->SetHeading(DEGTORAD(fHeading));
            pPed->UpdateRwMatrix();

            pPed->GetPedIntelligence()->SetPedDecisionMakerType(
                CTheScripts::GetActualScriptThingIndex(ROULETTE_DECISION_MAKER, SCRIPT_THING_DECISION_MAKER));
            m_pObject->m_nObjectFlags.bEnableDisabledAttractors = true;
            m_State++;
        }
    }

    if (m_State == STATE_CREATE_WHEEL)
    {
        if (bNearTable)
        {
            CreateObject(WheelModel, GetOffsetInWorld(-0.215f, 1.34f, -0.086f), &m_pWheel);
            m_State++;
        }
    }

    const CVector AreaMin = GetOffsetInWorld(-1.839f, -2.444f, -0.6f);
    const CVector AreaMax = GetOffsetInWorld(0.761f, 0.956f, 0.6f);

    if (m_State == STATE_WAIT_FOR_PLAYER)
    {
        if (bNearTable && IsPlayerAtTable(pPlayerPed, AreaMin, AreaMax))
        {
            switch (m_ChipValue)
            {
            case 2:
                CScriptDraw::PrintHelp("SLOT_06", true);
                break;
            case 20:
                CScriptDraw::PrintHelp("SLOT_07", true);
                break;
            case 200:
                CScriptDraw::PrintHelp("SLOT_08", true);
                break;
            case 2000:
                CScriptDraw::PrintHelp("SLOT_09", true);
                break;
            case 20000:
                CScriptDraw::PrintHelp("SLOT_10", true);
                break;
            }
            AudioEngine.PreloadMissionAudio(ROULETTE_AUDIO_SLOT, ROULETTE_AUDIO_BANK);
            m_State++;
        }
    }

    if (m_State == STATE_IN_POSITION && !bGameInProgress && bNearTable)
    {
        if (IsPlayerAtTable(pPlayerPed, AreaMin, AreaMax))
        {
            if (((CPlayerPed *)pPlayerPed)->CanPlayerStartMission())
            {
                if (IsButtonPressed(15))
                {
                    if (m_TriangleHeld == 0)
                    {
                        // the dearer tables want a gambling stat
                        const int32 Gambling = (int32)CStats::GetStatValue(ROULETTE_GAMBLING_STAT);
                        if ((m_ChipValue == 20 && !(Gambling >= 1)) || (m_ChipValue == 200 && !(Gambling >= 10)) ||
                            (m_ChipValue == 2000 && !(Gambling >= 100)) ||
                            (m_ChipValue == 20000 && !(Gambling > 999)))
                        {
                            CScriptDraw::PrintNow("GAMBSTA", 4000, 1);
                            CroupierSay(SAY_LOW_STAT + CGeneral::GetRandomNumberInRange(0, 2));
                            return true;
                        }

                        CScriptDraw::ClearHelp();
                        Player.MakePlayerSafe(true, 10.0f);
                        Player.pPed->GetPlayerWanted()->m_EverybodyBackOff = true;
                        CWorld::StopAllLawEnforcersInTheirTracks();
                        CWorld::SetAllCarsCanBeDamaged(false);
                        CWorld::ExtinguishAllCarFiresInArea(FindPlayerCoors(), 4000.0f);
                        GivePedTask(pPlayerPed,
                                    new CTaskComplexTurnToFaceEntityOrCoord(
                                        TablePos, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                        CTaskSimpleAchieveHeading::ms_fHeadingTolerance),
                                    COMMAND_TASK_TURN_CHAR_TO_FACE_COORD);

                        CVector CamPos, CamTarget;
                        if (FrontEndMenuManager.m_PrefsUseWideScreen)
                        {
                            CamPos = GetOffsetInWorld(-0.632f, -1.967f, 1.914f);
                            CamTarget = GetOffsetInWorld(-0.5f, -1.391f, 1.107f);
                        }
                        else
                        {
                            CamPos = GetOffsetInWorld(-0.569f, -1.548f, 1.876f);
                            CamTarget = GetOffsetInWorld(-0.411f, -1.063f, 1.016f);
                        }
                        TheCamera.SetCamPositionForFixedMode(CamPos, CVector(0.0f, 0.0f, 0.0f));
                        TheCamera.TakeControlNoEntity(CamTarget, 1, 1);
                        TheCamera.SetNearClipScript(0.1f);

                        CTheScripts::UseTextCommands = 2;
                        CScriptDraw::LoadTextureDictionary("LD_ROUL");
                        CroupierSay(SAY_HELLO + CGeneral::GetRandomNumberInRange(0, 2));
                        CScriptDraw::LoadSprite(1, "ROULBLA");
                        CScriptDraw::LoadSprite(2, "ROULRED");
                        CScriptDraw::LoadSprite(3, "ROULGRE");

                        CVector MarkerPos = GetOffsetInWorld(BoardOriginX, BoardOriginY, BoardZ);
                        MarkerPos.z += 0.01f;
                        CreateObject(MarkerModel, MarkerPos, &pMarker);

                        CTheScripts::bMiniGameInProgress = TRUE;
                        CTheScripts::bDisplayNonMiniGameHelpMessages = FALSE;
                        bGameInProgress = true;
                        m_bSaidCredit = false;
                        m_State++;
                        m_TriangleHeld = 1;
                    }
                }
                else
                    m_TriangleHeld = 0;
            }
        }
        else
        {
            CScriptDraw::ClearHelp();
            m_State = STATE_WAIT_FOR_PLAYER;
        }
    }

    if (m_State == STATE_PLAYING)
    {
        CHud::bScriptDontDisplayRadar = true;
        DrawBoard();

        if (SpinStage == 0)
        {
            CScriptDraw::PrintHelp("ROUHELP", true);
            if (pMarker)
                pMarker->m_nFlags.bIsVisible = true;

            // cross spins the wheel once there is a stake
            if (IsButtonPressed(16))
            {
                if (m_CrossHeld == 0)
                {
                    if (Staked > 0)
                    {
                        AudioEngine.PreloadMissionAudio(ROULETTE_AUDIO_SLOT, ROULETTE_AUDIO_BANK);
                        CroupierSay(SAY_START_SPIN + CGeneral::GetRandomNumberInRange(0, 3));
                        if (AudioEngine.GetMissionAudioLoadingStatus(ROULETTE_AUDIO_SLOT) == 1)
                        {
                            CVector Pos(0.0f, 0.0f, 0.0f);
                            AudioEngine.ReportMissionAudioEvent(ROULETTE_SOUND_SPIN, Pos);
                        }
                        CStats::IncrementStat(35, (float)Staked);
                        CStats::DisplayScriptStatUpdateMessage(true, 35, (float)Staked);
                        const float fGambling = (float)Staked * 0.001f;
                        CScriptDraw::ClearHelp();
                        CStats::IncrementStat(ROULETTE_GAMBLING_STAT, fGambling);
                        CStats::DisplayScriptStatUpdateMessage(true, ROULETTE_GAMBLING_STAT, fGambling);
                        SpinStage++;
                    }
                    else if (AudioEngine.GetMissionAudioLoadingStatus(ROULETTE_AUDIO_SLOT) == 1)
                    {
                        CVector Pos(0.0f, 0.0f, 0.0f);
                        AudioEngine.ReportMissionAudioEvent(ROULETTE_SOUND_REFUSED, Pos);
                    }
                    m_CrossHeld++;
                }
            }
            else
                m_CrossHeld = 0;

            // triangle leaves the table
            if (IsButtonPressed(15))
            {
                if (m_TriangleHeld == 0)
                {
                    m_TriangleHeld++;
                    EndGame();
                    return true;
                }
            }
            else
                m_TriangleHeld = 0;

            PlaceAndRemoveBets(Now);
        }

        if (SpinStage == 1)
        {
            // the wheel spins up
            if (pMarker)
                pMarker->m_nFlags.bIsVisible = false;
            m_fWheelSpeed += 0.5f * CTimer::GetTimeStep();
            if (m_fWheelSpeed >= 20.0f)
            {
                SpinTimer = Now + 1500;
                SpinStage++;
            }
        }

        if (SpinStage == 2 && Now > SpinTimer)
        {
            // and down, and the ball settles
            m_fWheelSpeed -= 0.08f * CTimer::GetTimeStep();
            if (0.0f >= m_fWheelSpeed)
            {
                m_Number = CGeneral::GetRandomNumberInRange(0, 37);
                CroupierSay(SAY_NUMBER + m_Number);
                PayOut();
                SpinStage++;
            }
        }

        if (SpinStage == 3)
        {
            CScriptDraw::PrintHelp("X_CONT", true);
            int32 Net = Won - Staked;
            intro_text_line &Line = DefaultTextStyle();
            Line.ScriptTextXScale = 1.3f;
            Line.ScriptTextYScale = 3.36f;
            Line.ScriptTextCentre = true;
            Line.ScriptTextDropShadowColour = CRGBA(0, 0, 0, 255);
            Line.ScriptTextEdge = 2;
            Line.ScriptTextFontStyle = 3;
            if (Net == 0)
                CScriptDraw::Text(320.0f, 180.333f, "NOWIN");
            else if (Net > 0)
            {
                CRGBA Colour = HudColour.GetRGBA(HUD_COLOUR_YELLOW);
                Line.ScriptTextColor = CRGBA(Colour.red, Colour.green, Colour.blue, 255);
                CScriptDraw::Text(320.0f, 155.333f, "WINNER", Net);
                CStats::SetNewRecordStat(38, (float)Net);
                CStats::DisplayScriptStatUpdateMessage(true, 38, (float)Net);
            }
            else
            {
                Net = -Net;
                CScriptDraw::Text(320.0f, 155.333f, "LOSER", Net);
                CStats::SetNewRecordStat(39, (float)Net);
                CStats::DisplayScriptStatUpdateMessage(true, 39, (float)Net);
            }

            // cross collects the winnings
            if (IsButtonPressed(16))
            {
                if (m_CrossHeld == 0)
                {
                    m_CrossHeld = Now + 999999;
                    Player.Score += Won;
                    CStats::IncrementStat(37, (float)Won);
                    CStats::DisplayScriptStatUpdateMessage(true, 37, (float)Won);
                    Net = Won - Staked;
                    WinRun++;
                    if (Net > 0)
                    {
                        int32 Say = CGeneral::GetRandomNumberInRange(0, 3);
                        if (Say == 0 || Say == 1)
                        {
                            // a run of wins gets the croupier's grudging lines
                            if (WinRun > 1)
                                Say = CGeneral::GetRandomNumberInRange(3, 6);
                            else
                                Say = CGeneral::GetRandomNumberInRange(0, 3);
                            CroupierSay(SAY_WIN + Say);
                        }
                        else
                            pPlayerPed->Say(100, 0, 1.0f, false, false, false);
                    }
                    else
                    {
                        if (CGeneral::GetRandomNumberInRange(0, 2) == 0)
                            pPlayerPed->Say(101, 0, 1.0f, false, false, false);
                        WinRun = 0;
                    }
                    ClearBets();
                    DeleteChips();
                    SpinStage = 0;
                }
            }
            else
                m_CrossHeld = 0;
        }

        if (SpinStage > 0 && 3 > SpinStage)
        {
            m_fWheelAngle += m_fWheelSpeed * CTimer::GetTimeStep();
            if (m_pWheel)
            {
                // set_object_rotation
                CWorld::Remove(m_pWheel);
                m_pWheel->SetOrientation(0.0f, 0.0f, DEGTORAD(m_fWheelAngle));
                m_pWheel->UpdateRwMatrix();
                m_pWheel->UpdateRwFrame();
                CWorld::Add(m_pWheel);
            }
            // the number flickers while the wheel turns
            m_Number = CGeneral::GetRandomNumberInRange(0, 37);
        }

        MoveCursor(Now);
    }

    return true;
}
