// script-style text and sprite drawing for native brains. Coordinates are the scripts' 640x448 screen
#pragma once

#include "../Renderer/color.h"

struct intro_text_line;

class CScriptDraw
{
public:
    // print_help, print_help_forever and clear_help
    static void PrintHelp(const char *pKey, bool bForever = false);
    static void ClearHelp();
    // print_now and print_big
    static void PrintNow(const char *pKey, int Time, int Flag = 1);
    static void PrintBig(const char *pKey, int Time, int Style);

    // the next text line's style, as set_text_scale, set_text_colour and the like set it. Reset each frame
    static intro_text_line &TextStyle();
    // display_text, display_text_with_number and display_text_with_2_numbers
    static void Text(float x, float y, const char *pKey, int Number1 = -1, int Number2 = -1);

    // load_texture_dictionary, load_sprite and remove_texture_dictionary. Sprite slots are 1-based as in the scripts
    static void LoadTextureDictionary(const char *pName);
    static void LoadSprite(int Slot, const char *pName);
    static void RemoveTextureDictionary();

    // draw_sprite, draw_rect: centre and size
    static void Sprite(int Slot, float CentreX, float CentreY, float Width, float Height, CRGBA Colour);
    static void Rect(float CentreX, float CentreY, float Width, float Height, CRGBA Colour);
    // draw_window: corners, a title key or NULL, and the swirl
    static void Window(float MinX, float MinY, float MaxX, float MaxY, const char *pTitleKey, int Swirl);
};
