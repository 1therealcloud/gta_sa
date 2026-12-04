// blackj.txt (BLACKJ): the casino blackjack table, its dealer, the card decks and the chip stacks
#pragma once

#include "../Brains.h"

class CBlackjack : public CObjectBrain
{
    // 1@, the dealer
    CPed *m_pDealer;
    // 2@, the stage: 0 and 1 while idle, 0 to 6 while this table runs the game
    int m_Stage;
    // 3@ and 4@
    int m_SubStage;
    int m_Step;
    // 5@, the player quits
    bool m_bQuit;
    // 21@, which help is up while idle
    int m_HelpState;
    // 22@ triangle, 23@ cross, 24@ square and 25@ circle: pressed last frame, or held for repeating
    int m_TriangleState;
    int m_CrossState;
    int m_SquareState;
    int m_CircleState;
    // 26@
    int32 m_DealerModel;
    bool m_bDealerModelRequested;
    // request_model of the table's own model
    bool m_bTableModelRequested;
    // 29@ and 30@
    int32 m_MaxBet;
    int32 m_MinBet;
    // 32@, timera
    UInt32 m_Timer;
    // set_minigame_in_progress was set by this brain
    bool m_bMiniGame;

    bool IsDealerDead() const;
    void DealerSay(int Phrase);
    void DealerFacialTalk(int Time);
    void PrintHelpForever(const char *pKey);
    void PlayerCash(int32 &Cash) const;

    void ProcessIdle();
    void ProcessGame();
    void EndGame();
    void CleanUp();

    void StageSetUp();
    void StageBet();
    void StageDeal();
    void StageCheckBlackjack();
    void StagePlay();
    void StageDealer();
    void StageResult();

    void FetchCard();
    bool HasDealerDealt() const;
    void AnnounceHand();
    void SayNoMoney();
    void ClearHelpUnlessStats();
    void UpdateChips();
    void DrawBetWindow();
    void DrawGameWindow();
    void DrawCards();

public:
    static void Register();
    static CObjectBrain *Create(CObject *pObject);

    CBlackjack(CObject *pObject);
    virtual ~CBlackjack();
    virtual bool Process();
};
