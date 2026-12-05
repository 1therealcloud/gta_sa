// defines data: only AEPedSpeechAudioEntity.cpp includes it
#pragma once

enum PainVoices
{
    VOICE_PAIN_CARL,
    VOICE_PAIN_FEMALE,
    VOICE_PAIN_MALE,
    VOICE_PAIN_END,
};

char gPainVoiceLookup[3][20] = {
    "VOICE_PAIN_CARL",
    "VOICE_PAIN_FEMALE",
    "VOICE_PAIN_MALE",
};

short gPainVoiceToBankLookup[3] = {
    144, 145, 146,
};

short gPainLookup[22][3][2] = {
    0, 13, -1, -1, -1, -1,
    14, 24, -1, -1, -1, -1,
    25, 33, -1, -1, -1, -1,
    34, 39, -1, -1, -1, -1,
    40, 63, -1, -1, -1, -1,
    64, 78, -1, -1, -1, -1,
    79, 86, -1, -1, -1, -1,
    87, 100, -1, -1, -1, -1,
    101, 121, -1, -1, -1, -1,
    122, 127, -1, -1, -1, -1,
    128, 133, -1, -1, -1, -1,
    134, 143, -1, -1, -1, -1,
    144, 155, -1, -1, -1, -1,
    156, 162, -1, -1, -1, -1,
    163, 168, -1, -1, -1, -1,
    -1, -1, 0, 24, 0, 6,
    -1, -1, 25, 35, 7, 18,
    -1, -1, 36, 45, 19, 35,
    -1, -1, 46, 87, 36, 68,
    -1, -1, 88, 102, 69, 83,
    -1, -1, 103, 119, 84, 94,
    -1, -1, 120, 130, 95, 100,
};
