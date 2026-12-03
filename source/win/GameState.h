#pragma once

// gGameState's values: keep the original numeric slots while omitting the removed movie states.
enum
{
    GS_START_UP = 0,
    GS_INIT_ONCE = 5,
    GS_INIT_FRONTEND,
    GS_FRONTEND,
    GS_INIT_PLAYING_GAME,
    GS_PLAYING_GAME,
};
