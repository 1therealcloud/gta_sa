// the shared shape of the 0884 attractor ped brains: wait for the anims, play the script's steps while the ped
// stays on the attractor, then leave
#pragma once

#include "../Brains.h"

class CAttractorPed : public CPedBrain
{
public:
    // which globals stop the brain and make the ped duck instead
    enum
    {
        GATE_NONE,
        GATE_OTB,
        GATE_CASINO,
    };

    // $1249: nonzero ends every gated brain (main's shop cleanup)
    static int ms_iShopCleanUp;
    // $2881 and $9470: nonzero makes otb and casino peds duck
    static int ms_iOtbDuck;
    static int ms_iCasinoDuck;
    // $1256, the shop decision maker handle
    static int ms_iShopDecisionMaker;

    CAttractorPed(CPed *pPed, bool bCreatedAtAttractor, const char *pAnimBlock, int Gate);
    virtual bool Process();

protected:
    // 4@
    int m_Step;
    // 2@, reused for task status, random numbers and speech
    int m_Var;

    // one step of the script's 4@ switch; false leaves
    virtual bool ProcessStep() = 0;
    // the script's leave gosub, before terminate_this_script
    virtual void Leave();

    // task_play_anim on the brain ped
    void PlayAnim(const char *pAnimName, const char *pGroupName, float fBlendDelta, bool bLoop, bool bLockX,
                  bool bLockY, bool bHoldLastFrame, int iTime);
    // get_script_task_status for task_play_anim into 2@, true once it is done
    bool IsAnimDone();
    // generate_random_int_in_range into 2@
    int Random(int iMin, int iMax);
    // set_char_say_context into 2@
    void Say(int iContext);
    // task_use_closest_map_attractor from a brain: ends the brain when one is found
    void UseClosestAttractor(float fRadius, const char *pScriptName);

    const char *m_pAnimBlock;

private:
    enum
    {
        STATE_REQUEST_ANIMS,
        STATE_WAIT_FOR_ANIMS,
        STATE_RUNNING,
        STATE_DUCKING,
    };
    int m_State;
    int m_Gate;

    bool IsPedDead() const;
};
