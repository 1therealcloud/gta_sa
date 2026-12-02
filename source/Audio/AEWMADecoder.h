// PC only: the Windows Media decoder's DLL (AEWMADecoder.cpp), loaded for the user track player. Android doesn't have it.
#pragma once

bool loadWmvcore();
void unloadWmvcore();
