#pragma once

// native port of main.scm's MAIN world setup, INITIAL, INITIL2, HJ and the stat-reset subscript
class CScriptWorld
{
public:
    static void Init();
    static void Process();

    // main.scm's $709, the global sa-mp writes at 0xa4a474 to toggle the stunt bonus
    static bool IsStuntBonusEnabled();

private:
    static void InitMain();
    static void CreatePlayer(const CVector &pos);
    static void InitInitial();
    static void InitInitil2();
    static void InitPlayer();
    static void ProcessStatReset();
    static void ProcessStuntBonus();
};
