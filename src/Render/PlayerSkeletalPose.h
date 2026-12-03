#pragma once
#include "SkeletalAnimation.h"
#include "../Game/Stage.h"

namespace Character3D {
inline MotionFrame SelectMotion(PlayerState state,Move move,unsigned poseTicks,unsigned landingTicks,
    int attackAge,const MoveData& attack,unsigned worldTicks,float terminalSeconds,bool title,unsigned timeline) noexcept
{
    constexpr float step=static_cast<float>(Stage::Step);
    MotionFrame frame;
    frame.time=poseTicks*step;
    frame.clock=worldTicks*Stage::Step;
    frame.timeline=timeline;
    if (title) { frame.time=worldTicks*step; return frame; }
    switch(state) {
    case PlayerState::Dead:
        frame.motion=Motion::Death;
        frame.time+=terminalSeconds;
        frame.clock+=terminalSeconds;
        break;
    case PlayerState::Hit: frame.motion=Motion::Hit; break;
    case PlayerState::Dodge: frame.motion=Motion::Dodge; break;
    case PlayerState::Attack: {
        constexpr Motion actions[]{Motion::Idle,Motion::Attack1,Motion::Attack2,Motion::Attack3,Motion::SkillK,Motion::SkillL};
        const auto index=static_cast<unsigned>(move);
        if (index>=1 && index<6 && attack.total>0) {
            frame.motion=actions[index];
            frame.normalized=true;
            // Align the authored contact phase with the existing hitbox, and leave gameplay timing alone.
            const float age=static_cast<float>(attackAge);
            const float onset=static_cast<float>((std::max)(1,attack.startup));
            const float recovery=static_cast<float>((std::max)(attack.startup+1,attack.startup+attack.active));
            const float finish=static_cast<float>((std::max)(attack.total,static_cast<int>(recovery)+1));
            frame.time=age<onset ? .49f*age/onset :
                age<recovery ? .49f+.26f*(age-onset)/(recovery-onset) :
                .75f+.25f*(age-recovery)/(finish-recovery);
        }
        break;
    }
    case PlayerState::Jump: frame.motion=Motion::Jump; break;
    case PlayerState::Fall: frame.motion=Motion::Fall; break;
    case PlayerState::Idle:
    case PlayerState::Run:
        if (landingTicks) {
            frame.motion=Motion::Land;
            frame.normalized=true;
            frame.time=(14-(std::min)(14u,landingTicks))/14.0f;
        } else frame.motion=state==PlayerState::Run ? Motion::Run : Motion::Idle;
        break;
    }
    return frame;
}
}
